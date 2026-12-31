#pragma once

#include "core/enhancements/Xml.h"
#include "core/util/OrderedParallel.h"

#include <QByteArray>
#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <type_traits>

namespace engine::pack {
class Pack;
}

namespace core::enh {

// The DataForge records a cache holds: a records.pack beside recordsDir (see packPath) or, failing
// that, the XML files under it. Paths it hands out read like files under recordsDir either way; read
// them with load or read, not from disk.
class RecordStore
{
public:
    static std::shared_ptr<const RecordStore> scan(const QString &recordsDir);
    static QString packPath(const QString &recordsDir);
    static bool exists(const QString &recordsDir);

    const QString &recordsDir() const { return root_; }
    QString absolute(const QString &relative) const;
    bool dirExists(const QString &relative) const;
    qsizetype fileCount() const { return fileCount_; }

    QStringList indexRglob(const QString &relDir) const;
    QStringList filesIn(const QString &relDir) const;
    QStringList rglob(const QString &relDir) const;
    QStringList glob(const QString &relDir, const QString &pattern) const;

    XmlDoc load(const QString &file) const;
    QByteArray read(const QString &file) const;

    // Loads files on several threads, a little ahead, and calls visit(file, doc) for each on this
    // thread, in order. A visit that returns false stops it.
    template <class Visit> void forEachDoc(const QStringList &files, Visit &&visit) const
    {
        forEachInOrder(
            std::size_t(files.size()), [&](std::size_t i) { return load(files[qsizetype(i)]); },
            [&](std::size_t i, XmlDoc &doc) {
                if constexpr (std::is_same_v<std::invoke_result_t<Visit &, const QString &, XmlDoc &>, bool>)
                    return visit(files[qsizetype(i)], doc);
                else
                    visit(files[qsizetype(i)], doc);
            });
    }

    static bool ntfsLess(const QString &a, const QString &b);

private:
    struct Dir
    {
        QStringList subdirs;
        QStringList files;
    };

    QStringList walkOrder(const QString &rel) const;
    void addFile(const QString &rel);
    std::optional<std::uint32_t> packEntry(const QString &file) const;

    QString root_;
    QHash<QString, Dir> dirs_;
    QStringList indexOrder_;
    qsizetype fileCount_ = 0;
    std::shared_ptr<const engine::pack::Pack> pack_;
    QHash<QString, std::uint32_t> packEntries_;
};

}
