#ifndef AICONTROLLER_H
#define AICONTROLLER_H

#include "tensorflow/lite/model.h"
#include "tensorflow/lite/interpreter.h"
#include <QObject>
#include <QString>
#include <QVariantList>
#include <QImage>
#include <QElapsedTimer>
#include <QMutex>
#include <gst/gst.h>
#include <memory>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QJsonDocument>
#include <QJsonObject>

// Forward declaration từ callcontroller.h
class RemoteImageProvider;

class AiController : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool continuousMode READ continuousMode WRITE setContinuousMode NOTIFY continuousModeChanged) // Kiểm tra chế độ

    // Trong class AiController (public:)
    Q_PROPERTY(QVariantList videoDevices READ videoDevices NOTIFY devicesChanged)
    Q_PROPERTY(QVariantList audioOutputDevices READ audioOutputDevices NOTIFY devicesChanged)
    Q_PROPERTY(QString selectedVideoDevice READ selectedVideoDevice WRITE setSelectedVideoDevice NOTIFY selectedDevicesChanged)
    Q_PROPERTY(QString selectedAudioOutput READ selectedAudioOutput WRITE setSelectedAudioOutput NOTIFY selectedDevicesChanged)
public:
    explicit AiController(RemoteImageProvider *provider, QObject *parent = nullptr);
    ~AiController() override;

    Q_INVOKABLE void startDetection(const QString &modelPath);
    Q_INVOKABLE void stopDetection();
    Q_INVOKABLE void sendEmailAlert(const QString &message = QStringLiteral("Cảnh báo: Phát hiện có người trước cửa!"));
    bool continuousMode() const { return m_continuousMode; }
    Q_INVOKABLE void setContinuousMode(bool enabled);
    Q_INVOKABLE void playAlertSound(const QString &filePath = QStringLiteral("/opt/sounds/alert.wav"));

    QVariantList videoDevices() const { return m_videoDevices; }
    QVariantList audioOutputDevices() const { return m_audioOutputDevices; }
    QString selectedVideoDevice() const { return m_selectedVideoDevice; }
    QString selectedAudioOutput() const { return m_selectedAudioOutput; }

    Q_INVOKABLE void refreshDevices();
    Q_INVOKABLE void setSelectedVideoDevice(const QString &device);
    Q_INVOKABLE void setSelectedAudioOutput(const QString &device);

signals:
    void statusChanged(const QString &msg);
    void frameUpdated();
    void cameraDisplayChanged(bool visible);
    void resultsUpdated(const QVariantList &detections, const QString &summaryText, double fps);

    // Tín hiệu báo sắp dùng /dev/video0 để CallController tự ngắt cuộc gọi
    void detectionStarting();
    // Chuyển chế độ
    void continuousModeChanged(bool enabled);

    void devicesChanged();
    void selectedDevicesChanged();

private:
    static GstFlowReturn onNewSample(GstElement *sink, gpointer user_data);
    bool loadModel(const QString &modelPath);
    float runInference(const QImage &rgbFrame);

    RemoteImageProvider *m_provider = nullptr;
    GstElement *m_pipeline = nullptr;

    std::unique_ptr<tflite::FlatBufferModel> m_model;
    std::unique_ptr<tflite::Interpreter> m_interpreter;
    int m_inputWidth = 0;
    int m_inputHeight = 0;
    int m_inputChannels = 3;
    bool m_isQuantized = false;

    QMutex m_inferMutex;
    QElapsedTimer m_lastPersonTimer;
    QElapsedTimer m_fpsTimer;
    bool m_isShowingCamera = false;
    bool m_isRunning = false;
    float m_personThreshold = 0.5f; // Ngưỡng xác nhận có người (50%)
    int m_hideDelayMs = 3000;       // 3 giây không có người thì tắt hiển thị

    bool m_continuousMode = false; // false = Chế độ tiết kiệm, true = Chế độ liên tục

    QVariantList m_videoDevices;
    QVariantList m_audioOutputDevices;
    QString m_selectedVideoDevice = QStringLiteral("/dev/video0");
    QString m_selectedAudioOutput; // rỗng = tự dò hoặc fakesink

    QString m_smtpHost = QStringLiteral("smtp.gmail.com");
    quint16 m_smtpPort = 465;
    QString m_smtpUser = qEnvironmentVariable("DOORBELL_EMAIL_USER");
    QString m_smtpPass = qEnvironmentVariable("DOORBELL_EMAIL_PASS");
    QString m_targetEmail = qEnvironmentVariable("DOORBELL_EMAIL_TO");
};

#endif // AICONTROLLER_H