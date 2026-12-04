#pragma once

#include "AdifLogbook.h"
#include "QLogBackend.h"
#include "../runtime/BackgroundQueue.h"
#include <QCoreApplication>
#include <QEvent>
#include <QHash>
#include <QTimer>
#include <QUuid>
#include <functional>
#include <memory>
#include <vector>

// The store is touched exclusively by the serial queue. The GUI receives a
// committed, implicitly shared snapshot, never speculative records. All write
// paths (including the editor dialog) must use this service.
class AsyncLogbook final : public QObject
{
public:
    using Completion = std::function<void(int, const QString &)>;
    using ImportCompletion = std::function<void(int, int, const QString &)>;
    explicit AsyncLogbook(AdifLogbook *mirror, QObject *parent = nullptr,
                          const QLogBackend &qlog = QLogBackend())
        : QObject(parent), m_mirror(mirror), m_store(*mirror), m_qlog(qlog) {}
    ~AsyncLogbook() override { m_queue.stop(); }

    void setResetHandler(std::function<void()> handler) { m_resetHandler = std::move(handler); }
    void setChangeHandler(std::function<void()> handler) { m_changeHandler = std::move(handler); }
    void setSettingsHandler(std::function<void(const QString &)> handler) { m_settingsHandler = std::move(handler); }
    bool usesQLog() const { return m_qlog.available(); }

    void openQLog(const QJsonObject &appearance, Completion done) {
        submit(++m_sequence, [this, appearance](AdifLogbook &, QString &error) {
            return m_qlog.open(appearance, error) ? 0 : -1;
        }, std::move(done));
    }

    void updateQLogAppearance(const QJsonObject &appearance) {
        if (!usesQLog()) return;
        m_queue.post([this, appearance] { m_qlog.updateAppearance(appearance); });
    }

    void migrateLegacy(const QString &path, const QString &station, const QString &grid, Completion done) {
        submit(++m_sequence, [this, path, station, grid](AdifLogbook &, QString &error) {
            return m_qlog.migrateLegacy(path, station, grid, error);
        }, std::move(done));
    }

    void refreshQLog() {
        if (!usesQLog() || busy()) return;
        submit(++m_sequence, [this](AdifLogbook &store, QString &error) {
            const QString previous = m_qlogRevision;
            QString page;
            if (!m_qlog.read(store, m_qlogRevision, error, &page)) return -1;
            if (!page.isEmpty()) {
                QMetaObject::invokeMethod(this, [this, page] {
                    if (m_settingsHandler) m_settingsHandler(page);
                }, Qt::QueuedConnection);
            }
            if (previous == m_qlogRevision) return 0;
            m_indexesValid = false;
            return 1;
        }, [this](int changed, const QString &) {
            if (changed > 0 && m_resetHandler) m_resetHandler();
        });
    }

