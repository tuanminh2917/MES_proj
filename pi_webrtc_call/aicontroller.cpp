#include "aicontroller.h"
#include "callcontroller.h" // Để dùng RemoteImageProvider
#include "devicehelper.h"

#include <gst/app/gstappsink.h>
#include <QMetaObject>
#include <QThread>
#include <QFileInfo>
#include <algorithm>
#include <cstring>

#include <QNetworkRequest>
#include <QNetworkReply>
#include <QUrl>
#include <QUrlQuery>

#include <QSslSocket>
#include <QDateTime>

#include <QFile>
#include <QProcess>

#include <QTextStream>

#include <QNetworkAccessManager>
#include <QNetworkRequest>
#include <QNetworkReply>
#include <QJsonDocument>
#include <QJsonObject>
#include <QDateTime>

#include "tensorflow/lite/model.h"
#include "tensorflow/lite/interpreter.h"
#include "tensorflow/lite/kernels/register.h"

AiController::AiController(RemoteImageProvider *provider, QObject *parent)
    : QObject(parent), m_provider(provider) {
    gst_init(nullptr, nullptr);
    refreshDevices();
}

AiController::~AiController() {
    stopDetection();
}

void AiController::refreshDevices() {
    m_videoDevices = DeviceHelper::listVideoDevices();
    m_audioOutputDevices = DeviceHelper::listPlaybackDevices();

    // Nếu camera đang chọn không còn trong danh sách, tự chọn thiết bị đầu tiên
    bool videoFound = false;
    for (const QVariant &v : m_videoDevices) {
        if (v.toMap().value("value").toString() == m_selectedVideoDevice) {
            videoFound = true;
            break;
        }
    }
    if (!videoFound && !m_videoDevices.isEmpty()) {
        m_selectedVideoDevice = m_videoDevices.first().toMap().value("value").toString();
    }

    emit devicesChanged();
    emit selectedDevicesChanged();
}

void AiController::setSelectedVideoDevice(const QString &device) {
    if (m_selectedVideoDevice == device)
        return;
    m_selectedVideoDevice = device;
    emit selectedDevicesChanged();
}

void AiController::setSelectedAudioOutput(const QString &device) {
    if (m_selectedAudioOutput == device)
        return;
    m_selectedAudioOutput = device;
    emit selectedDevicesChanged();
}

bool AiController::loadModel(const QString &modelPath) {
    if (!QFileInfo::exists(modelPath)) {
        emit statusChanged("Không tìm thấy file model: " + modelPath);
        return false;
    }

    m_model = tflite::FlatBufferModel::BuildFromFile(modelPath.toUtf8().constData());
    if (!m_model) {
        emit statusChanged("Không đọc được file TFLite");
        return false;
    }

    tflite::ops::builtin::BuiltinOpResolver resolver;
    tflite::InterpreterBuilder builder(*m_model, resolver);
    builder(&m_interpreter);
    if (!m_interpreter) {
        emit statusChanged("Không tạo được TFLite Interpreter");
        return false;
    }

    m_interpreter->SetNumThreads(4); // Tận dụng 4 nhân ARM trên Raspberry Pi
    if (m_interpreter->AllocateTensors() != kTfLiteOk) {
        emit statusChanged("Lỗi AllocateTensors()");
        return false;
    }

    TfLiteTensor *input = m_interpreter->input_tensor(0);
    if (!input || input->dims->size < 4) {
        emit statusChanged("Kích thước input tensor không hợp lệ");
        return false;
    }

    m_inputHeight = input->dims->data[1];
    m_inputWidth = input->dims->data[2];
    m_inputChannels = input->dims->data[3];
    m_isQuantized = (input->type == kTfLiteUInt8);
    return true;
}

