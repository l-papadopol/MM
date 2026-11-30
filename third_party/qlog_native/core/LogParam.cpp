#include <QSqlQuery>
#include <QCache>
#include <QBuffer>
#include <QColor>
#include <QImage>
#include <QIODevice>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPageSize>
#include <QSqlError>

#include "LogParam.h"
#include "AdifRecovery.h"
#include "DatabaseBackup.h"
#include "debug.h"
#include "data/Data.h"
#include "models/LogbookModel.h"
#include "data/BandPlan.h"

MODULE_IDENTIFICATION("qlog.core.logparam");

#define PARAMMUTEXLOCKER     qCDebug(runtime) << "Waiting for mutex"; \
                             QMutexLocker locker(&cacheMutex); \
                             qCDebug(runtime) << "Using logparam"

LogParam::LogParam(QObject *parent) :
    QObject(parent)
{
    FCT_IDENTIFICATION;
}

bool LogParam::setLOVParam(const QString &LOVName, const QVariant &value)
{
    return setParam(LOVName, value);
}

QDate LogParam::getLOVaParam(const QString &LOVName)
{
    return getParam(LOVName).toDate();
}

bool LogParam::setLastBackupDate(const QDate date)
{
    return setParam("last_backup", date);
}

QDate LogParam::getLastBackupDate()
{
    return getParam("last_backup").toDate();
}

BackupConfig LogParam::getBackupConfig()
{
    FCT_IDENTIFICATION;

    const QJsonObject values = QJsonDocument::fromJson(getParam("backup/config").toByteArray()).object();
    BackupConfig config;
    config.enabled = values.value("enabled").toBool();
    config.directory = values.value("directory").toString(QDir::home().filePath("QLog/Backups"));
    config.copies = qBound(1, values.value("copies").toInt(10), 1000);
    return config;
}

bool LogParam::setBackupConfig(const BackupConfig &config)
{
    FCT_IDENTIFICATION;

    if ( config.copies < 1 || config.copies > 1000 || (config.enabled && config.directory.isEmpty()) )
        return false;
    QJsonObject values;
    values.insert("enabled", config.enabled);
    values.insert("directory", config.directory);
    values.insert("copies", config.copies);
    return setParam("backup/config", QString::fromUtf8(QJsonDocument(values).toJson(QJsonDocument::Compact)));
}

QString LogParam::getBackupError()
{
    FCT_IDENTIFICATION;
    return getParam("backup/error").toString();
}

bool LogParam::setBackupError(const QString &error)
{
    FCT_IDENTIFICATION;
    return setParam("backup/error", error);
}

bool LogParam::setLogID(const QString &id)
{
    return setParam("logid", id);
}

QString LogParam::getLogID()
{
    return getParam("logid").toString();
}

bool LogParam::setContestSeqnoType(const QVariant &data)
{
    return setParam("contest/seqnotype", data);
}

int LogParam::getContestSeqnoType()
{
    return getParam("contest/seqnotype", Data::SeqType::SINGLE).toInt();
}

bool LogParam::setContestManuDupeType(const QVariant &data)
{
    return setParam("contest/dupetype", data);
}

int LogParam::getContestDupeType()
{
    return getParam("contest/dupetype", Data::DupeType::ALL_BANDS).toInt();
}

bool LogParam::setContestLinkExchange(const QVariant &data)
{
    return setParam("contest/linkexchangetype", data);
}

int LogParam::getContestLinkExchange()
{
    return getParam("contest/linkexchangetype", LogbookModel::COLUMN_INVALID).toInt();
}

bool LogParam::setContestLinkExchangeFlexibleType(int columnID)
{
    return setParam("contest/linkexchangeflexibletype", columnID);
}

int LogParam::getContestLinkExchangeFlexibleType()
{
    return getParam("contest/linkexchangeflexibletype", LogbookModel::COLUMN_INVALID).toInt();
}

bool LogParam::setContestFilter(const QString &filterName)
{
    return setParam("contest/filter", filterName);
}

QString LogParam::getContestFilter()
{
    return getParam("contest/filter").toString();
}

bool LogParam::setContestID(const QString &contestID)
{
    return setParam("contest/contestid", contestID);
}

QString LogParam::getContestID()
{
    return getParam("contest/contestid", QString()).toString();
}

bool LogParam::setContestDupeDate(const QDateTime date)
{
    return setParam("contest/dupeDate", date);
}

QDateTime LogParam::getContestDupeDate()
{
    return getParam("contest/dupeDate").toDateTime();
}

void LogParam::removeConetstDupeDate()
{
    removeParamGroup("contest/dupeDate");
}

bool LogParam::getDxccConfirmedByLotwState()
{
    return getParam("others/dxccconfirmedbylotw", true).toBool();
}

bool LogParam::setDxccConfirmedByLotwState(bool state)
{
    return setParam("others/dxccconfirmedbylotw", state);
}

bool LogParam::setDxccConfirmedByPaperState(bool state)
{
    return setParam("others/dxccconfirmedbypaper", state);
}

bool LogParam::getDxccConfirmedByPaperState()
{
    return getParam("others/dxccconfirmedbypaper", true).toBool();
}

bool LogParam::setDxccConfirmedByEqslState(bool state)
{
    return setParam("others/dxccconfirmedbyeqsl", state);
}

bool LogParam::getDxccConfirmedByEqslState()
{
    return getParam("others/dxccconfirmedbyeqsl", false).toBool();
}

int LogParam::getContestSeqno(const QString &band)
{
    return getParam(( band.isEmpty() ) ? "contest/seqnos/single"
                                       : QString("contest/seqnos/%1").arg(band), 1).toInt();
}

bool LogParam::setContestSeqno(int value, const QString &band)
{
    return setParam(( band.isEmpty() ) ? "contest/seqnos/single"
                                       : QString("contest/seqnos/%1").arg(band), value);
}

void LogParam::removeContestSeqno()
{
    removeParamGroup("contest/seqnos/");
}

QString LogParam::getAwardsLastAward()
{
    FCT_IDENTIFICATION;

    return getParam("awards/lastaward").toString();
}

void LogParam::setAwardsLastAward(const QString &award)
{
    FCT_IDENTIFICATION;

    setParam("awards/lastaward", award);
}

