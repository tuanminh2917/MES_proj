#include "callcontroller.h"
#include "devicehelper.h"
#include <gst/app/gstappsink.h>
#include <gst/sdp/sdp.h>
#include <QMetaObject>
#include <QFile>
#include <QDebug>

RemoteImageProvider::RemoteImageProvider()
    : QQuickImageProvider(QQuickImageProvider::Image) {}

void RemoteImageProvider::setFrame(const QImage &img) {
    QMutexLocker locker(&m_mutex);
    m_frame = img.copy();
}

QImage RemoteImageProvider::requestImage(const QString &, QSize *size, const QSize &requestedSize) {
    QMutexLocker locker(&m_mutex);
    QImage out = m_frame.isNull() ? QImage(640, 360, QImage::Format_RGB888) : m_frame;
    if (size) *size = out.size();
    if (requestedSize.isValid()) {
        out = out.scaled(requestedSize, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }
    return out;
}

// gọi gst_init(), kết nối toàn bộ signal từ m_signaling sang slot/lambda cập nhật trạng thái và xử lý SDP/ICE.
callcontroller::callcontroller(RemoteImageProvider *provider,
                               RemoteImageProvider *localProvider,
                               QObject *parent)
    : QObject(parent),
    m_provider(provider),
    m_localProvider(localProvider),
    m_pipeline(nullptr),
    m_webrtc(nullptr)
{

    gst_init(nullptr, nullptr);
    refreshDevices();

    connect(&m_signaling, &signalingclient::connected, this, [this]() {
        emit statusChanged("Đã kết nối Signaling WebSocket");
    });
    connect(&m_signaling, &signalingclient::disconnected, this, [this]() {
        emit statusChanged("Mất kết nối Signaling WebSocket");
    });
    // Khi m_signaling phát tín hiệu 'sdpReceived', thực hiện '&callcontroller::onSdpReceived' lớp này (this) quản lý vòng đời
    connect(&m_signaling, &signalingclient::sdpReceived, this, &callcontroller::onSdpReceived);
    connect(&m_signaling, &signalingclient::iceReceived, this, &callcontroller::onIceReceived);

    connect(&m_signaling, &signalingclient::callRequestReceived, this, [this]() {
        m_callRequestPending = true;
        emit callRequestPendingChanged(true);
        emit incomingCallPopupRequested();
    });
}

callcontroller::~callcontroller() {
    hangUp();
}

// cập nhật status và gọi m_signaling.connectToServer(url).
void callcontroller::connectSignaling(const QString &url) {
    emit statusChanged("Đang kết nối WS: " + url);
    m_signaling.connectToServer(url);
}

void callcontroller::clearCallRequest() {
    if (!m_callRequestPending)
        return;

    m_callRequestPending = false;
    emit callRequestPendingChanged(false);
}

void callcontroller::setSelectedVideoDevice(const QString &dev) {
    if (m_selectedVideoDevice == dev) return;
    m_selectedVideoDevice = dev;
    emit selectedDevicesChanged();
}

void callcontroller::setSelectedAudioInput(const QString &dev) {
    if (m_selectedAudioInput == dev) return;
    m_selectedAudioInput = dev;
    emit selectedDevicesChanged();
}

void callcontroller::setSelectedAudioOutput(const QString &dev) {
    if (m_selectedAudioOutput == dev) return;
    m_selectedAudioOutput = dev;
    emit selectedDevicesChanged();
}

void callcontroller::refreshDevices() {
    auto containsValue = [](const QVariantList &list, const QString &val) {
        for (const QVariant &item : list) {
            if (item.toMap().value(QStringLiteral("value")).toString() == val) {
                return true;
            }
        }
        return false;
    };

    m_videoInputDevices = DeviceHelper::listVideoDevices();
    m_audioInputDevices = DeviceHelper::listCaptureDevices();
    m_audioOutputDevices = DeviceHelper::listPlaybackDevices();

    if (!m_videoInputDevices.isEmpty() && !containsValue(m_videoInputDevices, m_selectedVideoDevice)) {
        m_selectedVideoDevice = m_videoInputDevices.first().toMap().value(QStringLiteral("value")).toString();
    }
    if (!m_audioInputDevices.isEmpty() && !containsValue(m_audioInputDevices, m_selectedAudioInput)) {
        m_selectedAudioInput = m_audioInputDevices.first().toMap().value(QStringLiteral("value")).toString();
    }
    if (!m_audioOutputDevices.isEmpty() && !containsValue(m_audioOutputDevices, m_selectedAudioOutput)) {
        m_selectedAudioOutput = m_audioOutputDevices.first().toMap().value(QStringLiteral("value")).toString();
    }

    emit devicesChanged();
    emit selectedDevicesChanged();
}

void callcontroller::applyDeviceChanges() {
    if (m_pipeline) {
        emit statusChanged("Đang áp dụng nguồn thiết bị mới lên cuộc gọi...");
        startCall();
    } else {
        emit statusChanged("Đã lưu cấu hình thiết bị (sẽ áp dụng khi bắt đầu gọi)");
    }
}

GstFlowReturn callcontroller::onNewSample(GstElement *sink, gpointer user_data) {
    auto *self = static_cast<callcontroller *>(user_data);
    GstSample *sample = gst_app_sink_pull_sample(GST_APP_SINK(sink));
    if (!sample) return GST_FLOW_ERROR;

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
        // GStreamer canh lề hàng ảnh RGB theo bội số của 4 byte
        int stride = GST_ROUND_UP_4(width * 3);
        if (static_cast<int>(map.size) >= stride * height) {
            QImage img(map.data, width, height, stride, QImage::Format_RGB888);
            self->m_provider->setFrame(img);
            QMetaObject::invokeMethod(self, "remoteFrameUpdated", Qt::QueuedConnection);
        }
        gst_buffer_unmap(buffer, &map);
    }

    gst_sample_unref(sample);
    return GST_FLOW_OK;
}

