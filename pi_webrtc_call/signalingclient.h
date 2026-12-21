#ifndef SIGNALINGCLIENT_H
#define SIGNALINGCLIENT_H

#pragma once
#include <QObject>
#include <QString>
#include <QWebSocket>

class signalingclient : public QObject {
    Q_OBJECT
public:
    explicit signalingclient(QObject *parent = nullptr);
    void connectToServer(const QString &url);
    void sendSdp(const QString &type, const QString &sdp);
    void sendIce(int sdpMLineIndex, const QString &candidate);

signals:
    void connected();
    void disconnected();
    void sdpReceived(const QString &type, const QString &sdp);
    void iceReceived(int sdpMLineIndex, const QString &candidate);
    void callRequestReceived();

private:
    QWebSocket m_socket;
};

#endif // SIGNALINGCLIENT_H