QString LogParam::getAwardsLastMyEntity()
{
    FCT_IDENTIFICATION;

    return getParam("awards/lastmyentity").toString();
}

void LogParam::setAwardsLastMyEntity(const QString &entity)
{
    FCT_IDENTIFICATION;

    setParam("awards/lastmyentity", entity);
}

QString LogParam::getAwardsLastUserFilter()
{
    FCT_IDENTIFICATION;

    return getParam("awards/lastuserfilter").toString();
}

void LogParam::setAwardsLastUserFilter(const QString &filter)
{
    FCT_IDENTIFICATION;

    setParam("awards/lastuserfilter", filter);
}

bool LogParam::getAwardsConfirmedByState(const QString &name)
{
    FCT_IDENTIFICATION;

    bool defaultState = false;
    if ( name == "lotw" )
        defaultState = getDxccConfirmedByLotwState();
    else if ( name == "paper" )
        defaultState = getDxccConfirmedByPaperState();
    else if ( name == "eqsl" )
        defaultState = getDxccConfirmedByEqslState();

    return getParam("awards/confirmedby/" + name, defaultState).toBool();
}

void LogParam::setAwardsConfirmedByState(const QString &name, bool state)
{
    FCT_IDENTIFICATION;

    setParam("awards/confirmedby/" + name, state);
}

bool LogParam::getAwardsModeState(const QString &name)
{
    FCT_IDENTIFICATION;

    return getParam("awards/mode/" + name, true).toBool();
}

void LogParam::setAwardsModeState(const QString &name, bool state)
{
    FCT_IDENTIFICATION;

    setParam("awards/mode/" + name, state);
}

bool LogParam::getAwardsShowState(const QString &name)
{
    FCT_IDENTIFICATION;

    return getParam("awards/show/" + name, false).toBool();
}

void LogParam::setAwardsShowState(const QString &name, bool state)
{
    FCT_IDENTIFICATION;

    setParam("awards/show/" + name, state);
}

QString LogParam::getUploadQSOLastCall()
{
    return getParam("uploadqso/lastcall").toString();
}

void LogParam::setUploadQSOLastCall(const QString &call)
{
    setParam("uploadqso/lastcall", call);
}

bool LogParam::getUploadeqslQSLComment()
{
    return getParam("uploadqso/eqsl/last_checkcomment", false).toBool();
}

void LogParam::setUploadeqslQSLComment(const bool state)
{
    setParam("uploadqso/eqsl/last_checkcomment", state);
}

bool LogParam::getUploadeqslQSLMessage()
{
    return getParam("uploadqso/eqsl/last_checkqslsmsg", false).toBool();
}

QString LogParam::getUploadeqslQTHProfile()
{
    return getParam("uploadqso/eqsl/last_QTHProfile").toString();
}

void LogParam::setUploadeqslQTHProfile(const QString &qthProfile)
{
    setParam("uploadqso/eqsl/last_QTHProfile", qthProfile);
}

void LogParam::setUploadeqslQSLMessage(const bool state)
{
    setParam("uploadqso/eqsl/last_checkqslsmsg", state);
}

bool LogParam::getUploadServiceState(const QString &name)
{
    return getParam("uploadqso/" + name + "/enabled", false).toBool();
}

void LogParam::setUploadServiceState(const QString &name, bool state)
{
    setParam("uploadqso/" + name + "/enabled", state);
}

int LogParam::getUploadQSOFilterType()
{
    return getParam("uploadqso/filtertype").toInt();
}

void LogParam::setUploadQSOFilterType(int filterID)
{
    setParam("uploadqso/filtertype", filterID);
}

QString LogParam::getUploadLoTWLocation()
{
    return getParam("uploadqso/lotw/last_location").toString();
}

void LogParam::setUploadLoTWLocation(const QString &location)
{
    setParam("uploadqso/lotw/last_location", location);
}

QString LogParam::getImportQslSentStatusPaper()
{
    return getParam("import/qsl_sent_status/paper", "Q").toString();
}

void LogParam::setImportQslSentStatusPaper(const QString &status)
{
    setParam("import/qsl_sent_status/paper", status);
}

QString LogParam::getImportQslSentStatusLoTW()
{
    return getParam("import/qsl_sent_status/lotw", "Q").toString();
}

void LogParam::setImportQslSentStatusLoTW(const QString &status)
{
    setParam("import/qsl_sent_status/lotw", status);
}

QString LogParam::getImportQslSentStatusEQSL()
{
    return getParam("import/qsl_sent_status/eqsl", "Q").toString();
}

void LogParam::setImportQslSentStatusEQSL(const QString &status)
{
    setParam("import/qsl_sent_status/eqsl", status);
}

QString LogParam::getImportQslSentStatusDCL()
{
    return getParam("import/qsl_sent_status/dcl", "Q").toString();
}

void LogParam::setImportQslSentStatusDCL(const QString &status)
{
    setParam("import/qsl_sent_status/dcl", status);
}

QList<AdifRecoveryConfig> LogParam::getAdifRecoveryFiles()
{
    return AdifRecovery::deserializeConfigList(getParam("adifrecovery/files").toString());
}

void LogParam::setAdifRecoveryFiles(const QList<AdifRecoveryConfig> &files)
{
    setParam("adifrecovery/files", AdifRecovery::serializeConfigList(files));
}

AdifRecoveryState LogParam::getAdifRecoveryState(const QString &fileKey)
{
    return AdifRecovery::deserializeState(getParam("adifrecovery/state/" + fileKey).toString());
}

void LogParam::setAdifRecoveryState(const QString &fileKey, const AdifRecoveryState &state)
{
    setParam("adifrecovery/state/" + fileKey, AdifRecovery::serializeState(state));
}

void LogParam::removeAdifRecoveryState(const QString &fileKey)
{
    removeParamGroup("adifrecovery/state/" + fileKey);
}

QString LogParam::getAdifRecoveryQslSentStatusPaper()
{
    return getParam("adifrecovery/qsl_sent_status/paper", "Q").toString();
}

void LogParam::setAdifRecoveryQslSentStatusPaper(const QString &status)
{
    setParam("adifrecovery/qsl_sent_status/paper", status);
}

