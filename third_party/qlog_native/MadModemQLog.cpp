#include "utils/DialogWheelGuard.h"
// SPDX-License-Identifier: GPL-3.0-only
#include "ContactStore.h"
#include "data/StationProfile.h"
#include "LogbookWindow.h"
#include "utils/CockpitTheme.h"
#include "core/LogDatabase.h"
#include "core/LOVDatabase.h"
#include "core/LOVDownloader.h"
#include "core/MembershipQE.h"
#include "logbook/QLogProtocol.h"
#include "logformat/AdiFormat.h"

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHostAddress>
#include <QSaveFile>
#include <QScopeGuard>
#include <QTcpServer>
#include <QTcpSocket>
#include <QLockFile>
#include <QLocale>
#include <QLoggingCategory>
#include <QPointer>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QSqlRecord>
#include <QTemporaryDir>
#include <QTimer>
#include <QTranslator>
#include <QFont>
#include <QLibraryInfo>
#include <QJsonArray>
#include <QUuid>

#if defined(Q_OS_UNIX)
#include <sys/resource.h>
#elif defined(Q_OS_WIN)
#include <windows.h>
#endif

QTemporaryDir tempDir;

namespace {

using namespace MadModemQLog;

class ContactInput final : public AdiFormat
{
public:
    ContactInput(QTextStream &input, QVector<LogbookEntry> entries)
        : AdiFormat(input), m_entries(std::move(entries))
    {
        setFillMissingDxcc(true);
        setDuplicateQSOCallback([](QSqlRecord *, QSqlRecord *) { return ACCEPT_ALL; });
    }