GstFlowReturn callcontroller::onNewLocalSample(GstElement *sink, gpointer user_data) {
    auto *self = static_cast<callcontroller *>(user_data);
    GstSample *sample = nullptr;
    g_signal_emit_by_name(sink, "pull-sample", &sample);
    if (!sample)
        return GST_FLOW_OK;

    GstCaps *caps = gst_sample_get_caps(sample);
    GstStructure *st = caps ? gst_caps_get_structure(caps, 0) : nullptr;
    int width = 0, height = 0;
    if (st) {
        gst_structure_get_int(st, "width", &width);
        gst_structure_get_int(st, "height", &height);
    }

    GstBuffer *buffer = gst_sample_get_buffer(sample);
    GstMapInfo map;
    if (width > 0 && height > 0 && buffer && gst_buffer_map(buffer, &map, GST_MAP_READ)) {
        const int bytesPerLine = static_cast<int>(map.size) / height;
        qDebug() << "[LOCAL]" << width << "x" << height
                 << "map.size:" << map.size << "bytesPerLine:" << bytesPerLine;
        QImage frame(map.data, width, height, bytesPerLine, QImage::Format_RGBA8888);
        if (self->m_localProvider) {
            self->m_localProvider->setFrame(frame.copy());
        }
        gst_buffer_unmap(buffer, &map);

        QMetaObject::invokeMethod(self, [self]() {
            emit self->localFrameUpdated();
        }, Qt::QueuedConnection);
    }

    gst_sample_unref(sample);
    return GST_FLOW_OK;
}
// Đọc media và encoding-name trong caps của pad mới để dựng động nhánh fakesink (aux), alsasink (audio), hoặc appsink (video).
void callcontroller::onPadAdded(GstElement *webrtc, GstPad *pad, gpointer user_data) {
    Q_UNUSED(webrtc);
    auto *self = static_cast<callcontroller *>(user_data);
    if (GST_PAD_DIRECTION(pad) != GST_PAD_SRC) return;

    GstObject *padParent = gst_object_get_parent(GST_OBJECT(pad)/*Ép kiểu*/);
    GstObject *targetBinObj = padParent ? gst_object_get_parent(padParent) : nullptr; // Lấy bin
    GstBin *targetBin = targetBinObj ? GST_BIN(targetBinObj) : GST_BIN(self->m_pipeline); // Ép kiểu bin

    // Kiểm tra pad để tạo các luồng
    GstCaps *caps = gst_pad_get_current_caps(pad);
    if (!caps) caps = gst_pad_query_caps(pad, nullptr);

    const gchar *media = nullptr;
    const gchar *encoding = nullptr;
    if (caps && !gst_caps_is_empty(caps)) {
        const GstStructure *st = gst_caps_get_structure(caps, 0);
        media = gst_structure_get_string(st, "media");
        encoding = gst_structure_get_string(st, "encoding-name");
    }

    bool isAuxStream = (encoding && (g_ascii_strcasecmp(encoding, "rtx") == 0 ||
                                     g_ascii_strcasecmp(encoding, "red") == 0 ||
                                     g_ascii_strcasecmp(encoding, "ulpfec") == 0));

    // 1. Luồng phụ trợ (rtx/red/ulpfec) -> fakesink
    if (isAuxStream) {
        if (caps) gst_caps_unref(caps);
        GstElement *fakesink = gst_element_factory_make("fakesink", nullptr);
        if (fakesink && targetBin) {
            g_object_set(fakesink, "sync", FALSE, "async", FALSE, nullptr);
            gst_bin_add(targetBin, fakesink);
            gst_element_sync_state_with_parent(fakesink);
            GstPad *sinkPad = gst_element_get_static_pad(fakesink, "sink");
            gst_pad_link(pad, sinkPad);
            gst_object_unref(sinkPad);
        }
        if (targetBinObj) gst_object_unref(targetBinObj);
        if (padParent) gst_object_unref(padParent);
        return;
    }

    // 2. [MỚI] Luồng âm thanh (Opus) từ trình duyệt -> Loa theo thiết bị người dùng chọn
    if (media && g_strcmp0(media, "audio") == 0) {
        if (caps) gst_caps_unref(caps);
        GstElement *adepay = gst_element_factory_make("rtpopusdepay", nullptr);
        GstElement *adec = gst_element_factory_make("opusdec", nullptr);
        GstElement *aconv = gst_element_factory_make("audioconvert", nullptr);
        GstElement *aresample = gst_element_factory_make("audioresample", nullptr);

        const QString playDev = self->m_selectedAudioOutput;
        qDebug() << "[CALL] Speaker:" << (playDev.isEmpty() ? "autoaudiosink" : playDev);

        GstElement *asink = playDev.isEmpty()
                                ? gst_element_factory_make("autoaudiosink", nullptr)
                                : gst_element_factory_make("alsasink", nullptr);

        if (targetBin && adepay && adec && aconv && aresample && asink) {
            if (!playDev.isEmpty()) {
                g_object_set(asink, "device", playDev.toUtf8().constData(), nullptr);
            }
            g_object_set(asink, "sync", FALSE, nullptr);
            gst_bin_add_many(targetBin, adepay, adec, aconv, aresample, asink, nullptr);
            if (gst_element_link_many(adepay, adec, aconv, aresample, asink, nullptr)) {
                gst_element_sync_state_with_parent(asink);
                gst_element_sync_state_with_parent(aresample);
                gst_element_sync_state_with_parent(aconv);
                gst_element_sync_state_with_parent(adec);
                gst_element_sync_state_with_parent(adepay);

                GstPad *sinkPad = gst_element_get_static_pad(adepay, "sink");
                gst_pad_link(pad, sinkPad); // nối với webrtcbin
                gst_object_unref(sinkPad);
            }
        }
        if (targetBinObj) gst_object_unref(targetBinObj);
        if (padParent) gst_object_unref(padParent);
        return;
    }

    if (caps) gst_caps_unref(caps); // giảm 1

    // 3. Luồng video (VP8) từ trình duyệt -> appsink (giữ nguyên)
    GstElement *depay = gst_element_factory_make("rtpvp8depay", nullptr);
    GstElement *dec = gst_element_factory_make("vp8dec", nullptr);
    GstElement *conv = gst_element_factory_make("videoconvert", nullptr);
    GstElement *capsfilter = gst_element_factory_make("capsfilter", nullptr);
    GstElement *sink = gst_element_factory_make("appsink", nullptr);

    if (!targetBin || !depay || !dec || !conv || !capsfilter || !sink) {
        if (depay) gst_object_unref(depay);
        if (dec) gst_object_unref(dec);
        if (conv) gst_object_unref(conv);
        if (capsfilter) gst_object_unref(capsfilter);
        if (sink) gst_object_unref(sink);
        if (targetBinObj) gst_object_unref(targetBinObj);
        if (padParent) gst_object_unref(padParent);
        return;
    }

    GstCaps *rgbCaps = gst_caps_new_simple("video/x-raw",
                                           "format", G_TYPE_STRING, "RGB",
                                           nullptr);
    g_object_set(capsfilter, "caps", rgbCaps, nullptr);
    gst_caps_unref(rgbCaps);

    g_object_set(sink, "emit-signals", TRUE, "max-buffers", 2, "drop", TRUE, nullptr);
    g_signal_connect(sink, "new-sample", G_CALLBACK(onNewSample), self);

    gst_bin_add_many(targetBin, depay, dec, conv, capsfilter, sink, nullptr);
    if (!gst_element_link_many(depay, dec, conv, capsfilter, sink, nullptr)) {
        if (targetBinObj) gst_object_unref(targetBinObj);
        if (padParent) gst_object_unref(padParent);
        return;
    }

    gst_element_sync_state_with_parent(sink);
    gst_element_sync_state_with_parent(capsfilter);
    gst_element_sync_state_with_parent(conv);
    gst_element_sync_state_with_parent(dec);
    gst_element_sync_state_with_parent(depay);

    GstPad *sinkPad = gst_element_get_static_pad(depay, "sink");
    GstPadLinkReturn ret = gst_pad_link(pad, sinkPad); // nối với webrtcbin
    gst_object_unref(sinkPad);

    if (targetBinObj) gst_object_unref(targetBinObj);
    if (padParent) gst_object_unref(padParent);

    if (ret == GST_PAD_LINK_OK) {
        QMetaObject::invokeMethod(self, [self]() {
            emit self->statusChanged("Đang nhận video & âm thanh từ peer...");
        }, Qt::QueuedConnection);
    }
}