float AiController::runInference(const QImage &rgbFrame) {
    if (!m_interpreter) return 0.0f;

    QImage resized = rgbFrame.scaled(m_inputWidth, m_inputHeight,
                                     Qt::IgnoreAspectRatio,
                                     Qt::FastTransformation);
    TfLiteTensor *input = m_interpreter->input_tensor(0);

    if (m_isQuantized) {
        uint8_t *dst = input->data.uint8;
        for (int y = 0; y < m_inputHeight; ++y) {
            const uchar *line = resized.constScanLine(y);
            std::memcpy(dst + y * m_inputWidth * m_inputChannels,
                        line,
                        m_inputWidth * m_inputChannels);
        }
    } else {
        float *dst = input->data.f;
        for (int y = 0; y < m_inputHeight; ++y) {
            const uchar *line = resized.constScanLine(y);
            for (int x = 0; x < m_inputWidth * m_inputChannels; ++x) {
                // Nếu model MobileNetV2 dùng [-1..1]:
                *dst++ = (line[x] / 127.5f) - 1.0f;
            }
        }
    }

    if (m_interpreter->Invoke() != kTfLiteOk) {
        return 0.0f;
    }

    // Model SSD (TFLite_Detection_PostProcess) có 4 output:
    //   0 = box [ymin, xmin, ymax, xmax], 1 = lớp, 2 = score, 3 = số box
    // Score của người nằm ở output 2, KHÔNG phải output 0 (output 0 là tọa độ box).
    if (m_interpreter->outputs().size() == 4) {
        const TfLiteTensor *classes = m_interpreter->output_tensor(1);
        const TfLiteTensor *scores = m_interpreter->output_tensor(2);
        const TfLiteTensor *countTensor = m_interpreter->output_tensor(3);
        if (classes->type != kTfLiteFloat32 || scores->type != kTfLiteFloat32 ||
            countTensor->type != kTfLiteFloat32) {
            return 0.0f;
        }

        const int maxBoxes = static_cast<int>(std::min(classes->bytes, scores->bytes) / sizeof(float));
        const int count = std::min(static_cast<int>(countTensor->data.f[0]), maxBoxes);
        const int personClass = 0; // Nhãn COCO: 0 = person

        float best = 0.0f;
        for (int i = 0; i < count; ++i) {
            if (static_cast<int>(classes->data.f[i]) == personClass) {
                best = std::max(best, scores->data.f[i]);
            }
        }
        qDebug() << "[AI] SSD boxes:" << count << "personScore:" << best;
        return best;
    }

    // Model phân loại: output là xác suất person ([1,1] hoặc [1,2] với index 1 là person)
    TfLiteTensor *output = m_interpreter->output_tensor(0);
    if (!output) return 0.0f;

    int numElements = 1;
    for (int i = 0; i < output->dims->size; ++i) {
        numElements *= output->dims->data[i];
    }

    int personIdx = (numElements >= 2) ? 1 : 0;
    float score = (output->type == kTfLiteUInt8)
                      ? (output->data.uint8[personIdx] - output->params.zero_point) * output->params.scale
                      : output->data.f[personIdx];

    qDebug() << "[AI] numElements:" << numElements << "personScore:" << score;
    return score;
}

void AiController::startDetection(const QString &modelPath) {
    // Ràng buộc 2: Báo CallController tự ngắt cuộc gọi WebRTC để nhả /dev/video0
    emit detectionStarting();

    if (m_isRunning) {
        stopDetection();
    }

    if (!loadModel(modelPath)) {
        return;
    }

    const QString videoDev = m_selectedVideoDevice.isEmpty()
                                 ? QStringLiteral("/dev/video0")
                                 : m_selectedVideoDevice;

    const QString desc = QStringLiteral(
                             "v4l2src device=%1 ! "
                             "video/x-raw,width=640,height=480,framerate=15/1 ! "
                             "videoconvert ! video/x-raw,format=RGB ! "
                             "appsink name=aisink emit-signals=true max-buffers=1 drop=true sync=false")
                             .arg(videoDev);

    qDebug() << "[AI] Video device:" << videoDev;

    GError *error = nullptr;
    m_pipeline = gst_parse_launch(desc.toUtf8().constData(), &error);

    if (!m_pipeline || error) {
        QString errMsg = error ? QString::fromUtf8(error->message) : "Không tạo được pipeline AI";
        if (error) g_error_free(error);
        m_pipeline = nullptr;
        emit statusChanged("Lỗi pipeline AI: " + errMsg);
        return;
    }

    GstElement *sink = gst_bin_get_by_name(GST_BIN(m_pipeline), "aisink");
    if (!sink) {
        emit statusChanged("Không tìm thấy appsink");
        stopDetection();
        return;
    }

    g_signal_connect(sink, "new-sample", G_CALLBACK(onNewSample), this);
    gst_object_unref(sink);

    m_isShowingCamera = m_continuousMode;
    m_lastPersonTimer.invalidate();
    m_fpsTimer.start();
    m_isRunning = true;

    gst_element_set_state(m_pipeline, GST_STATE_PLAYING);
    emit cameraDisplayChanged(m_continuousMode);
    emit statusChanged(m_continuousMode
                           ? "Chế độ liên tục: Luôn hiển thị camera"
                           : "Chế độ tiết kiệm: Đang quét ngầm (chờ phát hiện người)...");
}