    bool importNext(QSqlRecord &record) override
    {
        if (m_next == m_entries.size())
            return false;
        const auto &entry = m_entries.at(m_next++);
        QVariantMap contact;
        for (auto it = entry.adifFields.cbegin(); it != entry.adifFields.cend(); ++it)
            contact.insert(it.key().toLower(), it.value());
        for (const auto &field : fields) {
            const auto &value = entry.*field.second;
            if (!value.isEmpty())
                contact.insert(QLatin1String(field.first), value);
        }
        if (entry.mode.compare(QStringLiteral("FT4"), Qt::CaseInsensitive) == 0) {
            contact.insert(QStringLiteral("mode"), QStringLiteral("MFSK"));
            contact.insert(QStringLiteral("submode"), QStringLiteral("FT4"));
        }
        const auto start = entry.utc.toUTC();
        const auto end = entry.utcEnd.isValid() ? entry.utcEnd.toUTC() : start;
        contact.insert(QStringLiteral("qso_date"), start.date().toString(QStringLiteral("yyyyMMdd")));
        contact.insert(QStringLiteral("time_on"), start.time().toString(QStringLiteral("HHmmss")));
        if (entry.utcEnd.isValid() || contact.value(QStringLiteral("time_off")).toString().isEmpty()) {
            contact.insert(QStringLiteral("qso_date_off"), end.date().toString(QStringLiteral("yyyyMMdd")));
            contact.insert(QStringLiteral("time_off"), end.time().toString(QStringLiteral("HHmmss")));
        }
        mapContact2SQLRecord(contact, record);
        return true;
    }

private:
    QVector<LogbookEntry> m_entries;
    qsizetype m_next = 0;
};

bool prepareStore()
{
    QSqlQuery query;
    const QStringList schema{
        QStringLiteral("CREATE TABLE IF NOT EXISTS madmodem_revisions (id INTEGER PRIMARY KEY, revision INTEGER NOT NULL)"),
        QStringLiteral("INSERT OR IGNORE INTO madmodem_revisions VALUES (1, 0)"),
        QStringLiteral("CREATE TABLE IF NOT EXISTS madmodem_receipts (id TEXT PRIMARY KEY)"),
        QStringLiteral("CREATE TABLE IF NOT EXISTS madmodem_legacy_imports (path TEXT PRIMARY KEY, imported INTEGER NOT NULL)")
    };
    for (const auto &text : schema) {
        if (!query.exec(text)) {
            qCritical() << query.lastError();
            return false;
        }
    }
    const QStringList retiredTables{
        QStringLiteral("activity_profiles"), QStringLiteral("alert_rules"), QStringLiteral("ant_profiles"),
        QStringLiteral("cwkey_profiles"), QStringLiteral("cwshortcut_profiles"),
        QStringLiteral("main_layout_profiles"), QStringLiteral("rig_profiles"),
        QStringLiteral("rot_profiles"), QStringLiteral("rot_user_buttons_profiles")
    };
    for (const auto &table : retiredTables) {
        if (!query.exec(QStringLiteral("DROP TABLE IF EXISTS ") + table)) {
            qCritical() << query.lastError();
            return false;
        }
    }

    for (const auto *action : {"INSERT", "UPDATE", "DELETE"}) {
        const auto sql = QStringLiteral("CREATE TRIGGER IF NOT EXISTS madmodem_%1 AFTER %1 ON contacts "
                                       "BEGIN UPDATE madmodem_revisions SET revision=revision+1 WHERE id=1; END")
                             .arg(QLatin1String(action));
        if (!query.exec(sql)) {
            qCritical() << query.lastError();
            return false;
        }
    }
    return true;
}

QDateTime utcValue(const QVariant &value)
{
    auto date = value.toDateTime();
    if (!date.isValid())
        date = QDateTime::fromString(value.toString(), QStringLiteral("yyyy-MM-dd HH:mm:ss"));
    if (date.isValid() && date.timeSpec() == Qt::LocalTime)
        date.setTimeSpec(Qt::UTC);
    return date.toUTC();
}

LogbookEntry contactFromRecord(const QSqlRecord &row)
{
    LogbookEntry entry;
    for (const auto &field : fields) {
        const auto key = QLatin1String(field.first);
        entry.*field.second = row.value(key == QLatin1String("call") ? QStringLiteral("callsign") : QString(key)).toString();
    }
    entry.utc = utcValue(row.value(QStringLiteral("start_time")));
    entry.utcEnd = utcValue(row.value(QStringLiteral("end_time")));
    const auto submode = row.value(QStringLiteral("submode")).toString();
    if (!submode.isEmpty())
        entry.mode = submode;
    const auto extra = QJsonDocument::fromJson(row.value(QStringLiteral("fields")).toByteArray()).object();
    for (auto it = extra.constBegin(); it != extra.constEnd(); ++it)
        entry.adifFields.insert(it.key().toUpper(), it.value().toVariant().toString());
    for (const auto *field : {"dxcc", "my_gridsquare", "my_name_intl", "my_city_intl", "my_rig_intl", "my_antenna_intl", "my_pota_ref", "my_sota_ref", "my_wwff_ref", "cqz", "ituz", "stx", "srx", "stx_string",
                              "srx_string", "contest_id", "prop_mode", "sat_name", "qsl_rcvd",
                              "lotw_qsl_rcvd", "eqsl_qsl_rcvd", "cont"}) {
        const auto text = row.value(QLatin1String(field)).toString();
        if (!text.isEmpty())
            entry.adifFields.insert(QString::fromLatin1(field).toUpper(), text);
    }
    return entry;
}

void reply(QTcpSocket *socket, const QJsonObject &result)
{
    socket->write(encode(result));
    socket->disconnectFromHost();
}

void fail(QTcpSocket *socket, const QString &error)
{
    reply(socket, {{QStringLiteral("error"), error}});
}

class Snapshot final : public QObject
{
public:
    Snapshot(QTcpSocket *socket, const QJsonObject &summary) : QObject(socket), m_socket(socket), m_summary(summary)
    {
        m_database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"),
                                               QUuid::createUuid().toString(QUuid::WithoutBraces));
        m_database.setDatabaseName(LogDatabase::dbFilename());
        m_database.setConnectOptions(QStringLiteral("QSQLITE_OPEN_READONLY"));
        if (!m_database.open()) {
            fail(m_socket, m_database.lastError().text());
            return;
        }
        m_query = QSqlQuery(m_database);
        m_query.setForwardOnly(true);
        if (!m_query.exec(QStringLiteral("SELECT * FROM contacts ORDER BY id"))) {
            fail(m_socket, m_query.lastError().text());
            return;
        }
        connect(socket, &QTcpSocket::bytesWritten, this, [this] { schedule(); });
        schedule();
    }

