#include "signalingclient.h"
#include <QJsonDocument>
#include <QJsonObject>

// nối QWebSocket::connected / disconnected ra signal tương ứng,
// và nối textMessageReceived vào lambda parse JSON để phân loại type ("offer", "answer", "ice", "call_request").
signalingclient::signalingclient(QObject *parent) : QObject(parent) {
    connect(&m_socket, &QWebSocket::connected, this, &signalingclient::connected);
    connect(&m_socket, &QWebSocket::disconnected, this, &signalingclient::disconnected);

    connect(&m_socket, &QWebSocket::textMessageReceived, this, [this](const QString &message) {
        const QJsonDocument doc = QJsonDocument::fromJson(message.toUtf8());
        if (!doc.isObject()) return;

        const QJsonObject obj = doc.object();
        const QString type = obj.value("type").toString();

        if (type == "offer" || type == "answer") {
            emit sdpReceived(type, obj.value("sdp").toString());
        } else if (type == "ice") {
            const int mline = obj.value("sdpMLineIndex").toInt(-1);
            const QString cand = obj.value("candidate").toString();
            if (mline >= 0 && !cand.isEmpty()) {
                emit iceReceived(mline, cand);
            }
        }
        else if (type == "call_request") {
            emit callRequestReceived();
            return;
        }
    });
}

void signalingclient::connectToServer(const QString &url) {
    m_socket.open(QUrl(url));
}

void signalingclient::sendSdp(const QString &type, const QString &sdp) {
    QJsonObject obj;
    obj["type"] = type;
    obj["sdp"] = sdp;
    m_socket.sendTextMessage(QString::fromUtf8(QJsonDocument(obj).toJson(QJsonDocument::Compact)));
}

void signalingclient::sendIce(int sdpMLineIndex, const QString &candidate) {
    QJsonObject obj;
    obj["type"] = "ice";
    obj["sdpMLineIndex"] = sdpMLineIndex;
    obj["candidate"] = candidate;
    m_socket.sendTextMessage(QString::fromUtf8(QJsonDocument(obj).toJson(QJsonDocument::Compact)));
}