void AiController::stopDetection() {
    m_isRunning = false;

    if (m_pipeline) {
        gst_element_set_state(m_pipeline, GST_STATE_NULL);
        gst_object_unref(m_pipeline);
        m_pipeline = nullptr;
    }

    QMutexLocker locker(&m_inferMutex);
    m_interpreter.reset();
    m_model.reset();

    m_isShowingCamera = false;
    if (m_provider) {
        m_provider->setFrame(QImage()); // Xóa ảnh cũ trên màn hình
    }

    emit cameraDisplayChanged(false);
    emit resultsUpdated({}, "Đã dừng nhận diện", 0.0);
    emit statusChanged("Đã dừng AI");
}

void AiController::setContinuousMode(bool enabled) {
    if (m_continuousMode == enabled)
        return;

    m_continuousMode = enabled;
    emit continuousModeChanged(m_continuousMode);

    if (!m_isRunning)
        return;

    if (m_continuousMode) {
        // Chuyển sang Liên tục -> bật hiển thị camera ngay lập tức
        m_isShowingCamera = true;
        emit cameraDisplayChanged(true);
        emit statusChanged("Chế độ liên tục: Luôn hiển thị camera");
    } else {
        // Quay lại Tiết kiệm -> bắt đầu đếm lại 3s nếu hiện không thấy người
        m_lastPersonTimer.restart();
        emit statusChanged("Chế độ tiết kiệm: Tự tắt camera sau 3s không có người");
    }
}

static QString detectPlaybackDevice() {
    QFile pcmFile(QStringLiteral("/proc/asound/pcm"));
    if (!pcmFile.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return QString();
    }

    QString firstDevice;
    QString preferredDevice;
    QTextStream in(&pcmFile);

    while (!in.atEnd()) {
        const QString line = in.readLine().trimmed();
        // Bỏ qua các thiết bị chỉ có thu âm (capture), ví dụ mic webcam
        if (!line.contains(QLatin1String("playback"))) {
            continue;
        }

        // Định dạng dòng: "01-00: USB Audio : USB Audio : playback 1 : capture 1"
        const QString idPart = line.section(QLatin1Char(':'), 0, 0).trimmed();
        const QStringList nums = idPart.split(QLatin1Char('-'));
        if (nums.size() != 2) {
            continue;
        }

        bool okCard = false, okDev = false;
        const int card = nums[0].toInt(&okCard);
        const int dev = nums[1].toInt(&okDev);
        if (!okCard || !okDev) {
            continue;
        }

        const QString alsaDev = QStringLiteral("plughw:%1,%2").arg(card).arg(dev);
        if (firstDevice.isEmpty()) {
            firstDevice = alsaDev;
        }

        // Ưu tiên tai nghe / USB Sound Card nếu đang cắm
        if (preferredDevice.isEmpty() &&
            (line.contains(QLatin1String("USB"), Qt::CaseInsensitive) ||
             line.contains(QLatin1String("Headphone"), Qt::CaseInsensitive))) {
            preferredDevice = alsaDev;
        }
    }

    return preferredDevice.isEmpty() ? firstDevice : preferredDevice;
}