    void append(const LogbookEntry &entry, Completion done, bool recentFtDuplicate = false,
                const QString &expectedPath = QString()) {
        const quint64 request = ++m_sequence;
        LogbookEntry queuedEntry = entry;
        if (usesQLog() && queuedEntry.adifFields.value(QStringLiteral("APP_MADMODEM_QSO_ID")).isEmpty()) {
            queuedEntry.adifFields.insert(QStringLiteral("APP_MADMODEM_QSO_ID"),
                                         QUuid::createUuid().toString(QUuid::WithoutBraces));
        }
        Operation operation = [this, entry = queuedEntry, recentFtDuplicate, expectedPath](AdifLogbook &store, QString &error) {
            if (!expectedPath.isEmpty() && !store.isCurrentFile(expectedPath)) {
                error = QStringLiteral("The active logbook has changed. Open the QSO again.");
                return -1;
            }
            ensureIndexes(store);
            const auto id = entry.adifFields.value(QStringLiteral("APP_MADMODEM_QSO_ID"));
            if (!id.isEmpty() && m_recordIds.contains(id)) return 0;
            if (recentFtDuplicate) {
                const auto dates = m_ftDates.value(ftKey(entry));
                for (const auto &date : dates)
                    if (date.isValid() && qAbs(date.secsTo(entry.utc)) < 600) return 0;
            }
            if (usesQLog()) {
                LogbookEntry committed;
                const int count = m_qlog.append(entry, committed, m_qlogRevision, error);
                if (count <= 0) return count;
                store.cacheCommittedEntry(committed);
                indexEntry(committed);
            } else {
                if (!store.append(entry, &error)) return -1;
                indexEntry(entry);
            }
            return 1;
        };
        submit(request, operation, std::move(done), expectedPath.isEmpty());
    }
    void importFile(const QString &path, ImportCompletion done) {
        const auto duplicates = std::make_shared<int>(0);
        submit(++m_sequence, [this, path, duplicates](AdifLogbook &store, QString &error) {
            m_indexesValid = false;
            if (usesQLog()) {
                error = QStringLiteral("Import ADIF from the QLog window.");
                return -1;
            }
            int count = 0;
            return store.importAdif(path, &count, &error, duplicates.get()) ? count : -1;
        }, [duplicates, done = std::move(done)](int count, const QString &error) {
            if (done) done(count, *duplicates, error);
        }, false, true);
    }
    void update(const QString &path, const LogbookEntry &original, const LogbookEntry &entry, Completion done) {
        submit(++m_sequence, [this, path, original, entry](AdifLogbook &store, QString &error) {
            if (usesQLog()) {
                error = QStringLiteral("Edit QSOs from the QLog window.");
                return -1;
            }
            if (!store.isCurrentFile(path)) {
                error = QStringLiteral("The active logbook has changed. Open the QSO again.");
                return -1;
            }
            if (!store.updateEntry(original, entry, &error)) return -1;
            m_indexesValid = false;
            return 1;
        }, std::move(done), false, true);
    }
    void remove(const QVector<LogbookEntry> &records, Completion done) {
        submit(++m_sequence, [this, records](AdifLogbook &store, QString &error) {
            if (usesQLog()) {
                error = QStringLiteral("Delete QSOs from the QLog window.");
                return -1;
            }
            m_indexesValid = false;
            return store.removeEntries(records, &error);
        }, std::move(done), false, true);
    }
    void reload(const QString &path, Completion done) {
        submit(++m_sequence, [this, path](AdifLogbook &store, QString &error) {
            AdifLogbook next(path);
            if (usesQLog()) {
                QString revision;
                if (!m_qlog.read(next, revision, error)) return -1;
                m_qlogRevision = revision;
            } else if (!next.load(&error)) {
                return -1;
            }
            store = std::move(next);
            m_indexesValid = false;
            return store.count();
        }, std::move(done), false, true);
    }
    bool busy() const { return m_pending != 0; }
    bool hasUnsaved() const { return !m_failed.isEmpty(); }
    void retryFailed() {
        const auto failed = m_failed;
        for (auto it = failed.cbegin(); it != failed.cend(); ++it)
            submit(it.key(), it->operation, it->done, true);
    }
    void whenIdle(std::function<void()> done) {
        m_idle.push_back(std::move(done));
        notifyIdle();
    }
    // Destruction fallback. Normal Close uses whenIdle and keeps the event loop
    // alive, allowing completion/error handling before deciding whether to exit.
    void drain() {
        while (m_pending) {
            m_queue.drain();
            QCoreApplication::sendPostedEvents(this, QEvent::MetaCall);
        }
    }
private:
    using Operation = std::function<int(AdifLogbook &, QString &)>;
    struct Failed { Operation operation; Completion done; };
    void submit(quint64 request, Operation operation, Completion done, bool retainFailure = false, bool reset = false) {
        ++m_pending;
        m_queue.post([this, request, operation, done, retainFailure, reset] {
            QString error;
            const int result = operation(m_store, error);
            const auto snapshot = std::make_shared<AdifLogbook>(m_store);
            QMetaObject::invokeMethod(this, [this, request, operation, done, retainFailure, reset, result, error, snapshot] {
                *m_mirror = *snapshot;
                if (retainFailure && result < 0) m_failed.insert(request, {operation, done});
                else m_failed.remove(request);
                // Keep pending true through the callback: Close can be requested
                // from a modal error box nested inside that callback.
                if (reset && result >= 0 && m_resetHandler) m_resetHandler();
                if ((result > 0 || (reset && result == 0)) && m_changeHandler) m_changeHandler();
                if (done) done(result, error);
                --m_pending;
                notifyIdle();
            }, Qt::QueuedConnection);
        });
    }
    void notifyIdle() {
        if (m_pending || m_idle.empty()) return;
        auto callbacks = std::move(m_idle);
        m_idle.clear();
        QTimer::singleShot(0, this, [callbacks] { for (const auto &done : callbacks) done(); });
    }
    static QString ftKey(const LogbookEntry &entry) {
        return entry.stationCallsign.trimmed().toUpper() + QLatin1Char('|') +
            entry.callsign.trimmed().toUpper() + QLatin1Char('|') +
            entry.band.trimmed().toUpper() + QLatin1Char('|') + entry.mode.trimmed().toUpper();
    }
    void indexEntry(const LogbookEntry &entry) {
        const auto id = entry.adifFields.value(QStringLiteral("APP_MADMODEM_QSO_ID"));
        if (!id.isEmpty()) m_recordIds.insert(id);
        m_ftDates[ftKey(entry)].append(entry.utc);
    }
    void ensureIndexes(const AdifLogbook &store) {
        if (m_indexesValid) return;
        m_recordIds.clear(); m_ftDates.clear();
        for (const auto &entry : store.records()) indexEntry(entry);
        m_indexesValid = true;
    }
    bool m_indexesValid = false; // worker-only, including indexes below
    QSet<QString> m_recordIds;
    QHash<QString, QVector<QDateTime>> m_ftDates;
    std::function<void()> m_resetHandler; // GUI-only
    std::function<void()> m_changeHandler;
    AdifLogbook *m_mirror;
    AdifLogbook m_store;
    QLogBackend m_qlog;
    std::function<void(const QString &)> m_settingsHandler;
    QString m_qlogRevision;
    quint64 m_sequence = 0;
    int m_pending = 0;
    QHash<quint64, Failed> m_failed;
    std::vector<std::function<void()>> m_idle;
    BackgroundQueue m_queue;
};
