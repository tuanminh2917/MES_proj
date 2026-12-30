#ifndef DEVICEHELPER_H
#define DEVICEHELPER_H

#pragma once

#include <QDir>
#include <QFile>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <linux/videodev2.h>

namespace DeviceHelper {

inline QVariantList listVideoDevices() {
    QVariantList result;
    QDir devDir(QStringLiteral("/dev"));
    const QStringList entries = devDir.entryList(
        QStringList() << QStringLiteral("video*"),
        QDir::System,
        QDir::Name);

    for (const QString &entry : entries) {
        const QString devPath = QStringLiteral("/dev/") + entry;
        const QByteArray pathBytes = devPath.toUtf8();

        const int fd = ::open(pathBytes.constData(), O_RDWR | O_NONBLOCK);
        if (fd < 0) {
            continue;
        }

        struct v4l2_capability cap {};
        const bool ok = (::ioctl(fd, VIDIOC_QUERYCAP, &cap) == 0);
        ::close(fd);
        if (!ok) {
            continue;
        }

        const __u32 caps = (cap.capabilities & V4L2_CAP_DEVICE_CAPS)
                               ? cap.device_caps
                               : cap.capabilities;

        // Loại bỏ node metadata của USB cam và các node bcm2835-codec / bcm2835-isp (/dev/video10+)
        if (!(caps & V4L2_CAP_VIDEO_CAPTURE)) {
            continue;
        }

        const QString cardName = QString::fromUtf8(reinterpret_cast<const char *>(cap.card)).trimmed();
        const QString busInfo = QString::fromUtf8(reinterpret_cast<const char *>(cap.bus_info)).trimmed();

        if (cardName.contains(QLatin1String("bcm2835-codec"), Qt::CaseInsensitive) ||
            cardName.contains(QLatin1String("bcm2835-isp"), Qt::CaseInsensitive)) {
            continue;
        }

        const bool isUsb = busInfo.startsWith(QLatin1String("usb"), Qt::CaseInsensitive);
        const QString sourceTag = isUsb ? QStringLiteral("USB") : QStringLiteral("Pi Cam");
        const QString label = cardName.isEmpty()
                                  ? QStringLiteral("[%1] %2").arg(sourceTag, devPath)
                                  : QStringLiteral("[%1] %2 (%3)").arg(sourceTag, devPath, cardName);

        result.append(QVariantMap{
            {QStringLiteral("label"), label},
            {QStringLiteral("value"), devPath}
        });
    }
    return result;
}

inline QVariantList listAlsaDevices(const QString &direction) {
    QVariantList result;
    QFile pcmFile(QStringLiteral("/proc/asound/pcm"));
    if (!pcmFile.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return result;
    }

    while (true) {
        const QByteArray rawLine = pcmFile.readLine();
        if (rawLine.isEmpty()) {
            break;
        }

        const QString line = QString::fromUtf8(rawLine).trimmed();
        if (!line.contains(direction, Qt::CaseInsensitive)) {
            continue;
        }

        const QString idPart = line.section(QLatin1Char(':'), 0, 0).trimmed();
        const QString descPart = line.section(QLatin1Char(':'), 1, 1).trimmed();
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
        const QString label = descPart.isEmpty()
                                  ? alsaDev
                                  : QStringLiteral("%1 (%2)").arg(alsaDev, descPart);

        result.append(QVariantMap{
            {QStringLiteral("label"), label},
            {QStringLiteral("value"), alsaDev}
        });
    }
    return result;
}

inline QVariantList listCaptureDevices() {
    QVariantList list = listAlsaDevices(QStringLiteral("capture"));
    list.append(QVariantMap{
        {QStringLiteral("label"), QStringLiteral("Không dùng mic (silence)")},
        {QStringLiteral("value"), QString()}
    });
    return list;
}

inline QVariantList listPlaybackDevices() {
    QVariantList list = listAlsaDevices(QStringLiteral("playback"));
    list.append(QVariantMap{
        {QStringLiteral("label"), QStringLiteral("Mặc định (autoaudiosink)")},
        {QStringLiteral("value"), QString()}
    });
    return list;
}

} // namespace DeviceHelper

#endif // DEVICEHELPER_H