void AiController::playAlertSound(const QString &filePath) {
    qDebug() << "[AUDIO] Bắt đầu playAlertSound:" << filePath;

    if (!QFile::exists(filePath)) {
        emit statusChanged("Không tìm thấy file âm thanh: " + filePath);
        qDebug() << "[AUDIO] Không tìm thấy file:" << filePath;
        return;
    }

    const QString device = m_selectedAudioOutput.isEmpty()
                               ? detectPlaybackDevice()
                               : m_selectedAudioOutput;
    qDebug() << "[AUDIO] Thiết bị phát:" << (device.isEmpty() ? "autoaudiosink" : device);

    QStringList args = {
        QStringLiteral("filesrc"), QStringLiteral("location=") + filePath,
        QStringLiteral("!"), QStringLiteral("decodebin"),
        QStringLiteral("!"), QStringLiteral("audioconvert"),
        QStringLiteral("!"), QStringLiteral("audioresample"),
        QStringLiteral("!")
    };

    if (!device.isEmpty()) {
        qDebug() << "[AUDIO] Tự chọn thiết bị:" << device;
        args << QStringLiteral("alsasink") << QStringLiteral("device=") + device;
    } else {
        qDebug() << "[AUDIO] Không dò được ALSA card, dùng autoaudiosink";
        args << QStringLiteral("autoaudiosink");
    }

    auto *proc = new QProcess(this);
    connect(proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            this, [proc](int code, QProcess::ExitStatus) {
                if (code != 0) {
                    qDebug() << "[AUDIO] Lỗi gst-launch:" << proc->readAllStandardError();
                }
                proc->deleteLater();
            });

    proc->start(QStringLiteral("gst-launch-1.0"), args);
}

GstFlowReturn AiController::onNewSample(GstElement *sink, gpointer user_data) {
    auto *self = static_cast<AiController *>(user_data);
    GstSample *sample = gst_app_sink_pull_sample(GST_APP_SINK(sink));
    if (!sample) return GST_FLOW_OK;

    if (!self->m_isRunning) {
        gst_sample_unref(sample);
        return GST_FLOW_OK;
    }

    GstBuffer *buffer = gst_sample_get_buffer(sample);
    GstCaps *caps = gst_sample_get_caps(sample);
    if (!buffer || !caps) {
        gst_sample_unref(sample);
        return GST_FLOW_OK;
    }

    GstStructure *s = gst_caps_get_structure(caps, 0);
    int width = 0, height = 0;
    gst_structure_get_int(s, "width", &width);
    gst_structure_get_int(s, "height", &height);

    GstMapInfo map;
    if (gst_buffer_map(buffer, &map, GST_MAP_READ) && width > 0 && height > 0) {
        int stride = GST_ROUND_UP_4(width * 3);
        if (static_cast<int>(map.size) >= stride * height) {
            QImage frame(map.data, width, height, stride, QImage::Format_RGB888);

            QMutexLocker locker(&self->m_inferMutex);
            static QElapsedTimer throttleTimer;
            static QList<bool> recentHits;
            const qint64 chuKyMs = 500;
            const int soFrameXet = 3;
            const int soFrameCan = 2;

            if (throttleTimer.isValid() && throttleTimer.elapsed() < chuKyMs) {
                gst_buffer_unmap(buffer, &map);
                gst_sample_unref(sample);
                return GST_FLOW_OK;
            }
            throttleTimer.restart();

            qint64 startMs = self->m_fpsTimer.elapsed();
            float personScore = self->runInference(frame);
            double elapsedMs = std::max<qint64>(1, self->m_fpsTimer.elapsed() - startMs);
            double fps = 1000.0 / elapsedMs;

            bool rawDetected = (personScore >= self->m_personThreshold);
            recentHits.append(rawDetected);
            while (recentHits.size() > soFrameXet) {
                recentHits.removeFirst();
            }
            int hitCount = 0;
            for (bool h : recentHits) {
                if (h) ++hitCount;
            }
            bool detected = (hitCount >= soFrameCan);

            QVariantList detections;
            QString summary;

            if (self->m_continuousMode) {
                // Chế độ liên tục: luôn đẩy frame ra màn hình, vẫn hiển thị % để bạn debug mô hình
                bool needShowSignal = !self->m_isShowingCamera;
                self->m_isShowingCamera = true;

                if (self->m_provider) {
                    self->m_provider->setFrame(frame.copy());
                }

                summary = detected
                              ? QString("[Liên tục] Phát hiện NGƯỜI (%1%)").arg(qRound(personScore * 100))
                              : QString("[Liên tục] Không có người (%1%)").arg(qRound(personScore * 100));

                QMetaObject::invokeMethod(self, [self, needShowSignal, detections, summary, fps]() {
                    if (needShowSignal) {
                        emit self->cameraDisplayChanged(true);
                    }
                    emit self->frameUpdated();
                    emit self->resultsUpdated(detections, summary, fps);
                }, Qt::QueuedConnection);
            } else if (detected) {
                // Chế độ tiết kiệm - Có người -> reset bộ đếm 3s và bật hiển thị camera
                self->m_lastPersonTimer.restart();
                bool needShowSignal = !self->m_isShowingCamera;
                self->m_isShowingCamera = true;

                if (self->m_provider) {
                    self->m_provider->setFrame(frame.copy());
                }

                summary = QString("[Tiết kiệm] Phát hiện NGƯỜI (%1%)").arg(qRound(personScore * 100));

                QMetaObject::invokeMethod(self, [self, needShowSignal, detections, summary, fps]() {
                    if (needShowSignal) {
                        emit self->cameraDisplayChanged(true);
                        emit self->statusChanged("Đang hiển thị camera (phát hiện người)");
                    }
                    emit self->frameUpdated();
                    emit self->resultsUpdated(detections, summary, fps);
                }, Qt::QueuedConnection);
            } else {
                // Chế độ tiết kiệm - Không phát hiện người
                if (self->m_isShowingCamera) {
                    if (!self->m_lastPersonTimer.isValid()) {
                        self->m_lastPersonTimer.start();
                    }
                    qint64 idleMs = self->m_lastPersonTimer.elapsed();
                    if (idleMs >= self->m_hideDelayMs) {
                        self->m_isShowingCamera = false;
                        if (self->m_provider) {
                            self->m_provider->setFrame(QImage());
                        }
                        summary = "[Tiết kiệm] Không có người (>3s) - Đã ẩn camera";
                        QMetaObject::invokeMethod(self, [self, detections, summary, fps]() {
                            emit self->cameraDisplayChanged(false);
                            emit self->statusChanged("Chế độ tiết kiệm: Đang quét ngầm (chờ phát hiện người)...");
                            emit self->resultsUpdated(detections, summary, fps);
                        }, Qt::QueuedConnection);
                    } else {
                        if (self->m_provider) {
                            self->m_provider->setFrame(frame.copy());
                        }
                        double remainSec = (self->m_hideDelayMs - idleMs) / 1000.0;
                        summary = QString("[Tiết kiệm] Không thấy người (tắt sau %1s)").arg(remainSec, 0, 'f', 1);
                        QMetaObject::invokeMethod(self, [self, detections, summary, fps]() {
                            emit self->frameUpdated();
                            emit self->resultsUpdated(detections, summary, fps);
                        }, Qt::QueuedConnection);
                    }
                } else {
                    summary = QString("[Tiết kiệm] Không có người (%1%) - Đang ẩn camera").arg(qRound(personScore * 100));
                    QMetaObject::invokeMethod(self, [self, detections, summary, fps]() {
                        emit self->resultsUpdated(detections, summary, fps);
                    }, Qt::QueuedConnection);
                }
            }
        }
        gst_buffer_unmap(buffer, &map);
    }

    gst_sample_unref(sample);
    return GST_FLOW_OK;
}

