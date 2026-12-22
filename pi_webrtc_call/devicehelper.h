#ifndef DEVICEHELPER_H
#define DEVICEHELPER_H

#pragma once

#include <QDir>
#include <QFile>
#include <QString>
#include <QStringList>
#include <QTextStream>

namespace DeviceHelper {

// Tìm thiết bị ALSA theo hướng ("playback" hoặc "capture")
inline QString detectAlsaDevice(const QString &direction) {
    QFile pcmFile(QStringLiteral("/proc/asound/pcm"));
    if (!pcmFile.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return QString();
    }

    QString firstDevice;
    QString preferredDevice;
    QTextStream in(&pcmFile);

    while (!in.atEnd()) {
        const QString line = in.readLine().trimmed();
        if (!line.contains(direction, Qt::CaseInsensitive)) {
            continue;
        }

        // Ví dụ dòng: "01-00: USB Audio : USB Audio : playback 1 : capture 1"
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

        // Ưu tiên USB Sound Card / tai nghe nếu đang cắm
        if (preferredDevice.isEmpty() &&
            (line.contains(QLatin1String("USB"), Qt::CaseInsensitive) ||
             line.contains(QLatin1String("Headphone"), Qt::CaseInsensitive))) {
            preferredDevice = alsaDev;
        }
    }

    return preferredDevice.isEmpty() ? firstDevice : preferredDevice;
}

inline QString detectPlaybackDevice() {
    return detectAlsaDevice(QStringLiteral("playback"));
}

inline QString detectCaptureDevice() {
    return detectAlsaDevice(QStringLiteral("capture"));
}

inline QString detectVideoDevice() {
    QDir devDir(QStringLiteral("/dev"));
    const QStringList videos = devDir.entryList(
        { QStringLiteral("video*") }, QDir::System, QDir::Name
        );
    return videos.isEmpty()
               ? QStringLiteral("/dev/video0")
               : QStringLiteral("/dev/") + videos.first();
}

} // namespace DeviceHelper

#endif // DEVICEHELPER_H
