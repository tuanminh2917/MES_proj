#pragma once
#include <QObject>
#include <QImage>
#include <QMutex>
#include <QQuickImageProvider>
#include <QVariantList>
#include <gst/gst.h>
#include <gst/webrtc/webrtc.h>
#include "signalingclient.h"

class RemoteImageProvider : public QQuickImageProvider {
public:
    RemoteImageProvider();
    QImage requestImage(const QString &id, QSize *size, const QSize &requestedSize) override;
    void setFrame(const QImage &img);

private:
    QMutex m_mutex;
    QImage m_frame;
};

class callcontroller : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool callRequestPending READ callRequestPending NOTIFY callRequestPendingChanged)

    Q_PROPERTY(QVariantList videoInputDevices READ videoInputDevices NOTIFY devicesChanged)
    Q_PROPERTY(QVariantList audioInputDevices READ audioInputDevices NOTIFY devicesChanged)
    Q_PROPERTY(QVariantList audioOutputDevices READ audioOutputDevices NOTIFY devicesChanged)

    Q_PROPERTY(QString selectedVideoDevice READ selectedVideoDevice WRITE setSelectedVideoDevice NOTIFY selectedDevicesChanged)
    Q_PROPERTY(QString selectedAudioInput READ selectedAudioInput WRITE setSelectedAudioInput NOTIFY selectedDevicesChanged)
    Q_PROPERTY(QString selectedAudioOutput READ selectedAudioOutput WRITE setSelectedAudioOutput NOTIFY selectedDevicesChanged)
public:
    explicit callcontroller(RemoteImageProvider *provider,
                            RemoteImageProvider *localProvider = nullptr,
                            QObject *parent = nullptr);
    ~callcontroller() override;
    // Q_INVOKABLE: Cho phép gọi trực tiếp từ QML
    Q_INVOKABLE void connectSignaling(const QString &url);
    Q_INVOKABLE void startCall();
    Q_INVOKABLE void hangUp();

    bool callRequestPending() const { return m_callRequestPending; }
    Q_INVOKABLE void clearCallRequest();

    QVariantList videoInputDevices() const { return m_videoInputDevices; }
    QVariantList audioInputDevices() const { return m_audioInputDevices; }
    QVariantList audioOutputDevices() const { return m_audioOutputDevices; }

    QString selectedVideoDevice() const { return m_selectedVideoDevice; }
    QString selectedAudioInput() const { return m_selectedAudioInput; }
    QString selectedAudioOutput() const { return m_selectedAudioOutput; }

    void setSelectedVideoDevice(const QString &dev);
    void setSelectedAudioInput(const QString &dev);
    void setSelectedAudioOutput(const QString &dev);

    Q_INVOKABLE void refreshDevices();
    Q_INVOKABLE void applyDeviceChanges();

signals:
    void statusChanged(const QString &msg);
    void remoteFrameUpdated();
    void localFrameUpdated();
    void callStarting();

    void callRequestPendingChanged(bool pending);
    void incomingCallPopupRequested();

    void devicesChanged();
    void selectedDevicesChanged();
private:
    static GstFlowReturn onNewSample(GstElement *sink, gpointer user_data);
    static void onPadAdded(GstElement *webrtc, GstPad *pad, gpointer user_data);
    static void onNegotiationNeeded(GstElement *webrtc, gpointer user_data);
    static void onIceCandidate(GstElement *webrtc, guint mline_index, gchar *candidate, gpointer user_data);
    static GstFlowReturn onNewLocalSample(GstElement *sink, gpointer user_data);

    void onSdpReceived(const QString &type, const QString &sdp);
    void onIceReceived(int sdpMLineIndex, const QString &candidate);

    guint m_busWatchId = 0;

    QVariantList m_videoInputDevices;
    QVariantList m_audioInputDevices;
    QVariantList m_audioOutputDevices;

    QString m_selectedVideoDevice;
    QString m_selectedAudioInput;
    QString m_selectedAudioOutput;

    RemoteImageProvider *m_provider; // lưu frame video remote (nhận từ peer).
    RemoteImageProvider *m_localProvider = nullptr;// lưu frame camera local (ô PiP góc phải dưới).
    signalingclient m_signaling;
    GstElement *m_pipeline = nullptr;  // con trỏ tới GStreamer pipeline chính.
    GstElement *m_webrtc = nullptr; // con trỏ tới element webrtcbin (name=webrtc).

    bool m_callRequestPending = false; // cờ đánh dấu đang có yêu cầu cuộc gọi đến.
};