void AiController::sendEmailAlert(const QString &message) {
    if (m_smtpUser.isEmpty() || m_smtpPass.isEmpty() || m_targetEmail.isEmpty()) {
        emit statusChanged("Thiếu cấu hình email gửi/nhận hoặc App Password");
        return;
    }

    const QString serverIp = qEnvironmentVariable("IP_SERVER").trimmed();
    auto *nam = new QNetworkAccessManager(this);
    const QUrl configUrl = serverIp.isEmpty()
                               ? QUrl()
                               : QUrl(QStringLiteral("http://%1:8000/config.json").arg(serverIp));
    QNetworkReply *reply = nam->get(QNetworkRequest(configUrl));

    connect(reply, &QNetworkReply::finished, this, [this, nam, reply, message]() {
        QString peerUrl;
        if (reply->error() == QNetworkReply::NoError) {
            const QJsonDocument doc = QJsonDocument::fromJson(reply->readAll());
            if (doc.isObject()) {
                peerUrl = doc.object().value("web_url").toString();
            }
        } else {
            qDebug() << "[EMAIL] Không tải được config.json:" << reply->errorString();
        }
        reply->deleteLater();
        nam->deleteLater();

        // Gửi email SMTP với biến peerUrl vừa lấy được
        auto *socket = new QSslSocket(this);
        auto *step = new int(0);
        auto *buffer = new QByteArray();

        emit statusChanged("Đang gửi email cảnh báo...");

        connect(socket, &QSslSocket::errorOccurred, this, [this, socket, step, buffer](QAbstractSocket::SocketError) {
            emit statusChanged("Gửi email thất bại: " + socket->errorString());
            socket->deleteLater();
            delete step;
            delete buffer;
        });

        connect(socket, &QSslSocket::readyRead, this, [this, socket, step, buffer, message, peerUrl]() {
            *buffer += socket->readAll();
            if (!buffer->endsWith("\r\n"))
                return;

            const QByteArray resp = *buffer;
            buffer->clear();

            auto sendLine = [socket](const QByteArray &line) {
                socket->write(line + "\r\n");
            };

            if (resp.startsWith('4') || resp.startsWith('5')) {
                emit statusChanged("Lỗi SMTP: " + QString::fromUtf8(resp.trimmed()));
                socket->disconnectFromHost();
                return;
            }

            switch (*step) {
            case 0: // Chờ 220 -> gửi EHLO
                if (resp.startsWith("220")) {
                    sendLine("EHLO localhost");
                    *step = 1;
                }
                break;
            case 1: // Chờ 250 cuối cùng -> AUTH LOGIN
                if (resp.contains("250 ")) {
                    sendLine("AUTH LOGIN");
                    *step = 2;
                }
                break;
            case 2: // Chờ 334 -> gửi email base64
                if (resp.startsWith("334")) {
                    sendLine(m_smtpUser.toUtf8().toBase64());
                    *step = 3;
                }
                break;
            case 3: // Chờ 334 -> gửi App Password base64
                if (resp.startsWith("334")) {
                    QString cleanPass = m_smtpPass;
                    cleanPass.remove(' ');
                    sendLine(cleanPass.toUtf8().toBase64());
                    *step = 4;
                }
                break;
            case 4: // Chờ 235 -> MAIL FROM
                if (resp.startsWith("235")) {
                    sendLine("MAIL FROM:<" + m_smtpUser.toUtf8() + ">");
                    *step = 5;
                }
                break;
            case 5: // Chờ 250 -> RCPT TO
                if (resp.startsWith("250")) {
                    sendLine("RCPT TO:<" + m_targetEmail.toUtf8() + ">");
                    *step = 6;
                }
                break;
            case 6: // Chờ 250 -> DATA
                if (resp.startsWith("250")) {
                    sendLine("DATA");
                    *step = 7;
                }
                break;
            case 7: // Chờ 354 -> gửi nội dung email
                if (resp.startsWith("354")) {
                    const QString subjectUtf8 = QString::fromUtf8("Cảnh báo chuông cửa Raspberry Pi");
                    const QByteArray encodedSubject = "=?UTF-8?B?" + subjectUtf8.toUtf8().toBase64() + "?=";
                    const QString timestamp = QDateTime::currentDateTime().toString("dd/MM/yyyy HH:mm:ss");

                    QByteArray emailData;
                    emailData += "From: <" + m_smtpUser.toUtf8() + ">\r\n";
                    emailData += "To: <" + m_targetEmail.toUtf8() + ">\r\n";
                    emailData += "Subject: " + encodedSubject + "\r\n";
                    emailData += "MIME-Version: 1.0\r\n";
                    emailData += "Content-Type: text/plain; charset=UTF-8\r\n\r\n";
                    emailData += message.toUtf8() + "\r\n";
                    if (!peerUrl.isEmpty()) {
                        emailData += "Mở cuộc gọi: " + peerUrl.toUtf8() + "\r\n";
                    }
                    emailData += "Thời gian: " + timestamp.toUtf8() + "\r\n";
                    emailData += ".\r\n";

                    socket->write(emailData);
                    *step = 8;
                }
                break;
            case 8: // Chờ 250 -> hoàn tất & QUIT
                if (resp.startsWith("250")) {
                    emit statusChanged("Đã gửi email cảnh báo thành công!");
                    sendLine("QUIT");
                    socket->disconnectFromHost();
                    socket->deleteLater();
                    delete step;
                    delete buffer;
                }
                break;
            }
        });

        socket->connectToHostEncrypted(m_smtpHost, m_smtpPort);
    });
}