QString LogParam::getAdifRecoveryQslSentStatusLoTW()
{
    return getParam("adifrecovery/qsl_sent_status/lotw", "Q").toString();
}

void LogParam::setAdifRecoveryQslSentStatusLoTW(const QString &status)
{
    setParam("adifrecovery/qsl_sent_status/lotw", status);
}

QString LogParam::getAdifRecoveryQslSentStatusEQSL()
{
    return getParam("adifrecovery/qsl_sent_status/eqsl", "Q").toString();
}

void LogParam::setAdifRecoveryQslSentStatusEQSL(const QString &status)
{
    setParam("adifrecovery/qsl_sent_status/eqsl", status);
}

QString LogParam::getAdifRecoveryQslSentStatusDCL()
{
    return getParam("adifrecovery/qsl_sent_status/dcl", "Q").toString();
}

void LogParam::setAdifRecoveryQslSentStatusDCL(const QString &status)
{
    setParam("adifrecovery/qsl_sent_status/dcl", status);
}

bool LogParam::getDownloadQSLServiceState(const QString &name)
{
    return getParam("downloadqsl/" + name + "/enabled", false).toBool();
}

void LogParam::setDownloadQSLServiceState(const QString &name, bool state)
{
    setParam("downloadqsl/" + name + "/enabled", state);
}

QDate LogParam::getDownloadQSLServiceLastDate(const QString &name)
{
    return getParam("downloadqsl/" + name + "/lastdate", QDate(1900, 1, 1)).toDate();
}

void LogParam::setDownloadQSLServiceLastDate(const QString &name, const QDate &date)
{
    setParam("downloadqsl/" + name + "/lastdate", date);
}

bool LogParam::getDownloadQSLServiceLastQSOQSL(const QString &name)
{
    return getParam("downloadqsl/" + name + "/qsoqsl", true).toBool();
}

void LogParam::setDownloadQSLServiceLastQSOQSL(const QString &name, bool state)
{
    setParam("downloadqsl/" + name + "/qsoqsl", state);
}

static QString downloadQSLLoTWLastDateKey(const QString &call, bool qslSince)
{
    const QByteArray normalizedCall = call.trimmed().toUpper().toUtf8();

    return QStringLiteral("downloadqsl/lotw/lastdate/%1/%2")
            .arg(qslSince ? QStringLiteral("qsl") : QStringLiteral("qso"),
                 QString::fromLatin1(normalizedCall.toHex()));
}

QDate LogParam::getDownloadQSLLoTWLastDate(const QString &call, bool qslSince)
{
    if ( call.trimmed().isEmpty() )
        return QDate(1900, 1, 1);

    const QString key = downloadQSLLoTWLastDateKey(call, qslSince);
    const QVariant value = getParam(key);
    if ( value.isValid() )
        return value.toDate();

    const QString legacyCall = getDownloadQSLLoTWLastCall().trimmed().toUpper();
    if ( !legacyCall.isEmpty()
         && legacyCall == call.trimmed().toUpper()
         && qslSince == getDownloadQSLServiceLastQSOQSL("lotw") )
    {
        const QDate legacyDate = getDownloadQSLServiceLastDate("lotw");
        setParam(key, legacyDate);
        return legacyDate;
    }

    return QDate(1900, 1, 1);
}

void LogParam::setDownloadQSLLoTWLastDate(const QString &call, bool qslSince, const QDate &date)
{
    if ( call.trimmed().isEmpty() )
        return;

    setParam(downloadQSLLoTWLastDateKey(call, qslSince), date);
}

bool LogParam::hasDownloadQSLLoTWLastCall()
{
    return getParam("downloadqsl/lotw/lastmycallsign").isValid();
}

QString LogParam::getDownloadQSLLoTWLastCall()
{
    return getParam("downloadqsl/lotw/lastmycallsign").toString();
}

void LogParam::setDownloadQSLLoTWLastCall(const QString &call)
{
    setParam("downloadqsl/lotw/lastmycallsign", call);
}

static QString downloadQSLeQSLLastDateKey(const QString &username,
                                          const QString &profile,
                                          bool qslSince)
{
    const QByteArray normalizedUsername = username.trimmed().toUpper().toUtf8();
    const QByteArray normalizedProfile = profile.trimmed().toUtf8();
    const QString profileScope = normalizedProfile.isEmpty()
            ? QStringLiteral("all")
            : QString::fromLatin1(normalizedProfile.toHex());

    return QStringLiteral("downloadqsl/eqsl/lastdate/%1/%2/%3")
            .arg(qslSince ? QStringLiteral("qsl") : QStringLiteral("qso"),
                 QString::fromLatin1(normalizedUsername.toHex()),
                 profileScope);
}

QDate LogParam::getDownloadQSLeQSLLastDate(const QString &username,
                                           const QString &profile,
                                           bool qslSince)
{
    if ( username.trimmed().isEmpty() )
        return QDate(1900, 1, 1);

    const QString key = downloadQSLeQSLLastDateKey(username, profile, qslSince);
    const QVariant value = getParam(key);
    if ( value.isValid() )
        return value.toDate();

    const QVariant legacyDate = getParam("downloadqsl/eqsl/lastdate");
    if ( !legacyDate.isValid() )
        return QDate(1900, 1, 1);

    // Older versions stored only one eQSL date. Bind it once to the current
    // account and the last selected profile/query type so another scope cannot
    // inherit it later.
    const QString migrationKey = QStringLiteral("downloadqsl/eqsl/lastdate/legacyscope");
    QVariant legacyScope = getParam(migrationKey);

    if ( !legacyScope.isValid()
         && profile.trimmed() == getDownloadQSLeQSLLastProfile().trimmed()
         && qslSince == getDownloadQSLServiceLastQSOQSL("eqsl") )
    {
        if ( setParam(migrationKey, key) )
        {
            setParam(key, legacyDate);
            return legacyDate.toDate();
        }
        return QDate(1900, 1, 1);
    }

    if ( legacyScope.toString() == key )
        return legacyDate.toDate();

    return QDate(1900, 1, 1);
}

void LogParam::setDownloadQSLeQSLLastDate(const QString &username,
                                          const QString &profile,
                                          bool qslSince,
                                          const QDate &date)
{
    if ( username.trimmed().isEmpty() )
        return;

    setParam(downloadQSLeQSLLastDateKey(username, profile, qslSince), date);
}