    ~Snapshot() override
    {
        m_query = QSqlQuery();
        const auto name = m_database.connectionName();
        m_database.close();
        m_database = QSqlDatabase();
        QSqlDatabase::removeDatabase(name);
    }

private:
    void schedule()
    {
        if (m_scheduled || m_finished || m_socket->bytesToWrite() > 256 * 1024)
            return;
        m_scheduled = true;
        QTimer::singleShot(0, this, [this] {
            m_scheduled = false;
            for (int row = 0; row < 128; ++row) {
                if (!m_query.next()) {
                    m_finished = true;
                    if (m_query.lastError().isValid())
                        fail(m_socket, m_query.lastError().text());
                    else
                        reply(m_socket, m_summary);
                    return;
                }
                const auto packet = encode({{QStringLiteral("row"), encodeEntry(contactFromRecord(m_query.record()))}});
                if (packet.size() > maxMessageBytes) {
                    m_finished = true;
                    fail(m_socket, QStringLiteral("A QSO exceeds the snapshot record size."));
                    return;
                }
                m_socket->write(packet);
            }
            schedule();
        });
    }

    QTcpSocket *m_socket;
    QJsonObject m_summary;
    QSqlDatabase m_database;
    QSqlQuery m_query;
    bool m_scheduled = false;
    bool m_finished = false;
};

} // namespace

int QLogStore::append(const LogbookEntry &entry, QString &error, LogbookEntry *committed, const StationProfile *draft)
{
    const auto id = entry.adifFields.value(QStringLiteral("APP_MADMODEM_QSO_ID"));
    if (entry.callsign.trimmed().isEmpty() || !entry.utc.isValid() || QUuid(id).isNull()) {
        error = QObject::tr("Invalid QSO callsign, date or transaction ID.");
        return -1;
    }

    auto database = QSqlDatabase::database();
    if (!database.transaction()) {
        error = database.lastError().text();
        return -1;
    }

    QSqlQuery receipt;
    receipt.prepare(QStringLiteral("INSERT OR IGNORE INTO madmodem_receipts (id) VALUES (?)"));
    receipt.addBindValue(id);
    if (!receipt.exec()) {
        error = receipt.lastError().text();
        database.rollback();
        return -1;
    }
    if (receipt.numRowsAffected() == 0) {
        database.rollback();
        return 0;
    }

    QString inputText;
    QString messages;
    QTextStream input(&inputText);
    QTextStream diagnostics(&messages);
    ContactInput reader(input, {entry});
    unsigned long warnings = 0;
    unsigned long errors = 0;
    QSqlRecord inserted;
    const auto profile = draft ? *draft : StationProfilesManager::instance()->getCurProfile1();
    const auto grid = entry.adifFields.value(QStringLiteral("MY_GRIDSQUARE"));
    const bool matches = !profile.callsign.isEmpty() && profile.callsign == entry.stationCallsign &&
                         (grid.isEmpty() || grid.compare(profile.locator, Qt::CaseInsensitive) == 0);
    if (reader.runImport(diagnostics, matches ? &profile : nullptr, &warnings, &errors, nullptr, true,
                         committed ? &inserted : nullptr) != 1 || errors) {
        database.rollback();
        error = messages.trimmed();
        if (error.isEmpty())
            error = QObject::tr("QLog could not add the QSO.");
        return -1;
    }

    if (!database.commit()) {
        error = database.lastError().text();
        database.rollback();
        return -1;
    }
    if (committed)
        *committed = contactFromRecord(inserted);
    return 1;
}

