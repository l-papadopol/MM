// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "AdifLogbook.h"

class QLogBackend
{
public:
    QLogBackend() = default;
    explicit QLogBackend(const QString &qlogProgram);

    static QLogBackend bundled();
    bool available() const;
    bool open(QString &error) const;
    bool read(AdifLogbook &snapshot, QString &revision, QString &error) const;
    int append(const LogbookEntry &entry, LogbookEntry &committed, QString &revision, QString &error) const;

private:
    QString m_program;
};