QString LogParam::getDownloadQSLeQSLLastProfile()
{
    return getParam("downloadqsl/eqsl/lastqthprofile").toString();
}

void LogParam::setDownloadQSLeQSLLastProfile(const QString &profile)
{
    setParam("downloadqsl/eqsl/lastqthprofile", profile);
}

QString LogParam::getQRZCOMCallbookUsername()
{
    return getParam("services/qrzcom/callbook/username").toString().trimmed();
}

void LogParam::setQRZCOMCallbookUsername(const QString &username)
{
    setParam("services/qrzcom/callbook/username", username);
}

QStringList LogParam::getQRZCOMAPICallsignsList()
{
    return getParamStringList("services/qrzcom/logbook/apicallsigns");
}

void LogParam::setQRZCOMAPICallsignsList(const QStringList &list)
{
    setParam("services/qrzcom/logbook/apicallsigns", list);
}

QString LogParam::getCloudlogAPIEndpoint()
{
    return getParam("services/cloudlog/logbook/endpoint", "http://localhost").toString();
}

void LogParam::setCloudlogAPIEndpoint(const QString &endpoint)
{
    setParam("services/cloudlog/logbook/endpoint", endpoint);
}

uint LogParam::getCloudlogStationID()
{
    return getParam("services/cloudlog/logbook/stationid").toUInt();
}

void LogParam::setCloudlogStationID(uint stationID)
{
    setParam("services/cloudlog/logbook/stationid", stationID);
}

QString LogParam::getClublogLogbookReqEmail()
{
    return getParam("services/clublog/logbook/regemail").toString().trimmed();
}

void LogParam::setClublogLogbookReqEmail(const QString &email)
{
    setParam("services/clublog/logbook/regemail", email);
}

bool LogParam::getClublogUploadImmediatelyEnabled()
{
    return getParam("services/clublog/logbook/uploadimmediately", false).toBool();
}

void LogParam::setClublogUploadImmediatelyEnabled(bool state)
{
    setParam("services/clublog/logbook/uploadimmediately", state);
}

QString LogParam::getEQSLLogbookUsername()
{
    return getParam("services/eqsl/logbook/username").toString().trimmed();
}

void LogParam::setEQSLLogbookUsername(const QString &username)
{
    setParam("services/eqsl/logbook/username", username);
}

QString LogParam::getHamQTHCallbookUsername()
{
    return getParam("services/hamqth/callbook/username").toString().trimmed();
}

void LogParam::setHamQTHCallbookUsername(const QString &username)
{
    setParam("services/hamqth/callbook/username", username);
}

QString LogParam::getHRDLogLogbookReqCallsign()
{
    return getParam("services/hrdlog/logbook/regcallsign").toString().trimmed();
}

void LogParam::setHRDLogLogbookReqCallsign(const QString &callsign)
{
    setParam("services/hrdlog/logbook/regcallsign", callsign);
}

QString LogParam::getKSTChatUsername()
{
    return getParam("services/kst/chat/username").toString().trimmed();
}

void LogParam::setKSTChatUsername(const QString &username)
{
    setParam("services/kst/chat/username", username);
}

QString LogParam::getLoTWCallbookUsername()
{
    return getParam("services/lotw/callbook/username").toString().trimmed();
}

void LogParam::setLoTWCallbookUsername(const QString &username)
{
    setParam("services/lotw/callbook/username", username);
}

QString LogParam::getLoTWTQSLPath(const QString &defaultPath)
{
    return getParam("services/lotw/callbook/tqsl", defaultPath).toString().trimmed();
}

bool LogParam::setLoTWTQSLPath(const QString &path)
{
    FCT_IDENTIFICATION;
    return setParam("services/lotw/callbook/tqsl", path);
}

bool LogParam::isLoTWTQSLPathKey(const QString &key)
{
    return key.compare("services/lotw/callbook/tqsl", Qt::CaseInsensitive) == 0;
}

QString LogParam::getPrimaryCallbook(const QString &defaultValue)
{
    return getParam("callbook/primary", defaultValue).toString();
}

void LogParam::setPrimaryCallbook(const QString &callbookName)
{
    setParam("callbook/primary", callbookName);
}

QString LogParam::getSecondaryCallbook(const QString &defaultValue)
{
    return getParam("callbook/secondary", defaultValue).toString();
}

void LogParam::setSecondaryCallbook(const QString &callbookName)
{
    setParam("callbook/secondary", callbookName);
}

QString LogParam::getQSLManagerSource(const QString &defaultValue)
{
    return getParam("qslmanager/source", defaultValue).toString();
}

void LogParam::setQSLManagerSource(const QString &sourceId)
{
    setParam("qslmanager/source", sourceId);
}

QString LogParam::getCallbookWebLookupURL(const QString &defaultURL)
{
    return getParam("callbook/weblookupurl", defaultURL).toString();
}

void LogParam::setCallbookWebLookupURL(const QString &url)
{
    setParam("callbook/weblookupurl", url);
}

QStringList LogParam::getEnabledMemberlists()
{
    return getParamStringList("memberlist/enabledlists");
}

void LogParam::setEnabledMemberlists(const QStringList &list)
{
    setParam("memberlist/enabledlists", list);
}

bool LogParam::getChatSelectedRoom()
{
    return getParam("chat/selectedroom", 0).toInt();
}

void LogParam::setChatSelectedRoom(int room)
{
    setParam("chat/selectedroom", room);
}

QByteArray LogParam::getDXCCommandHistory(const QString &server)
{
    FCT_IDENTIFICATION;

    return getParam(QStringLiteral("dxc/commandhistory/%1").arg(server)).toByteArray();
}

bool LogParam::setDXCCommandHistory(const QString &server, const QByteArray &history)
{
    FCT_IDENTIFICATION;

    return setParam(QStringLiteral("dxc/commandhistory/%1").arg(server), history);
}

QSet<int> LogParam::getExportColumnSet(const QString &paramName, const QSet<int> &defaultValue)
{
    QSet<int> set;
    QStringList defaultValueList;

    for (int val : defaultValue)
        defaultValueList << QString::number(val);

    const QStringList sourceList = getParamStringList("exportadi/" + paramName, defaultValueList);

    for (const QString &s : sourceList)
        set.insert(s.toInt());

    return set;
}

