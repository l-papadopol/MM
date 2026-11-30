#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSqlError>

#include "PlatformParameterManager.h"
#include "core/LogParam.h"
#include "core/LogDatabase.h"
#include "core/debug.h"

MODULE_IDENTIFICATION("qlog.core.platformparametermanager");

QList<PlatformParameterManager::KnownParamDef> PlatformParameterManager::knownParameters()
{
    FCT_IDENTIFICATION;

    // List of known platform-dependent parameters.
    // These are the parameters that are stored by LogParam class

    return
    {
        { "services/lotw/callbook/tqsl", QObject::tr("TQSL Path"), true }
    };
}

QList<PlatformParameter> PlatformParameterManager::getParameters(const QString &importDbPath,
                                                                 const QString &sourcePlatform)
{
    FCT_IDENTIFICATION;

    qCDebug(function_parameters) << importDbPath << sourcePlatform;

    QList<PlatformParameter> result;

    const QString currentPlatform = LogDatabase::currentPlatformId();
    const bool platformDiffers = (sourcePlatform != currentPlatform);
    const bool targetIsFlatpak = (currentPlatform == LogDatabase::PLATFORM_LINUXFLATPAK);
    const bool sourceIsFlatpak = (sourcePlatform == LogDatabase::PLATFORM_LINUXFLATPAK);

    qCDebug(runtime) << "Source platform:" << sourcePlatform
                     << "Current platform:" << currentPlatform
                     << "Differs:" << platformDiffers;

    // Open the imported database
    const QString connectionName = QStringLiteral("PlatformParamImport");

    {
        QSqlDatabase importDb = QSqlDatabase::addDatabase("QSQLITE", connectionName);
        importDb.setDatabaseName(importDbPath);

        if ( !importDb.open() )
        {
            qWarning() << "Cannot open import database:" << importDb.lastError().text();
            QSqlDatabase::removeDatabase(connectionName);
            return result;
        }

        // params defined in LogParam
        const QList<PlatformParameterManager::KnownParamDef> known = knownParameters();

        for ( const PlatformParameterManager::KnownParamDef &param : known )
        {
            // - If target is Flatpak: skip (path is fixed, e.g. /app/bin/tqsl)
            if ( param.isExecutablePath && targetIsFlatpak )
            {
                qCDebug(runtime) << "Skipping" << param.key << "- target is Flatpak (fixed path)";
                continue;
            }

            PlatformParameter p;
            p.key = param.key;
            p.displayName = param.displayName;
            p.requiresChange = platformDiffers;
            p.newValue = QString();

            // Read the value from the imported database
            // do not use LogParam function here because the class gets value from the main DB.
            QSqlQuery query(importDb);
            if ( query.prepare("SELECT value FROM log_param WHERE name = :name") )
            {
                query.bindValue(":name", p.key);
                if ( query.exec() && query.first() )
                {
                    // For executable paths from Flatpak source: path is not useful
                    if ( param.isExecutablePath && sourceIsFlatpak )
                        p.currentValue = QObject::tr("(Flatpak internal path)");
                    else
                        p.currentValue = query.value(0).toString();
                }
            }

            result.append(p);
        }

        importDb.close();
    }

    QSqlDatabase::removeDatabase(connectionName);

    return result;
}

bool PlatformParameterManager::applyParameters(const QList<PlatformParameter> &params)
{
    FCT_IDENTIFICATION;

    for ( const PlatformParameter &p : params )
    {
        if ( p.newValue.isEmpty() )
            continue;
        if ( !LogParam::isLoTWTQSLPathKey(p.key) || !LogParam::setLoTWTQSLPath(p.newValue) )
            return false;
    }
    return true;
}

bool PlatformParameterManager::applyFlatpakFixedPaths()
{
    return LogDatabase::currentPlatformId() != LogDatabase::PLATFORM_LINUXFLATPAK
        || LogParam::setLoTWTQSLPath(QString());
}

QList<ProfileParameter> PlatformParameterManager::getProfileParameters(const QString &, const QString &)
{
    return {};
}

bool PlatformParameterManager::applyProfileParameters(const QList<ProfileParameter> &)
{
    return true;
}
