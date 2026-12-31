#include "core/util/Discard.h"

#include "core/EnginePaths.h"
#include "engine/io/FileSystem.h"

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QStringList>
#include <QThread>

#include <atomic>
#include <thread>

namespace core::discard {

namespace {

const QString kMarker = QStringLiteral(".discard-");

void removeAllInBackground(QStringList paths)
{
    if (paths.isEmpty())
        return;
    std::thread([paths = std::move(paths)] {
        for (const QString &path : paths)
            engine::io::removeAll(fsPath(path));
    }).detach();
}

}

QString aside(const QString &path)
{
    static std::atomic<int> counter{0};
    const QString stem =
        QDir::cleanPath(path) + kMarker + QString::number(QDateTime::currentMSecsSinceEpoch());
    for (;;) {
        const QString candidate = stem + u'-' + QString::number(counter.fetch_add(1));
        if (!QFileInfo::exists(candidate))
            return candidate;
    }
}

void inBackground(const QString &path)
{
    removeAllInBackground({path});
}

bool moveAsideAndDelete(const QString &path)
{
    if (!QFileInfo::exists(path))
        return true;
    const QString target = aside(path);
    for (int attempt = 0; attempt < 10; ++attempt) {
        if (QDir().rename(path, target)) {
            inBackground(target);
            return true;
        }
        QThread::msleep(100);
    }
    return false;
}

void sweep(const QString &path)
{
    const QFileInfo info(QDir::cleanPath(path));
    const QDir parent = info.absoluteDir();
    QStringList leftovers;
    for (const QString &name :
         parent.entryList({info.fileName() + kMarker + u'*'},
                          QDir::Dirs | QDir::Files | QDir::Hidden | QDir::NoDotAndDotDot))
        leftovers << parent.filePath(name);
    removeAllInBackground(std::move(leftovers));
}

}