void LogParam::setExportColumnSet(const QString &paramName, const QSet<int> &set)
{
    QStringList valueList;

    for (int val : set)
        valueList << QString::number(val);

    setParam("exportadi/" + paramName, valueList);
}

QByteArray LogParam::getLogbookState()
{
    return QByteArray::fromBase64(getParam("logbook/maintablestate").toByteArray());
}

void LogParam::setLogbookState(const QByteArray &state)
{
    setParam("logbook/maintablestate", state.toBase64());
}

int LogParam::getLogbookFilterSearchType(int defaultValue)
{
    return getParam("logbook/filter/searchtype", defaultValue).toInt();
}

void LogParam::setLogbookFilterSearchType(int type)
{
    setParam("logbook/filter/searchtype", type);
}

QString LogParam::getLogbookFilterBand()
{
    return getParam("logbook/filter/band").toString();
}

void LogParam::setLogbookFilterBand(const QString &name)
{
    setParam("logbook/filter/band", name);
}

QString LogParam::getLogbookFilterMode()
{
    return getParam("logbook/filter/mode").toString();
}

void LogParam::setLogbookFilterMode(const QString &name)
{
    setParam("logbook/filter/mode", name);
}

QString LogParam::getLogbookFilterCountry()
{
    return getParam("logbook/filter/country").toString();
}

void LogParam::setLogbookFilterCountry(const QString &name)
{
    setParam("logbook/filter/country", name);
}

QString LogParam::getLogbookFilterUserFilter()
{
    return getParam("logbook/filter/userfilter").toString();
}

void LogParam::setLogbookFilterUserFilter(const QString &name)
{
    setParam("logbook/filter/userfilter", name);
}

QString LogParam::getLogbookFilterClub()
{
    return getParam("logbook/filter/club").toString();
}

void LogParam::setLogbookFilterClub(const QString &name)
{
    setParam("logbook/filter/club", name);
}

QByteArray LogParam::getEncryptedPasswords()
{
    return QByteArray::fromBase64(getParam("security/encryptedpasswords").toByteArray());
}

bool LogParam::setEncryptedPasswords(const QByteArray &data)
{
    FCT_IDENTIFICATION;

    return setParam("security/encryptedpasswords", data.toBase64());
}

bool LogParam::removeEncryptedPasswords()
{
    FCT_IDENTIFICATION;
    return removeParamGroup("security/encryptedpasswords");
}

QString LogParam::getSourcePlatform()
{
    return getParam("sourceplatform").toString();
}

bool LogParam::setSourcePlatform(const QString &platform)
{
    FCT_IDENTIFICATION;

    return setParam("sourceplatform", platform);
}

bool LogParam::removeSourcePlatform()
{
    FCT_IDENTIFICATION;
    return removeParamGroup("sourceplatform");
}

int LogParam::getMainWindowDarkMode()
{
    return getParam("mainwindow/darkmode", 0).toInt();
}

void LogParam::setMainWindowDarkMode(int state)
{
    setParam("mainwindow/darkmode", state);
}

bool LogParam::getShowDxccFlags()
{
    return getParam("gui/show_dxcc_flags", true).toBool();
}

void LogParam::setShowDxccFlags(bool state)
{
    setParam("gui/show_dxcc_flags", state);
}

QVariantMap LogParam::getQsoStatusColors()
{
    const QByteArray json = getParam("gui/qso_status_colors", QByteArray()).toByteArray();
    const QJsonDocument doc = QJsonDocument::fromJson(json);

    return doc.isObject() ? doc.object().toVariantMap() : QVariantMap();
}

void LogParam::setQsoStatusColors(const QVariantMap &colors)
{
    QJsonObject object;
    for ( auto i = colors.constBegin(); i != colors.constEnd(); ++i )
        object.insert(i.key(), i.value().toString());

    setParam("gui/qso_status_colors", QJsonDocument(object).toJson(QJsonDocument::Compact));
}

QByteArray LogParam::getMainWindowGeometry()
{
    return QByteArray::fromBase64(getParam("mainwindow/geometry").toByteArray());
}

void LogParam::setMainWindowGeometry(const QByteArray &state)
{
    setParam("mainwindow/geometry", state.toBase64());
}

QByteArray LogParam::getMainWindowState()
{
    return QByteArray::fromBase64(getParam("mainwindow/state").toByteArray());
}

void LogParam::setMainWindowState(const QByteArray &state)
{
    setParam("mainwindow/state", state.toBase64());
}

int LogParam::getQslLabelTemplate()
{
    return getParam("qsllabel/template", 0).toInt();
}

void LogParam::setQslLabelTemplate(int index)
{
    setParam("qsllabel/template", index);
}

QString LogParam::getQslLabelFooterLeft()
{
    return getParam("qsllabel/footerleft", "").toString();
}

void LogParam::setQslLabelFooterLeft(const QString &text)
{
    setParam("qsllabel/footerleft", text);
}

QString LogParam::getQslLabelFooterRight()
{
    return getParam("qsllabel/footerright", "TNX & 73").toString();
}

void LogParam::setQslLabelFooterRight(const QString &text)
{
    setParam("qsllabel/footerright", text);
}

int LogParam::getQslLabelSkip()
{
    return getParam("qsllabel/skip", 0).toInt();
}

void LogParam::setQslLabelSkip(int count)
{
    setParam("qsllabel/skip", count);
}

int LogParam::getQslLabelZoom()
{
    return getParam("qsllabel/zoom", 100).toInt();
}

void LogParam::setQslLabelZoom(int zoom)
{
    setParam("qsllabel/zoom", zoom);
}

int LogParam::getQslLabelPrintMode()
{
    return getParam("qsllabel/print_mode", 0).toInt();
}

void LogParam::setQslLabelPrintMode(int mode)
{
    setParam("qsllabel/print_mode", mode);
}

int LogParam::getQslLabelPageSize()
{
    return getParam("qsllabel/page_size", static_cast<int>(QPageSize::A4)).toInt();
}

void LogParam::setQslLabelPageSize(int pageSize)
{
    setParam("qsllabel/page_size", pageSize);
}

