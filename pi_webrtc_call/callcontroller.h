#pragma once
#include <QObject>
#include <QImage>
#include <QMutex>
#include <QQuickImageProvider>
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
public:
    explicit callcontroller(RemoteImageProvider *provider, QObject *parent = nullptr);
    ~callcontroller() override;

    Q_INVOKABLE void connectSignaling(const QString &url);
    Q_INVOKABLE void startCall();
    Q_INVOKABLE void hangUp();

signals:
    void statusChanged(const QString &msg);
    void remoteFrameUpdated();
    void callStarting();

private:
    static GstFlowReturn onNewSample(GstElement *sink, gpointer user_data);
    static void onPadAdded(GstElement *webrtc, GstPad *pad, gpointer user_data);
    static void onNegotiationNeeded(GstElement *webrtc, gpointer user_data);
    static void onIceCandidate(GstElement *webrtc, guint mline_index, gchar *candidate, gpointer user_data);

    void onSdpReceived(const QString &type, const QString &sdp);
    void onIceReceived(int sdpMLineIndex, const QString &candidate);

    RemoteImageProvider *m_provider;
    signalingclient m_signaling;
    GstElement *m_pipeline = nullptr;
    GstElement *m_webrtc = nullptr;
};