// tạo SDP offer
void callcontroller::onNegotiationNeeded(GstElement *webrtc, gpointer user_data) {
    auto *self = static_cast<callcontroller *>(user_data);
    GstPromise *promise = gst_promise_new_with_change_func(
        +[](GstPromise *p, gpointer data) {
            auto *ctrl = static_cast<callcontroller *>(data);
            const GstStructure *reply = gst_promise_get_reply(p);
            GstWebRTCSessionDescription *offer = nullptr;
            gst_structure_get(reply, "offer", GST_TYPE_WEBRTC_SESSION_DESCRIPTION, &offer, nullptr);
            if (offer) {
                g_signal_emit_by_name(ctrl->m_webrtc, "set-local-description", offer, nullptr);
                gchar *sdp_text = gst_sdp_message_as_text(offer->sdp);
                QString sdpStr = QString::fromUtf8(sdp_text);
                g_free(sdp_text);
                gst_webrtc_session_description_free(offer);

                // Chuyển việc gửi WebSocket và cập nhật UI về luồng chính của Qt
                QMetaObject::invokeMethod(ctrl, [ctrl, sdpStr]() {
                    ctrl->m_signaling.sendSdp("offer", sdpStr);
                    emit ctrl->statusChanged("Đã gửi SDP offer, đang chờ answer...");
                }, Qt::QueuedConnection);
            }
            gst_promise_unref(p);
        },
        self, nullptr);
    g_signal_emit_by_name(webrtc, "create-offer", nullptr, promise);
}