double LogParam::getQslLabelCustomPageWidth()
{
    const double defaultWidth = QPageSize(QPageSize::A4).size(QPageSize::Millimeter).width();
    return getParam("qsllabel/custom_page_width_mm", defaultWidth).toDouble();
}

void LogParam::setQslLabelCustomPageWidth(double width)
{
    setParam("qsllabel/custom_page_width_mm", width);
}

double LogParam::getQslLabelCustomPageHeight()
{
    const double defaultHeight = QPageSize(QPageSize::A4).size(QPageSize::Millimeter).height();
    return getParam("qsllabel/custom_page_height_mm", defaultHeight).toDouble();
}

void LogParam::setQslLabelCustomPageHeight(double height)
{
    setParam("qsllabel/custom_page_height_mm", height);
}

QString LogParam::getQslLabelImageExportPath(const QString &defaultPath)
{
    const QString path = getParam("qsllabel/image_export_path", defaultPath).toString();
    return path.isEmpty() ? defaultPath : path;
}

void LogParam::setQslLabelImageExportPath(const QString &path)
{
    setParam("qsllabel/image_export_path", path);
}

int LogParam::getQslLabelCustomCols()
{
    return getParam("qsllabel/custom_cols", 3).toInt();
}

void LogParam::setQslLabelCustomCols(int cols)
{
    setParam("qsllabel/custom_cols", cols);
}

int LogParam::getQslLabelCustomRows()
{
    return getParam("qsllabel/custom_rows", 8).toInt();
}

void LogParam::setQslLabelCustomRows(int rows)
{
    setParam("qsllabel/custom_rows", rows);
}

double LogParam::getQslLabelCustomLabelWidth()
{
    return getParam("qsllabel/custom_labelwidth", 70.0).toDouble();
}

void LogParam::setQslLabelCustomLabelWidth(double width)
{
    setParam("qsllabel/custom_labelwidth", width);
}

double LogParam::getQslLabelCustomLabelHeight()
{
    return getParam("qsllabel/custom_labelheight", 35.0).toDouble();
}

void LogParam::setQslLabelCustomLabelHeight(double height)
{
    setParam("qsllabel/custom_labelheight", height);
}

double LogParam::getQslLabelCustomLeftMargin()
{
    return getParam("qsllabel/custom_leftmargin", 0.0).toDouble();
}

void LogParam::setQslLabelCustomLeftMargin(double margin)
{
    setParam("qsllabel/custom_leftmargin", margin);
}

double LogParam::getQslLabelCustomTopMargin()
{
    return getParam("qsllabel/custom_topmargin", 0.0).toDouble();
}

void LogParam::setQslLabelCustomTopMargin(double margin)
{
    setParam("qsllabel/custom_topmargin", margin);
}

double LogParam::getQslLabelCustomHSpacing()
{
    return getParam("qsllabel/custom_hspacing", 0.0).toDouble();
}

void LogParam::setQslLabelCustomHSpacing(double spacing)
{
    setParam("qsllabel/custom_hspacing", spacing);
}

double LogParam::getQslLabelCustomVSpacing()
{
    return getParam("qsllabel/custom_vspacing", 0.0).toDouble();
}

void LogParam::setQslLabelCustomVSpacing(double spacing)
{
    setParam("qsllabel/custom_vspacing", spacing);
}

double LogParam::getQslLabelCardWidth()
{
    return getParam("qsllabel/card_width", 140.0).toDouble();
}

void LogParam::setQslLabelCardWidth(double width)
{
    setParam("qsllabel/card_width", width);
}

double LogParam::getQslLabelCardHeight()
{
    return getParam("qsllabel/card_height", 90.0).toDouble();
}

void LogParam::setQslLabelCardHeight(double height)
{
    setParam("qsllabel/card_height", height);
}

double LogParam::getQslLabelCardGap()
{
    return getParam("qsllabel/card_gap", 2.0).toDouble();
}

void LogParam::setQslLabelCardGap(double gap)
{
    setParam("qsllabel/card_gap", gap);
}

double LogParam::getQslLabelCardLabelWidth()
{
    return getParam("qsllabel/card_label_width", 70.0).toDouble();
}

void LogParam::setQslLabelCardLabelWidth(double width)
{
    setParam("qsllabel/card_label_width", width);
}

double LogParam::getQslLabelCardLabelHeight()
{
    return getParam("qsllabel/card_label_height", 35.0).toDouble();
}

void LogParam::setQslLabelCardLabelHeight(double height)
{
    setParam("qsllabel/card_label_height", height);
}

double LogParam::getQslLabelCardLabelOffsetX()
{
    return getParam("qsllabel/card_label_offset_x", 5.0).toDouble();
}

void LogParam::setQslLabelCardLabelOffsetX(double offset)
{
    setParam("qsllabel/card_label_offset_x", offset);
}

double LogParam::getQslLabelCardLabelOffsetY()
{
    return getParam("qsllabel/card_label_offset_y", 5.0).toDouble();
}

void LogParam::setQslLabelCardLabelOffsetY(double offset)
{
    setParam("qsllabel/card_label_offset_y", offset);
}

bool LogParam::getQslLabelCardLabelOpaqueBackground()
{
    return getParam("qsllabel/card_label_opaque_background", true).toBool();
}

void LogParam::setQslLabelCardLabelOpaqueBackground(bool enabled)
{
    setParam("qsllabel/card_label_opaque_background", enabled);
}

QColor LogParam::getQslLabelCardLabelBackgroundColor()
{
    QColor color(getParam("qsllabel/card_label_background_color", QStringLiteral("#ffffffff")).toString());

    return color.isValid() ? color : QColor(Qt::white);
}

void LogParam::setQslLabelCardLabelBackgroundColor(const QColor &color)
{
    setParam("qsllabel/card_label_background_color",
             color.isValid() ? color.name(QColor::HexArgb) : QColor(Qt::white).name(QColor::HexArgb));
}

QImage LogParam::getQslLabelCardBackgroundImage()
{
    QImage image;
    const QString base64 = getParam("qsllabel/card_background_image", QString()).toString();

    if ( !base64.isEmpty() )
        image.loadFromData(QByteArray::fromBase64(base64.toLatin1()));

    return image;
}

