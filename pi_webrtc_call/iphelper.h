#ifndef IPHELPER_H
#define IPHELPER_H

#pragma once

#include <QAbstractSocket>
#include <QNetworkInterface>
#include <QString>
#include <QStringList>

class IpHelper {
public:
    // Truy cập thể hiện Singleton duy nhất (thread-safe từ C++11 trở lên)
    static IpHelper& instance() {
        static IpHelper s_instance;
        return s_instance;
    }

    // Ngăn sao chép
    IpHelper(const IpHelper&) = delete;
    IpHelper& operator=(const IpHelper&) = delete;

    // Lấy 1 địa chỉ IPv4 đang hoạt động (bỏ qua loopback 127.0.0.1)
    QString getLocalIp() const {
        const auto interfaces = QNetworkInterface::allInterfaces();
        for (const QNetworkInterface& iface : interfaces) {
            const auto flags = iface.flags();
            if (!flags.testFlag(QNetworkInterface::IsUp) ||
                !flags.testFlag(QNetworkInterface::IsRunning) ||
                flags.testFlag(QNetworkInterface::IsLoopBack)) {
                continue;
            }

            for (const QNetworkAddressEntry& entry : iface.addressEntries()) {
                const QHostAddress addr = entry.ip();
                if (addr.protocol() == QAbstractSocket::IPv4Protocol && !addr.isLoopback()) {
                    return addr.toString();
                }
            }
        }
        return QStringLiteral("127.0.0.1");
    }

    // Lấy toàn bộ IPv4 hợp lệ (hữu ích khi máy có cả Wi-Fi lẫn Ethernet)
    QStringList getAllLocalIps() const {
        QStringList result;
        const auto interfaces = QNetworkInterface::allInterfaces();
        for (const QNetworkInterface& iface : interfaces) {
            const auto flags = iface.flags();
            if (!flags.testFlag(QNetworkInterface::IsUp) ||
                !flags.testFlag(QNetworkInterface::IsRunning) ||
                flags.testFlag(QNetworkInterface::IsLoopBack)) {
                continue;
            }

            for (const QNetworkAddressEntry& entry : iface.addressEntries()) {
                const QHostAddress addr = entry.ip();
                if (addr.protocol() == QAbstractSocket::IPv4Protocol && !addr.isLoopback()) {
                    result.append(QStringLiteral("%1: %2").arg(iface.name(), addr.toString()));
                }
            }
        }
        return result;
    }

    // Hàm static tiện gọi nhanh không cần viết .instance()
    static QString localIp() {
        return instance().getLocalIp();
    }

private:
    IpHelper() = default;
    ~IpHelper() = default;
};

#endif // IPHELPER_H