namespace {

QByteArray legacyContactKey(const LogbookEntry &entry)
{
    const auto normalized = [](const QString &value) { return value.trimmed().toUpper(); };
    const auto submode = entry.adifFields.value(QStringLiteral("SUBMODE"));
    return QJsonDocument(QJsonArray{normalized(entry.callsign), normalized(entry.stationCallsign),
        entry.utc.toUTC().toString(Qt::ISODate), normalized(entry.band),
        normalized(submode.isEmpty() ? entry.mode : submode), entry.freq.toDouble(),
        normalized(entry.adifFields.value(QStringLiteral("SAT_NAME")))}).toJson(QJsonDocument::Compact);
}

int migrateLegacy(QSqlDatabase database, const QString &path, const QString &station, const QString &grid, QString &error)
{
    const QFileInfo source(path);
    const auto canonicalPath = source.canonicalFilePath();
    if (!source.isFile() || canonicalPath.isEmpty()) {
        error = QObject::tr("The configured ADIF log could not be found.");
        return -1;
    }
    if (!database.isOpen()) {
        if (!database.open()) {
            error = database.lastError().text();
            return -1;
        }
        QSqlQuery options(database);
        if (!options.exec(QStringLiteral("PRAGMA foreign_keys=ON"))) {
            error = options.lastError().text();
            database.close();
            return -1;
        }
    }
    QSqlQuery marker(database);
    marker.prepare(QStringLiteral("SELECT imported FROM madmodem_legacy_imports WHERE path=?"));
    marker.addBindValue(canonicalPath);
    if (!marker.exec()) {
        error = marker.lastError().text();
        return -1;
    }
    if (marker.next())
        return 0;
    marker.finish();

    AdifLogbook original(canonicalPath);
    if (!original.load(&error))
        return -1;
    const auto records = original.records();
    if (records.isEmpty())
        return 0;

    QSqlQuery transaction(database);
    if (!transaction.exec(QStringLiteral("BEGIN IMMEDIATE"))) {
        error = transaction.lastError().text();
        return -1;
    }
    bool committed = false;
    const auto rollback = qScopeGuard([&] {
        if (!committed)
            database.rollback();
    });

    QSet<QByteArray> existing, unidentified;
    QSet<QString> existingIds;
    QSqlQuery contacts(QStringLiteral("SELECT callsign, station_callsign, start_time, end_time, "
                                      "band, mode, submode, freq, sat_name, fields FROM contacts"), database);
    while (contacts.next()) {
        const auto entry = contactFromRecord(contacts.record());
        const auto key = legacyContactKey(entry);
        existing.insert(key);
        const auto id = entry.adifFields.value(QStringLiteral("APP_MADMODEM_QSO_ID"));
        if (id.isEmpty()) unidentified.insert(key);
        else existingIds.insert(id);
    }
    if (contacts.lastError().isValid()) {
        error = contacts.lastError().text();
        return -1;
    }
    contacts.finish();

    QVector<LogbookEntry> pending;
    for (auto entry : records) {
        if (entry.stationCallsign.trimmed().isEmpty())
            entry.stationCallsign = station.isEmpty() ? entry.operatorCall : station;
        if (entry.adifFields.value(QStringLiteral("MY_GRIDSQUARE")).isEmpty() &&
            !grid.isEmpty() && entry.stationCallsign.compare(station, Qt::CaseInsensitive) == 0)
            entry.adifFields.insert(QStringLiteral("MY_GRIDSQUARE"), grid);
        const auto id = entry.adifFields.value(QStringLiteral("APP_MADMODEM_QSO_ID"));
        const auto key = legacyContactKey(entry);
        if (id.isEmpty() ? existing.contains(key) : (existingIds.contains(id) || unidentified.contains(key)))
            continue;
        existing.insert(key);
        if (id.isEmpty()) unidentified.insert(key);
        else existingIds.insert(id);
        pending.append(std::move(entry));
    }

    const qsizetype expected = pending.size();
    unsigned long imported = 0;
    if (expected > 0) {
        QString inputText;
        QString messages;
        QTextStream input(&inputText);
        QTextStream diagnostics(&messages);
        ContactInput reader(input, std::move(pending));
        unsigned long warnings = 0, errors = 0;
        imported = reader.runImport(diagnostics, nullptr, &warnings, &errors, nullptr, true,
                                    nullptr, true, database);
        if (errors || imported != static_cast<unsigned long>(expected)) {
            error = QObject::tr("Some old QSOs could not be imported. The ADIF file is unchanged.") +
                    QLatin1Char('\n') + messages.trimmed().right(1800);
            return -1;
        }
    }
    marker.prepare(QStringLiteral("INSERT INTO madmodem_legacy_imports (path, imported) VALUES (?, ?)"));
    marker.addBindValue(canonicalPath);
    marker.addBindValue(qulonglong(imported));
    if (!marker.exec() || !database.commit()) {
        error = marker.lastError().isValid() ? marker.lastError().text() : database.lastError().text();
        return -1;
    }
    committed = true;
    return int(imported);
}

} // namespace