void LogParam::setQslLabelCardBackgroundImage(const QImage &image)
{
    if ( image.isNull() )
    {
        setParam("qsllabel/card_background_image", QString());
        return;
    }

    QByteArray imageData;
    QBuffer buffer(&imageData);

    if ( !buffer.open(QIODevice::WriteOnly) || !image.save(&buffer, "PNG") )
        return;

    setParam("qsllabel/card_background_image", QString::fromLatin1(imageData.toBase64()));
}

bool LogParam::getQslLabelPrintBorders()
{
    return getParam("qsllabel/print_borders", false).toBool();
}

void LogParam::setQslLabelPrintBorders(bool enabled)
{
    setParam("qsllabel/print_borders", enabled);
}

int LogParam::getQslLabelOrder()
{
    return getParam("qsllabel/order", 0).toInt();
}

void LogParam::setQslLabelOrder(int order)
{
    setParam("qsllabel/order", order);
}

bool LogParam::getQslLabelPrintQslManager()
{
    return getParam("qsllabel/qsl_manager", false).toBool();
}

void LogParam::setQslLabelPrintQslManager(bool enabled)
{
    setParam("qsllabel/qsl_manager", enabled);
}

bool LogParam::getQslLabelPrintRoutePrefix()
{
    return getParam("qsllabel/route_prefix", false).toBool();
}

void LogParam::setQslLabelPrintRoutePrefix(bool enabled)
{
    setParam("qsllabel/route_prefix", enabled);
}

QString LogParam::getQslLabelDateFormat()
{
    return getParam("qsllabel/date_format", "yyyy-MM-dd").toString();
}

void LogParam::setQslLabelDateFormat(const QString &format)
{
    setParam("qsllabel/date_format", format);
}

QString LogParam::getQslLabelSansFont()
{
    return getParam("qsllabel/sans_font", QString()).toString();
}

void LogParam::setQslLabelSansFont(const QString &family)
{
    setParam("qsllabel/sans_font", family);
}

QString LogParam::getQslLabelMonoFont()
{
    return getParam("qsllabel/mono_font", QString()).toString();
}

void LogParam::setQslLabelMonoFont(const QString &family)
{
    setParam("qsllabel/mono_font", family);
}

QColor LogParam::getQslLabelTextColor()
{
    QColor color(getParam("qsllabel/text_color", QStringLiteral("#ff000000")).toString());

    return color.isValid() ? color : QColor(Qt::black);
}

void LogParam::setQslLabelTextColor(const QColor &color)
{
    setParam("qsllabel/text_color",
             color.isValid() ? color.name(QColor::HexArgb) : QColor(Qt::black).name(QColor::HexArgb));
}

QString LogParam::getQslLabelExtraColumn()
{
    return getParam("qsllabel/extra_column", QString()).toString();
}

void LogParam::setQslLabelExtraColumn(const QString &column)
{
    setParam("qsllabel/extra_column", column);
}

QString LogParam::getQslLabelExtraColumnHeader()
{
    return getParam("qsllabel/extra_column_header", QString()).toString();
}

void LogParam::setQslLabelExtraColumnHeader(const QString &header)
{
    setParam("qsllabel/extra_column_header", header);
}

QString LogParam::getQslLabelToRadioText()
{
    return getParam("qsllabel/to_radio_text", QString()).toString();
}

void LogParam::setQslLabelToRadioText(const QString &text)
{
    setParam("qsllabel/to_radio_text", text);
}

QString LogParam::getQslLabelHdrDate()
{
    return getParam("qsllabel/hdr_date", QString()).toString();
}

void LogParam::setQslLabelHdrDate(const QString &text)
{
    setParam("qsllabel/hdr_date", text);
}

QString LogParam::getQslLabelHdrTime()
{
    return getParam("qsllabel/hdr_time", QString()).toString();
}

void LogParam::setQslLabelHdrTime(const QString &text)
{
    setParam("qsllabel/hdr_time", text);
}

QString LogParam::getQslLabelHdrBand()
{
    return getParam("qsllabel/hdr_band", QString()).toString();
}

void LogParam::setQslLabelHdrBand(const QString &text)
{
    setParam("qsllabel/hdr_band", text);
}

QString LogParam::getQslLabelHdrMode()
{
    return getParam("qsllabel/hdr_mode", QString()).toString();
}

void LogParam::setQslLabelHdrMode(const QString &text)
{
    setParam("qsllabel/hdr_mode", text);
}

QString LogParam::getQslLabelHdrQsl()
{
    return getParam("qsllabel/hdr_qsl", QString()).toString();
}

void LogParam::setQslLabelHdrQsl(const QString &text)
{
    setParam("qsllabel/hdr_qsl", text);
}

int LogParam::getQslLabelMaxRows()
{
    return getParam("qsllabel/max_rows", 4).toInt();
}

void LogParam::setQslLabelMaxRows(int rows)
{
    setParam("qsllabel/max_rows", rows);
}

double LogParam::getQslLabelFontSizeToRadio()
{
    return getParam("qsllabel/font_size_to_radio", 7.5).toDouble();
}

void LogParam::setQslLabelFontSizeToRadio(double size)
{
    setParam("qsllabel/font_size_to_radio", size);
}

double LogParam::getQslLabelFontSizeCallsign()
{
    return getParam("qsllabel/font_size_callsign", 14.0).toDouble();
}

void LogParam::setQslLabelFontSizeCallsign(double size)
{
    setParam("qsllabel/font_size_callsign", size);
}

double LogParam::getQslLabelFontSizeHeader()
{
    return getParam("qsllabel/font_size_header", 7.0).toDouble();
}

void LogParam::setQslLabelFontSizeHeader(double size)
{
    setParam("qsllabel/font_size_header", size);
}

double LogParam::getQslLabelFontSizeData()
{
    return getParam("qsllabel/font_size_data", 8.0).toDouble();
}

void LogParam::setQslLabelFontSizeData(double size)
{
    setParam("qsllabel/font_size_data", size);
}

