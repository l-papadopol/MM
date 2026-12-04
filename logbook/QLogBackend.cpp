// SPDX-License-Identifier: GPL-3.0-only
#include "QLogBackend.h"
#include "QLogProtocol.h"

#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QHostAddress>
#include <QTcpSocket>
#include <QProcess>
#include <QThread>
#include <QUuid>

namespace {

using namespace MadModemQLog;

QJsonObject request(const QString &program, const QJsonObject &message, QString &error,
                    QVector<LogbookEntry> *records = nullptr, int timeout = 10000, bool launch = true)
{
    if (encode(message).size() > maxMessageBytes - 512) {
        error = QStringLiteral("The QSO is too large for the QLog connection.");
        return {};
    }

    QTcpSocket socket;
    socket.setReadBufferSize(maxMessageBytes + 1);
    QString token;
    const auto connect = [&socket, &token] {
        socket.abort();
        QFile endpoint(endpointFile());
        if (!endpoint.open(QIODevice::ReadOnly))
            return false;
        const auto descriptor = decode(endpoint.read(4096));
        token = descriptor.value(QStringLiteral("token")).toString();
        const int port = descriptor.value(QStringLiteral("port")).toInt();
        if (token.size() != 72 || port <= 0 || port > 65535)
            return false;
        socket.connectToHost(QHostAddress::LocalHost, quint16(port));
        return socket.state() == QAbstractSocket::ConnectedState || socket.waitForConnected(90);
    };
    if (!connect()) {
        if (!launch) return {};
        if (!QProcess::startDetached(program, {})) {
            error = QStringLiteral("Cannot start the bundled QLog logbook.");
            return {};
        }
        QElapsedTimer starting;
        starting.start();
        while (!connect() && starting.elapsed() < 8000)
            QThread::msleep(120);
    }
    if (socket.state() != QAbstractSocket::ConnectedState) {
        error = QStringLiteral("The bundled QLog logbook did not respond.");
        return {};
    }
    auto authenticated = message;
    authenticated.insert(QStringLiteral("token"), token);
    socket.write(encode(authenticated));
    socket.flush();

    QElapsedTimer inactive;
    inactive.start();
    while (inactive.elapsed() < timeout) {
        if (!socket.canReadLine()) {
            if (socket.state() == QAbstractSocket::UnconnectedState ||
                socket.bytesAvailable() > maxMessageBytes)
                break;
            socket.waitForReadyRead(100);
            continue;
        }
        const auto object = decode(socket.readLine(maxMessageBytes + 1));
        const auto row = object.value(QStringLiteral("row"));
        if (records && row.isObject()) {
            records->append(decodeEntry(row.toObject()));
            inactive.restart();
            continue;
        }
        if (object.value(QStringLiteral("ok")).toBool())
            return object;
        error = object.value(QStringLiteral("error")).toString();
        break;
    }
    if (error.isEmpty())
        error = QStringLiteral("QLog did not confirm the logbook operation.");
    return {};
}

} // namespace

QLogBackend::QLogBackend(const QString &program) : m_program(program), m_hostId(QUuid::createUuid().toString(QUuid::WithoutBraces)) {}

QLogBackend QLogBackend::bundled()
{
#ifdef MADMODEM_EXPECT_QLOG
    const QDir app(QCoreApplication::applicationDirPath());
#ifdef Q_OS_WIN
    return QLogBackend(app.filePath(QStringLiteral("qlog-madmodem.exe")));
#else
    return QLogBackend(app.filePath(QStringLiteral("qlog-madmodem")));
#endif
#else
    return {};
#endif
}

bool QLogBackend::available() const { return !m_program.isEmpty(); }

bool QLogBackend::open(const QJsonObject &appearance, QString &error) const
{
    return !request(m_program, {{QStringLiteral("operation"), QStringLiteral("open")},
                                  {QStringLiteral("host"), m_hostId},
                                  {QStringLiteral("appearance"), appearance}}, error).isEmpty();
}

void QLogBackend::updateAppearance(const QJsonObject &appearance) const
{
    QString error;
    request(m_program, {{QStringLiteral("operation"), QStringLiteral("appearance")},
                        {QStringLiteral("appearance"), appearance}}, error, nullptr, 2000, false);
}

int QLogBackend::migrateLegacy(const QString &path, const QString &station, const QString &grid, QString &error) const
{
    if (path.isEmpty())
        return 0;
    const auto response = request(m_program, {{QStringLiteral("operation"), QStringLiteral("migrateLegacy")},
                                 {QStringLiteral("path"), path},
                                 {QStringLiteral("station"), station},
                                 {QStringLiteral("grid"), grid}}, error, nullptr, 180000);
    return response.isEmpty() ? -1 : response.value(QStringLiteral("count")).toInt();
}

bool QLogBackend::read(AdifLogbook &snapshot, QString &revision, QString &error, QString *settingsPage)
{
    QVector<LogbookEntry> rows;
    const auto response = request(m_program, {{QStringLiteral("operation"), QStringLiteral("snapshot")},
                                  {QStringLiteral("revision"), revision},
                                  {QStringLiteral("host"), m_hostId},
                                  {QStringLiteral("settingsReceipt"), m_settingsReceipt}}, error, &rows);
    if (response.isEmpty()) return false;
    const auto current = response.value(QStringLiteral("revision")).toString();
    if (current.isEmpty()) {
        error = QStringLiteral("QLog did not provide a valid revision.");
        return false;
    }
    const auto requestId = response.value(QStringLiteral("settingsRequest")).toString();
    const auto page = response.value(QStringLiteral("settingsPage")).toString();
    if (settingsPage && !requestId.isEmpty() && requestId != m_settingsReceipt && (page == "station" || page == "qrz")) {
        *settingsPage = page;
        m_settingsReceipt = requestId;
    }
    if (current != revision)
        snapshot.replaceCache(std::move(rows));
    revision = current;
    return true;
}

int QLogBackend::append(const LogbookEntry &entry, LogbookEntry &committed, QString &revision, QString &error) const
{
    const auto response = request(m_program, {{QStringLiteral("operation"), QStringLiteral("append")},
                                  {QStringLiteral("record"), encodeEntry(entry)},
                                  {QStringLiteral("revision"), revision}}, error);
    if (response.isEmpty())
        return -1;
    const int count = response.value(QStringLiteral("count")).toInt();
    if (count > 0) {
        const auto record = response.value(QStringLiteral("committed")).toObject();
        committed = record.isEmpty() ? entry : decodeEntry(record);
        const auto current = response.value(QStringLiteral("revision")).toString();
        if (!current.isEmpty())
            revision = current;
    }
    return count;
}