int main(int argc, char **argv)
{
#ifdef Q_OS_UNIX
    setpriority(PRIO_PROCESS, 0, 5);
#elif defined(Q_OS_WIN)
    SetPriorityClass(GetCurrentProcess(), BELOW_NORMAL_PRIORITY_CLASS);
#endif
    if (!qEnvironmentVariableIsSet("QT_LOGGING_RULES"))
        QLoggingCategory::setFilterRules(QStringLiteral("qlog.*.debug=false"));
    QApplication app(argc, argv);
    DialogWheelGuard wheelGuard;
    app.installEventFilter(&wheelGuard);
    app.setApplicationName(QStringLiteral("QLog-MadModem"));
    app.setOrganizationName(QStringLiteral("MadModem"));
    app.setApplicationVersion(QStringLiteral(VERSION));
    app.setQuitOnLastWindowClosed(false);
    QTranslator translations;
    QTranslator qtTranslations;
    QString language;
    QString theme;
    QString fontSpec;
    const auto applyAppearance = [&](const QJsonObject &appearance) {
        const auto nextLanguage = appearance.value(QStringLiteral("language")).toString();
        if (!nextLanguage.isEmpty() && nextLanguage != language) {
            app.removeTranslator(&translations);
            app.removeTranslator(&qtTranslations);
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
            const auto qtTranslationsPath = QLibraryInfo::path(QLibraryInfo::TranslationsPath);
#else
            const auto qtTranslationsPath = QLibraryInfo::location(QLibraryInfo::TranslationsPath);
#endif
            if (qtTranslations.load(QStringLiteral("qtbase_") + (nextLanguage == QStringLiteral("no") ? QStringLiteral("nb") : nextLanguage), qtTranslationsPath))
                app.installTranslator(&qtTranslations);
            if (translations.load(QStringLiteral("qlog_") + nextLanguage, QStringLiteral(":/res/i18n")))
                app.installTranslator(&translations);
            language = nextLanguage;
        }
        const auto nextTheme = appearance.value(QStringLiteral("theme")).toString(QStringLiteral("avionica"));
        const auto nextFont = appearance.value(QStringLiteral("font")).toString();
        if (nextTheme != theme || nextFont != fontSpec) {
            MadModemUi::applyUiTheme(app, nextTheme);
            QFont font;
            if (!nextFont.isEmpty() && font.fromString(nextFont))
                app.setFont(font);
            theme = nextTheme;
            fontSpec = nextFont;
        }
        for (const char *key : {"mode", "frequency", "settingsFile", "rig", "antenna"}) {
            if (appearance.contains(QLatin1String(key)))
                app.setProperty(key, appearance.value(QLatin1String(key)).toString());
        }
    };
    applyAppearance({{QStringLiteral("language"), QLocale().name().section('_', 0, 0)}});
    const QDir data = LogDatabase::dbDirectory();
    if (!QDir().mkpath(data.absolutePath()))
        return 1;
    QLockFile lock(data.filePath(QStringLiteral("logbook.lock")));
    if (!lock.tryLock())
        return 1;
    if (LogDatabase::instance()->initialize() == LogDatabase::ImportResult::FAILED || !prepareStore())
        return 1;

    LOVDownloader references;
    for (const auto type : LOVDownloader::sources())
        LOVDatabase::applyReady(LOVDownloader::sourceDefinition(type), data.path());
    QObject::connect(&app, &QCoreApplication::aboutToQuit, &references, &LOVDownloader::stopUpdates);
    if (!references.seedBundledCty()) {
        qCritical() << "QLog could not initialize the bundled DXCC list.";
        return 1;
    }

    const auto endpoint = endpointFile();
    if (!QDir().mkpath(QFileInfo(endpoint).absolutePath()))
        return 1;
    QTcpServer server;
    if (!server.listen(QHostAddress::LocalHost, 0)) {
        qCritical() << server.errorString();
        return 1;
    }
    auto token = QUuid::createUuid().toString() + QUuid::createUuid().toString();
    const auto secret = token.remove(QLatin1Char('{')).remove(QLatin1Char('}'));
    QSaveFile descriptor(endpoint);
    if (!descriptor.open(QIODevice::WriteOnly))
        return 1;
#ifndef Q_OS_WIN
    if (!descriptor.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner))
        return 1;
