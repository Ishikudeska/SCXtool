#pragma once

#include "core/text/IniFile.h"

#include <QHash>
#include <QJsonArray>
#include <QList>
#include <QSet>
#include <QString>
#include <QStringList>

#include <memory>
#include <mutex>
#include <string>

namespace core {

struct PatchReport
{
    int patchesSeen = 0;
    int filesRewritten = 0;
    int editsApplied = 0;
    int editsAlreadyApplied = 0;
    int editsMismatched = 0;
    int editsUnmatched = 0;
    QStringList errors;

    QString summary() const;
};

PatchReport applyPatches(const QString &patchRoot, const QString &recordsRoot);

// The patches under a folder, applied to records as they are written instead of to files afterwards.
class RecordPatches
{
public:
    static RecordPatches load(const QString &patchRoot);

    // Applies the patches aimed at the record at relativePath (under the records folder) to its XML,
    // writing it again with or without indents if anything changed. Thread-safe.
    void apply(const QString &relativePath, std::string &xml, bool indent);

    // What apply has done so far, with an error for each target no record matched.
    PatchReport report() const;

private:
    struct Patch
    {
        QString name;
        QString target;
        QJsonArray edits;
    };

    QList<Patch> patches_;
    QHash<QString, QList<int>> byTarget_;
    QSet<QString> applied_;
    PatchReport report_;
    std::shared_ptr<std::mutex> mutex_ = std::make_shared<std::mutex>();
};

struct LocstringWorkaround
{
    QString target;
    QString appendFrom;
    QString separator;
    QString description;
    QString patchFile;
};

QList<LocstringWorkaround> loadLocstringWorkarounds(const QString &patchRoot);

int applyLocstringWorkarounds(IniMap &entries, const QList<LocstringWorkaround> &workarounds);

}
