// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "AdifLogbook.h"
#include <QDir>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>

namespace MadModemQLog {

inline constexpr qint64 maxMessageBytes = 1024 * 1024;
inline QString endpointFile()
{
    const QDir data(QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation));
    return data.filePath(QStringLiteral("MadModem/QLog-MadModem/local-endpoint-v1.json"));
}

inline QByteArray encode(const QJsonObject &message)
{
    return QJsonDocument(message).toJson(QJsonDocument::Compact) + '\n';
}

inline QJsonObject decode(const QByteArray &message)
{
    return QJsonDocument::fromJson(message).object();
}

inline constexpr std::pair<const char *, QString LogbookEntry::*> fields[] = {
    {"call", &LogbookEntry::callsign}, {"rst_sent", &LogbookEntry::rstSent},
    {"rst_rcvd", &LogbookEntry::rstReceived}, {"band", &LogbookEntry::band},
    {"mode", &LogbookEntry::mode}, {"gridsquare", &LogbookEntry::grid},
    {"comment", &LogbookEntry::comment}, {"freq", &LogbookEntry::freq},
    {"name", &LogbookEntry::name}, {"qth", &LogbookEntry::qth},
    {"country", &LogbookEntry::country}, {"operator", &LogbookEntry::operatorCall},
    {"station_callsign", &LogbookEntry::stationCallsign}
};

inline QJsonObject encodeEntry(const LogbookEntry &entry)
{
    QJsonObject object;
    for (const auto &field : fields)
        object.insert(QLatin1String(field.first), entry.*field.second);
    object.insert(QStringLiteral("start"), entry.utc.toUTC().toString(Qt::ISODate));
    object.insert(QStringLiteral("end"), entry.utcEnd.toUTC().toString(Qt::ISODate));
    QJsonObject extra;
    for (auto it = entry.adifFields.cbegin(); it != entry.adifFields.cend(); ++it)
        extra.insert(it.key(), it.value());
    object.insert(QStringLiteral("extra"), extra);
    return object;
}

inline LogbookEntry decodeEntry(const QJsonObject &object)
{
    LogbookEntry entry;
    for (const auto &field : fields)
        entry.*field.second = object.value(QLatin1String(field.first)).toString();
    entry.utc = QDateTime::fromString(object.value(QStringLiteral("start")).toString(), Qt::ISODate);
    entry.utcEnd = QDateTime::fromString(object.value(QStringLiteral("end")).toString(), Qt::ISODate);
    const auto extra = object.value(QStringLiteral("extra")).toObject();
    for (auto it = extra.constBegin(); it != extra.constEnd(); ++it)
        entry.adifFields.insert(it.key(), it.value().toString());
    return entry;
}

} // namespace MadModemQLog
