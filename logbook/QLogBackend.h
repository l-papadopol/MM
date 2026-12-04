// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "AdifLogbook.h"
#include <QJsonObject>

class QLogBackend
{
public:
    QLogBackend() = default;
    explicit QLogBackend(const QString &qlogProgram);

    static QLogBackend bundled();
    bool available() const;
    bool open(const QJsonObject &appearance, QString &error) const;
    void updateAppearance(const QJsonObject &appearance) const;
    int migrateLegacy(const QString &path, const QString &station, const QString &grid, QString &error) const;
    bool read(AdifLogbook &snapshot, QString &revision, QString &error, QString *settingsPage = nullptr);
    int append(const LogbookEntry &entry, LogbookEntry &committed, QString &revision, QString &error) const;

private:
    QString m_program;
    QString m_hostId;
    QString m_settingsReceipt;
};
