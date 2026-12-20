#ifndef AICONTROLLER_H
#define AICONTROLLER_H

#include <QObject>
#include <QString>
#include <QVariantList>
#include <QImage>
#include <QElapsedTimer>
#include <QMutex>
#include <gst/gst.h>
#include <memory>
#include <QNetworkAccessManager>

// Forward declaration từ callcontroller.h
class RemoteImageProvider;

namespace tflite {
class FlatBufferModel;
class Interpreter;
}

class AiController : public QObject {
    Q_OBJECT
public:
    explicit AiController(RemoteImageProvider *provider, QObject *parent = nullptr);
    ~AiController() override;

    Q_INVOKABLE void startDetection(const QString &modelPath);
    Q_INVOKABLE void stopDetection();
    Q_INVOKABLE void sendSmsAlert(const QString &message = QStringLiteral("Cảnh báo: Phát hiện có người trước cửa!"));

signals:
    void statusChanged(const QString &msg);
    void frameUpdated();
    void cameraDisplayChanged(bool visible);
    void resultsUpdated(const QVariantList &detections, const QString &summaryText, double fps);

    // Tín hiệu báo sắp dùng /dev/video0 để CallController tự ngắt cuộc gọi
    void detectionStarting();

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
    float m_personThreshold = 0.6f; // Ngưỡng xác nhận có người (60%)
    int m_hideDelayMs = 3000;       // 3 giây không có người thì tắt hiển thị

    QNetworkAccessManager m_netManager;
    QString m_twilioSid = QStringLiteral("ACxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx"); // hoặc qEnvironmentVariable("TWILIO_ACCOUNT_SID")
    QString m_twilioToken = QStringLiteral("your_auth_token");
    QString m_twilioFrom = QStringLiteral("+1xxxxxxxxxx"); // Số Twilio cấp
    QString m_targetPhone = QStringLiteral("+84xxxxxxxxx"); // Số điện thoại nhận định sẵn
};

#endif // AICONTROLLER_H