void callcontroller::onIceCandidate(GstElement *, guint mline_index, gchar *candidate, gpointer user_data) {
    auto *self = static_cast<callcontroller *>(user_data);
    if (candidate && candidate[0] != '\0') {
        int index = static_cast<int>(mline_index);
        QString candStr = QString::fromUtf8(candidate);

        // Chuyển việc gửi ICE candidate về luồng chính của Qt
        QMetaObject::invokeMethod(self, [self, index, candStr]() {
            self->m_signaling.sendIce(index, candStr);
        }, Qt::QueuedConnection);
    }
}

void callcontroller::onSdpReceived(const QString &type, const QString &sdpStr) {
    if (!m_webrtc) return;

    GstSDPMessage *sdp = nullptr;
    gst_sdp_message_new(&sdp);
    if (gst_sdp_message_parse_buffer(
            reinterpret_cast<const guint8 *>(sdpStr.toUtf8().constData()), -1, sdp) != GST_SDP_OK) {
        gst_sdp_message_free(sdp);
        return;
    }

    if (type == "offer") {
        GstWebRTCSessionDescription *offer =
            gst_webrtc_session_description_new(GST_WEBRTC_SDP_TYPE_OFFER, sdp);
        g_signal_emit_by_name(m_webrtc, "set-remote-description", offer, nullptr);
        gst_webrtc_session_description_free(offer);

        GstPromise *promise = gst_promise_new_with_change_func(
            +[](GstPromise *p, gpointer data) {
                auto *ctrl = static_cast<callcontroller *>(data);
                const GstStructure *reply = gst_promise_get_reply(p);
                GstWebRTCSessionDescription *answer = nullptr;
                gst_structure_get(reply, "answer", GST_TYPE_WEBRTC_SESSION_DESCRIPTION, &answer, nullptr);
                if (answer) {
                    g_signal_emit_by_name(ctrl->m_webrtc, "set-local-description", answer, nullptr);
                    gchar *sdp_text = gst_sdp_message_as_text(answer->sdp);
                    QString ansStr = QString::fromUtf8(sdp_text);
                    g_free(sdp_text);
                    gst_webrtc_session_description_free(answer);

                    // Chuyển việc gửi SDP answer về luồng chính của Qt
                    QMetaObject::invokeMethod(ctrl, [ctrl, ansStr]() {
                        ctrl->m_signaling.sendSdp("answer", ansStr);
                        emit ctrl->statusChanged("Đã gửi SDP answer, đang kết nối ICE...");
                    }, Qt::QueuedConnection);
                }
                gst_promise_unref(p);
            },
            this, nullptr);
        g_signal_emit_by_name(m_webrtc, "create-answer", nullptr, promise);
    } else if (type == "answer") {
        GstWebRTCSessionDescription *answer =
            gst_webrtc_session_description_new(GST_WEBRTC_SDP_TYPE_ANSWER, sdp);
        g_signal_emit_by_name(m_webrtc, "set-remote-description", answer, nullptr);
        gst_webrtc_session_description_free(answer);
        emit statusChanged("Đã nhận SDP answer, đang kết nối ICE...");
    } else {
        gst_sdp_message_free(sdp);
    }
}