bool LogParam::setParam(const QString &name, const QVariant &value)
{
    FCT_IDENTIFICATION;

    qCDebug(function_parameters) << name << value;

    QSqlQuery query;

    if ( ! query.prepare("INSERT OR REPLACE INTO log_param (name, value) "
                         "VALUES (:nam, :val)") )
    {
        qWarning()<< "Cannot prepare insert parameter statement for parameter" << name;
        return false;
    }

    query.bindValue(":nam", name);
    query.bindValue(":val", value);

    PARAMMUTEXLOCKER;

    if ( !query.exec() )
    {
        qWarning() << "SET - Cannot exec an insert parameter statement for" << name;
        return false;
    }

    localCache.remove(name);

    qCDebug(runtime) << "SET:" << name << "value" << value;
    return true;
}

QVariant LogParam::getParam(const QString &name, const QVariant &defaultValue)
{
    FCT_IDENTIFICATION;

    qCDebug(function_parameters) << name;

    PARAMMUTEXLOCKER;

    const QVariant *valueCached = localCache.object(name);

    if ( valueCached )
    {
        qCDebug(runtime) << "GET:" << name << "Cached value: " << *valueCached;
        return *valueCached;
    }

    QSqlQuery query;

    if ( ! query.prepare("SELECT value FROM log_param WHERE name = :nam") )
    {
        qWarning()<< "GET - Cannot prepare select parameter statement for" << name;
        return defaultValue;
    }

    query.bindValue(":nam", name);

    if ( ! query.exec() )
    {
        qWarning() << "GET - Cannot execute GetParam Select for" << name << "using default" << defaultValue;
        return defaultValue;
    }

    if ( query.first() )
    {
        if ( !query.isNull(0) )
        {
            QVariant dbValue = query.value(0);
            localCache.insert(name, new QVariant(dbValue));
            qCDebug(runtime) << "GET:" << name << "DB value: " << dbValue;
            return dbValue;
        }
        qCDebug(runtime) << "GET:" << name << "NULL value in DB - using default " << defaultValue;
    }
    else
        qCDebug(runtime) << "GET:" << name << "Key not found in DB - using default " << defaultValue;

    //localCache.insert(name, new QVariant(defaultValue)); // Do not insert default value here because
                                                           // in some use cases — for example, DXC and station_profile
                                                           // the profile is not yet accessible during the first call,
                                                           // and an empty value is incorrectly inserted into the cache.

    return defaultValue;
}

bool LogParam::setParam(const QString &name, const QStringList &value)
{
    FCT_IDENTIFICATION;

    return setParam(name, serializeStringList(value));
}

QStringList LogParam::getParamStringList(const QString &name, const QStringList &defaultValue)
{
    FCT_IDENTIFICATION;

    return deserializeStringList(getParam(name, serializeStringList(defaultValue)).toString());
}

void LogParam::clearCache()
{
    FCT_IDENTIFICATION;
    QMutexLocker locker(&cacheMutex);
    localCache.clear();
}

bool LogParam::removeParamGroup(const QString &paramGroup)
{
    FCT_IDENTIFICATION;

    qCDebug(function_parameters) << paramGroup;

    PARAMMUTEXLOCKER;

    const QStringList &keys = localCache.keys();

    for ( const QString& key : keys )
        if (key.startsWith(paramGroup)) localCache.remove(key);

    QSqlQuery query;

    if ( ! query.prepare("DELETE FROM log_param WHERE name LIKE :group ") )
    {
        qCWarning(runtime) << "Cannot prepare delete parameter statement:" << paramGroup << query.lastError();
        return false;
    }

    query.bindValue(":group", paramGroup + "%");

    if ( ! query.exec() )
    {
        qCWarning(runtime) << "Cannot remove parameter group:" << paramGroup << query.lastError();
        return false;
    }
    return true;
}

QStringList LogParam::getKeys(const QString &group)
{
    FCT_IDENTIFICATION;

    qCDebug(function_parameters) << group;

    PARAMMUTEXLOCKER;

    QSet<QString> keys; // unique values;
    QSqlQuery query;

    if ( ! query.prepare("SELECT name FROM log_param WHERE name LIKE :group ") )
    {
        qWarning()<< "Cannot prepare select parameter statement for" << group << query.lastError().text();
        return QStringList();
    }

    query.bindValue(":group", group + "%");

    if ( ! query.exec() )
    {
        qWarning() << "Cannot execute removeParamGroup statement for" << group;
        return QStringList();
    }

    while ( query.next() )
    {
        const QString &param = query.value(0).toString();
        const QString &subKey = param.mid(group.length()).section("/", 0, 0);
        if ( !subKey.isEmpty() ) keys.insert(subKey);
    }
#if (QT_VERSION >= QT_VERSION_CHECK(5, 14, 0))
    return QStringList(keys.begin(), keys.end());
#else
    return keys.toList();
#endif
}

QString LogParam::escapeString(const QString &input, QChar escapeChar, QChar delimiter)
{
    QString result;
    for (QChar ch : input)
    {
        if (ch == escapeChar || ch == delimiter) result += escapeChar;
        result += ch;
    }
    return result;
}

QString LogParam::unescapeString(const QString &input, QChar escapeChar)
{
    QString result;
    bool escaping = false;
    for ( QChar ch : input )
    {
        if ( escaping )
        {
            result += ch;
            escaping = false;
        }
        else if ( ch == escapeChar )
            escaping = true;
        else
            result += ch;
    }
    return result;
}

QString LogParam::serializeStringList(const QStringList &list, QChar delimiter, QChar escapeChar)
{
    QStringList escapedList;
    for ( const QString &item : list )
        escapedList << escapeString(item, escapeChar, delimiter);
    return escapedList.join(delimiter);
}

QStringList LogParam::deserializeStringList(const QString &input, QChar delimiter, QChar escapeChar)
{
    QStringList result;

    if ( !input.isEmpty() )
    {
        QString current;
        bool escaping = false;

        for ( QChar ch : input )
        {
            if ( escaping )
            {
                current += ch;
                escaping = false;
            }
            else if ( ch == escapeChar )
                escaping = true;
            else if ( ch == delimiter )
            {
                result << current;
                current.clear();
            }
            else
                current += ch;
        }
        result << current;
    }
    return result;
}

QCache<QString, QVariant> LogParam::localCache(300);

QMutex LogParam::cacheMutex;

#undef PARAMMUTEXLOCKER
