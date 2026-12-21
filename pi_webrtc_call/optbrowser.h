#ifndef OPTBROWSER_H
#define OPTBROWSER_H

#pragma once

#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QObject>
#include <QVariantList>
#include <QVariantMap>

class OptBrowser : public QObject {
    Q_OBJECT
public:
    explicit OptBrowser(QObject *parent = nullptr) : QObject(parent) {}

    // Liệt kê 1 cấp thư mục (có thể bấm vào thư mục con)
    Q_INVOKABLE QVariantList listDir(const QString &path) const {
        QVariantList result;
        QDir dir(path);
        if (!dir.exists())
            return result;

        const QFileInfoList entries = dir.entryInfoList(
            QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden,
            QDir::DirsFirst | QDir::Name
            );

        for (const QFileInfo &info : entries) {
            QVariantMap item;
            item["name"] = info.fileName();
            item["path"] = info.absoluteFilePath();
            item["isDir"] = info.isDir();
            item["size"] = info.isDir() ? 0 : info.size();
            result.append(item);
        }
        return result;
    }

    // Liệt kê toàn bộ cây thư mục con và file bên trong /opt
    Q_INVOKABLE QVariantList listRecursive(const QString &rootPath = QStringLiteral("/opt")) const {
        QVariantList result;
        QDir rootDir(rootPath);
        if (!rootDir.exists())
            return result;

        QDirIterator it(rootPath,
                        QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden,
                        QDirIterator::Subdirectories);

        while (it.hasNext()) {
            it.next();
            const QFileInfo info = it.fileInfo();
            QVariantMap item;
            item["name"] = rootDir.relativeFilePath(info.absoluteFilePath());
            item["path"] = info.absoluteFilePath();
            item["isDir"] = info.isDir();
            item["size"] = info.isDir() ? 0 : info.size();
            result.append(item);
        }
        return result;
    }
};

#endif // OPTBROWSER_H