// chuyển về Qt main thread và gọi m_signaling.sendIce(...).
void callcontroller::onIceReceived(int sdpMLineIndex, const QString &candidate) {
    if (!m_webrtc) return;
    g_signal_emit_by_name(m_webrtc, "add-ice-candidate",
                          static_cast<guint>(sdpMLineIndex),
                          candidate.toUtf8().constData());
}
// phát callStarting(), dọn pipeline cũ nếu có, dựng pipeline TX + local preview
void callcontroller::startCall() {
    clearCallRequest(); // sau khi bấm bắt đầu gọi, khóa nút cho tới khi có pop-up cuộc gọi mới
    emit callStarting(); // phát tín hiệu
    if (m_pipeline) {
        hangUp();
    }

    const QString videoDev = m_selectedVideoDevice.isEmpty()
                                 ? QStringLiteral("/dev/video0")
                                 : m_selectedVideoDevice;
    const QString micDev = m_selectedAudioInput;

    qDebug() << "[CALL] Video:" << videoDev
             << "| Mic:" << (micDev.isEmpty() ? "none (dùng silence)" : micDev)
             << "| Speaker:" << (m_selectedAudioOutput.isEmpty() ? "autoaudiosink" : m_selectedAudioOutput);

    const QString audioSrc = micDev.isEmpty()
                                 ? QStringLiteral("audiotestsrc is-live=true wave=silence")
                                 : QStringLiteral("alsasrc device=%1").arg(micDev);

    const QString descStr = QStringLiteral(
                                "webrtcbin name=webrtc stun-server=stun://stun.l.google.com:19302 "
                                "v4l2src device=%1 ! videoconvert ! videoscale ! videorate ! "
                                "video/x-raw,width=640,height=480,framerate=15/1 ! tee name=vtee "
                                "vtee. ! queue max-size-buffers=2 leaky=downstream ! "
                                "vp8enc deadline=1 cpu-used=6 keyframe-max-dist=20 ! rtpvp8pay pt=96 ! "
                                "application/x-rtp,media=video,encoding-name=VP8,payload=96 ! queue ! webrtc.sink_0 "
                                "vtee. ! queue max-size-buffers=1 leaky=downstream ! videoconvert ! "
                                "video/x-raw,format=RGBA ! appsink name=local_sink emit-signals=true max-buffers=1 drop=true sync=false "
                                "%2 ! audioconvert ! audioresample ! "
                                "opusenc ! rtpopuspay pt=111 ! "
                                "application/x-rtp,media=audio,encoding-name=OPUS,payload=111 ! queue ! webrtc.sink_1"
                                ).arg(videoDev, audioSrc);

    const QByteArray descUtf8 = descStr.toUtf8();

    GError *error = nullptr;
    m_pipeline = gst_parse_launch(descUtf8.constData(), &error);

    if (!m_pipeline || error) {
        QString errMsg = error ? QString::fromUtf8(error->message) : "Không tạo được pipeline";
        if (error) g_error_free(error);
        m_pipeline = nullptr;
        emit statusChanged("Lỗi khởi tạo pipeline: " + errMsg);
        return;
    }

    GstElement *localSink = gst_bin_get_by_name(GST_BIN(m_pipeline), "local_sink");
    if (localSink) {
        g_signal_connect(localSink, "new-sample", G_CALLBACK(&callcontroller::onNewLocalSample), this);
        gst_object_unref(localSink);
    }

    m_webrtc = gst_bin_get_by_name(GST_BIN(m_pipeline), "webrtc");
    if (!m_webrtc) {
        emit statusChanged("Lỗi: Không tìm thấy element webrtc trong pipeline");
        hangUp();
        return;
    }

    g_signal_connect(m_webrtc, "on-negotiation-needed", G_CALLBACK(onNegotiationNeeded), this);
    g_signal_connect(m_webrtc, "on-ice-candidate", G_CALLBACK(onIceCandidate), this);
    g_signal_connect(m_webrtc, "pad-added", G_CALLBACK(onPadAdded), this);

    GstBus *bus = gst_element_get_bus(m_pipeline);
    m_busWatchId = gst_bus_add_watch(bus, +[](GstBus *, GstMessage *msg, gpointer data) -> gboolean {
        auto *ctrl = static_cast<callcontroller *>(data);
        if (GST_MESSAGE_TYPE(msg) == GST_MESSAGE_ERROR) {
            GError *err = nullptr;
            gchar *dbg = nullptr;
            gst_message_parse_error(msg, &err, &dbg);
            QString errStr = QString("%1 (%2)")
                                 .arg(err ? QString::fromUtf8(err->message) : "Unknown error")
                                 .arg(dbg ? QString::fromUtf8(dbg).section('\n', 0, 1) : "");
            qDebug() << "[GST ERROR]" << errStr;
            QMetaObject::invokeMethod(ctrl, [ctrl, errStr]() {
                emit ctrl->statusChanged("Lỗi GStreamer: " + errStr);
            }, Qt::QueuedConnection);
            if (err) g_error_free(err);
            g_free(dbg);
        }
        return TRUE;
    }, this);
    gst_object_unref(bus);

    gst_element_set_state(m_pipeline, GST_STATE_PLAYING);
    emit statusChanged("Đang gọi...");
}

// chuyển m_pipeline về GST_STATE_NULL
void callcontroller::hangUp() {
    if (m_busWatchId != 0) {
        g_source_remove(m_busWatchId);
        m_busWatchId = 0;
    }

    if (m_pipeline) {
        gst_element_set_state(m_pipeline, GST_STATE_NULL);
        // Đợi pipeline giải phóng xong v4l2src / alsasrc trước khi hủy
        gst_element_get_state(m_pipeline, nullptr, nullptr, GST_CLOCK_TIME_NONE);

        if (m_webrtc) {
            g_signal_handlers_disconnect_by_data(m_webrtc, this);
            gst_object_unref(m_webrtc);
            m_webrtc = nullptr;
        }

        gst_object_unref(m_pipeline);
        m_pipeline = nullptr;
    }
    emit statusChanged("Đã ngắt cuộc gọi");
}