#endif
    if (descriptor.write(encode({{QStringLiteral("port"), int(server.serverPort())},
                                 {QStringLiteral("token"), secret}})) < 0 || !descriptor.commit())
        return 1;
    QObject::connect(&app, &QCoreApplication::aboutToQuit, &app, [endpoint] { QFile::remove(endpoint); });

    QPointer<LogbookWindow> window;
    QString windowHost, settingsHost, settingsId, settingsPage;
    QTimer idle;
    idle.setSingleShot(true);
    idle.setInterval(60000);
    QObject::connect(&idle, &QTimer::timeout, &app, [&] {
        if (!window)
            app.quit();
    });
    idle.start();

    const auto session = QUuid::createUuid().toString(QUuid::WithoutBraces);
    auto metadata = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), QStringLiteral("madmodem-logbook-revision"));
    metadata.setDatabaseName(LogDatabase::dbFilename());
    metadata.setConnectOptions(QStringLiteral("QSQLITE_OPEN_READONLY"));
    if (!metadata.open()) {
        qCritical() << metadata.lastError();
        return 1;
    }
    auto migrationDatabase = QSqlDatabase::cloneDatabase(QSqlDatabase::database(),
                                                         QStringLiteral("madmodem-legacy-import"));
    const auto revision = [&session, &metadata] {
        QSqlQuery query(QStringLiteral("SELECT revision FROM madmodem_revisions WHERE id=1"), metadata);
        return query.next() ? session + QLatin1Char(':') + query.value(0).toString() : QString();
    };
    QObject::connect(&server, &QTcpServer::newConnection, &app, [&] {
        while (auto *socket = server.nextPendingConnection()) {
            QTimer::singleShot(195000, socket, &QTcpSocket::abort);
            socket->setReadBufferSize(maxMessageBytes + 1);
            QObject::connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
            QObject::connect(socket, &QTcpSocket::readyRead, socket, [&, socket] {
                if (socket->property("handled").toBool())
                    return;
                if (!socket->canReadLine()) {
                    if (socket->bytesAvailable() > maxMessageBytes)
                        fail(socket, QStringLiteral("QLog request exceeds its size limit."));
                    return;
                }
                socket->setProperty("handled", true);
                const auto message = decode(socket->readLine(maxMessageBytes + 1));
                if (message.value(QStringLiteral("token")).toString() != secret) {
                    fail(socket, QStringLiteral("Invalid QLog session."));
                    return;
                }
                idle.start();
                const auto operation = message.value(QStringLiteral("operation")).toString();
                if (operation == QLatin1String("migrateLegacy")) {
                    QString error;
                    const int count = migrateLegacy(migrationDatabase, message.value(QStringLiteral("path")).toString(),
                        message.value(QStringLiteral("station")).toString(), message.value(QStringLiteral("grid")).toString(), error);
                    if (count < 0)
                        fail(socket, error);
                    else {
                        reply(socket, {{QStringLiteral("ok"), true}, {QStringLiteral("count"), count}});
                        if (count && window)
                            window->contactsChanged();
                    }
                } else if (operation == QLatin1String("appearance") || operation == QLatin1String("open")) {
                    const auto appearance = message.value(QStringLiteral("appearance")).toObject();
                    if (appearance.contains(QStringLiteral("station"))) {
                        QString error;
                        if (!StationProfilesManager::instance()->selectMadModemStation(
                                appearance.value("station").toString().trimmed().toUpper(),
                                appearance.value("grid").toString().trimmed().toUpper(),
                                appearance.value("operatorName").toString(), appearance.value("qth").toString(), error)) {
                            fail(socket, error);
                            return;
                        }
                    }
                    const auto requestedLanguage = appearance.value(QStringLiteral("language")).toString();
                    // Designer widgets are recreated at the next opening to retain an in-progress QSO.
                    auto liveAppearance = appearance;
                    if (window)
                        liveAppearance.remove(QStringLiteral("language"));
                    if (!liveAppearance.isEmpty())
                        applyAppearance(liveAppearance);
                    if (operation == QLatin1String("appearance")) {
                        if (window)
                            window->refreshAppearance();
                        reply(socket, {{QStringLiteral("ok"), true}});
                        return;
                    }
                    if (window && !requestedLanguage.isEmpty() && requestedLanguage != language && !window->hasDraft() && !app.activeModalWidget()) {
                        window->close();
                        delete window.data();
                        applyAppearance(appearance);
                    }
                    if (!window) {
                        window = new LogbookWindow;
                        QObject::connect(window, &LogbookWindow::settingsRequested, &app, [&](const QString &page) {
                            settingsHost = windowHost;
                            settingsId = QUuid::createUuid().toString(QUuid::WithoutBraces);
                            settingsPage = page;
                        });
                        QTimer::singleShot(0, &references, &LOVDownloader::startUpdates);
                        QTimer::singleShot(0, MembershipQE::instance(), &MembershipQE::updateLists);
                        window->setAttribute(Qt::WA_DeleteOnClose);
                        QObject::connect(window, &QObject::destroyed, &idle, [&idle] { idle.start(); });
                    }
                    window->refreshAppearance();
                    windowHost = message.value(QStringLiteral("host")).toString();
                    window->applyOperatingDefaults();
                    if (window->isMinimized())
                        window->showNormal();
                    window->show();
                    window->raise();
                    window->activateWindow();
                    reply(socket, {{QStringLiteral("ok"), true}});
                } else if (operation == QLatin1String("append")) {
                    QString error;
                    LogbookEntry committed;
                    const auto previous = revision();
                    const int count = QLogStore::append(
                        decodeEntry(message.value(QStringLiteral("record")).toObject()), error, &committed);
                    if (count < 0) {
                        fail(socket, error);
                    } else {
                        QJsonObject result{{QStringLiteral("ok"), true}, {QStringLiteral("count"), count}};
                        if (count > 0) {
                            result.insert(QStringLiteral("committed"), encodeEntry(committed));
                            if (message.value(QStringLiteral("revision")).toString() == previous)
                                result.insert(QStringLiteral("revision"), revision());
                        }
                        reply(socket, result);
                        if (count && window)
                            window->contactsChanged();
                    }
                } else if (operation == QLatin1String("snapshot")) {
                    const auto current = revision();
                    QJsonObject summary{{QStringLiteral("ok"), true}, {QStringLiteral("revision"), current}};
                    if (!settingsId.isEmpty() && !settingsHost.isEmpty() && message.value("host").toString() == settingsHost) {
                        if (message.value("settingsReceipt").toString() == settingsId)
                            settingsId.clear();
                        else {
                            summary.insert(QStringLiteral("settingsRequest"), settingsId);
                            summary.insert(QStringLiteral("settingsPage"), settingsPage);
                        }
                    }
                    if (current.isEmpty())
                        fail(socket, QStringLiteral("QLog could not read the logbook revision."));
                    else if (message.value(QStringLiteral("revision")).toString() == current)
                        reply(socket, summary);
                    else
                        new Snapshot(socket, summary);
                } else {
                    fail(socket, QStringLiteral("Unsupported QLog operation."));
                }
            });
        }
    });
    return app.exec();
}
