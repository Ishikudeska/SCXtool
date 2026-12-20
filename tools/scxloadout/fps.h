#pragma once

#include <QString>
#include <QStringList>

int fpsAudit(const QString &cache, const QString &baseIni);
int fpsKit(const QString &cache, const QString &baseIni, const QStringList &ids);
