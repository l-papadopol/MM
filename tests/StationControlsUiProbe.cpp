// Optional Linux probe linked to MM's normal application objects.
#include "mainwindow.h"
#include "ui_mainwindow.h"
#include "network/QsoUdpBroadcaster.h"
#include "updates/UpdateController.h"
#include "utils/DialogWheelGuard.h"
#include "MadModemBuildInfo.h"
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QElapsedTimer>
#include <QProcess>
#include <QTcpServer>
#include <QThread>
#include <QMenu>
#include <QScrollArea>
#include <QScrollBar>
#include <QSettings>
#include <QTemporaryDir>
#include <QSpinBox>
#include <QUdpSocket>
#include <QVBoxLayout>
#include <QWheelEvent>
#include <iostream>
#include <stdexcept>

static void check(bool value, const char *message)
{
    if (!value) throw std::runtime_error(message);
}

static void checkProbeAndWheel()
{
    QUdpSocket receiver;
    check(receiver.bind(QHostAddress(QHostAddress::LocalHost), quint16(0)), "UDP listener");
    auto sent = QsoUdpBroadcaster::sendProbe("localhost", receiver.localPort());
    check(sent.ok && receiver.waitForReadyRead(1000), "UDP heartbeat missing");
    QByteArray bytes(int(receiver.pendingDatagramSize()), Qt::Uninitialized);
    receiver.readDatagram(bytes.data(), bytes.size());
    check(bytes == QsoUdpBroadcaster::buildHeartbeatDatagram(qApp->applicationVersion()), "probe sent a contact");
    check(!QsoUdpBroadcaster::sendProbe("bad-endpoint", receiver.localPort()).ok, "accepted invalid endpoint");

    DialogWheelGuard guard;
    qApp->installEventFilter(&guard);
    QDialog dialog;
    QVBoxLayout layout(&dialog);
    QScrollArea area;
    layout.addWidget(&area);
    QWidget page;
    page.resize(200, 700);
    QSpinBox spin(&page);
    spin.setValue(40);
    area.setWidget(&page);
    dialog.resize(260, 180);
    dialog.show();
    qApp->processEvents();
    spin.clearFocus();
    const auto scroll = [&] {
        QWheelEvent wheel(QPointF(5, 5), QPointF(5, 5), QPoint(), QPoint(0,-120),
                          Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
        QCoreApplication::sendEvent(&spin, &wheel);
    };
    scroll();
    check(spin.value() == 40 && area.verticalScrollBar()->value() > 0, "wheel changed an unfocused setting");
    spin.setFocus(Qt::TabFocusReason);
    scroll();
    check(spin.value() == 39, "wheel ignored keyboard-selected setting");
    area.takeWidget();
}

static void checkUpdates()
{
    if (QStringLiteral(MADMODEM_BUILD_NUMBER).toUInt() == 0) return;
    QSettings settings(AppSettings::settingsFilePath(), QSettings::IniFormat);
    settings.setValue("Updates/checkAtStartup", true);
    QWidget window;
    QMenu menu;
    UpdateController updater(&window, &menu, [] { return true; });
    updater.fail("temporary", true);
    check(updater.m_automaticCheck->interval() == 3600000, "hourly retry");
    updater.fail("permanent", false);
    check(updater.m_automaticCheck->interval() == 86400000, "permanent failure delay");
    UpdateController restarted(&window, &menu, [] { return true; });
    restarted.scheduleAutomatic();
    check(restarted.m_automaticCheck->interval() > 86300000, "daily timer lost on restart");
}

static void checkFt(MainWindow &w)
{
    for (const QString mode : {QStringLiteral("FT8"), QStringLiteral("FT4")}) {
        w.ui->cmbMode->setCurrentText(mode);
        w.m_settings.textMyCallsign = "IZ6NNH";
        w.m_settings.textMyLocator = "JN63";
        w.m_audioEngine->m_running = true;
        w.m_rxRunning = true;
        w.m_cmbFt8Band->setCurrentText("20m");
        w.handleRigFrequencyChanged(14074000);
        w.m_ftSession.startQso("F1ABC","JN18",900);
        w.m_ft8PendingTxArmed = true;
        w.handleRigFrequencyChanged(14074500);
        check(w.m_ft8PendingTxArmed, "in-band shift cancelled TX");
        w.handleRigFrequencyChanged(7074000);
        check(!w.m_ft8PendingTxArmed && !w.m_ftSession.qsoActive && w.m_ft8OperatorStopLatched, "radio QSY left TX armed");
        w.m_ft8OperatorStopLatched = false;
        w.m_ftSession.startQso("F1ABC","JN18",900);
        w.stopAndRequeueFtTarget();
        check(w.m_ftCqWorkList.entries.size() == 1 && w.m_ftCqWorkList.entries.first().keepUntilHeard &&
              !w.m_ftCqWorkList.running && !w.m_ftSession.qsoActive, "requeued contact lost or called immediately");
        const auto now = QDateTime::currentMSecsSinceEpoch();
        const int period = Ft8Mode::profileForMode(mode).slotMs;
        MainWindow::Ft8QueuedCaller caller;
        caller.call = "DL1ABC";
        caller.latestDecode.slotStartUtcMs = now - 4 * period;
        w.m_ft8CallerQueue.append(caller);
        caller.call = "G1ABC";
        caller.latestDecode.slotStartUtcMs = now - period;
        w.m_ft8CallerQueue.append(caller);
        check(w.nextFreshFtCaller(now) == 1, "expired caller retained priority");
        w.m_ftSession.startQso("F1ABC","JN18",900);
        w.m_ft8PendingTxArmed = true;
        w.m_cmbFt8Band->setCurrentText("20m");
        check(w.m_ftCqWorkList.entries.isEmpty() && w.m_ft8CallerQueue.isEmpty() && !w.m_ft8PendingTxArmed,
              "MM QSY retained old-band work");
    }
    w.m_settings.hamlibTxAudioRoute = "data_pkt";
    w.m_rigCatConnected = true;
    w.m_lastRigModeName = "CW";
    w.updateRigControlStatusUi();
    check(w.m_lblRigFrequency->text().contains("USB-D") && w.m_lblRigFrequency->property("mmRole") == "warning", "mode mismatch hidden");
    w.m_lastRigModeName = "PKTUSB";
    w.updateRigControlStatusUi();
    check(w.m_lblRigFrequency->property("mmRole") != "warning", "digital USB alias rejected");
}

static void checkCapture(MainWindow &w)
{
    w.m_rxRunning = true;
    w.m_rxStartPending = w.m_rxStopPending = w.m_txPreparationPending = false;
    w.m_audioEngine->m_running = true;
    const qint64 now = AudioBlock::steadyNowNs();
    w.m_audioEngine->m_inputOpenedNs = now - 12000000000LL;
    w.m_audioEngine->m_lastBlockNs = now;
    w.checkSoundCardAudio();
    check(w.m_soundCardWatchdogStage == 0, "recent PCM triggered restart");
    w.m_audioEngine->m_lastBlockNs = now - 11000000000LL;
    w.m_txPreparationPending = true;
    w.checkSoundCardAudio();
    check(w.m_soundCardWatchdogStage == 0, "watchdog interrupted TX preparation");
    w.m_txPreparationPending = false;
    w.checkSoundCardAudio();
    check(w.m_soundCardWatchdogStage == 1 && w.m_rxStopPending, "stalled stream did not request restart");
    w.m_audioStopCompletion = {};
    w.stopAudioInputBlocking();
    w.m_rxStopPending = false;
    w.m_rxRunning = true;
    w.m_audioEngine->m_running = true;
    w.checkSoundCardAudio();
    check(w.m_soundCardWatchdogStage == 2 && !w.m_rxStopPending, "repeated restart");
    w.m_audioEngine->m_lastBlockNs = AudioBlock::steadyNowNs();
    w.checkSoundCardAudio();
    check(w.m_soundCardWatchdogStage == 0, "capture did not recover");
    w.m_audioEngine->m_running = false;
    w.m_rxRunning = false;
}

// Run with MADMODEM_TEST_RIGCTLD pointing to Hamlib's rigctld executable.
static void checkRigctld(const QString &program)
{
    QTcpServer reservation;
    check(reservation.listen(QHostAddress::LocalHost, 0), "reserve rigctld port");
    const QString port = QString::number(reservation.serverPort());
    reservation.close();
    HamlibController cat;
    HamlibController::Config config;
    config.catEnabled = config.pttEnabled = true;
    config.pttMethod = "cat_hamlib";
    config.rigModel = 2; // NET rigctl client, dummy rig on server
    config.pollIntervalMs = 300;
    config.rigPath = "127.0.0.1:" + port;
    bool lost = false, pttOff = false;
    QObject::connect(&cat, &HamlibController::networkLinkLost, [&] { lost = true; });
    QObject::connect(&cat, &HamlibController::pttReadback, [&](bool known, bool on) { pttOff = known && !on; });
    cat.configure(config);
    check(!cat.isConnected() && cat.m_reconnectTimer->isActive(), "missing network endpoint");
    QProcess daemon;
    const auto start = [&] {
        daemon.start(program, {"-m", "1", "-T", "127.0.0.1", "-t", port});
        check(daemon.waitForStarted(), "launch dummy rig");
    };
    const auto wait = [](auto predicate, const char *failure) {
        QElapsedTimer timer;
        timer.start();
        while (!predicate() && timer.elapsed() < 35000) {
            qApp->processEvents();
            QThread::msleep(20);
        }
        check(predicate(), failure);
    };
    start();
    wait([&] { return cat.isConnected() && cat.lastFrequencyHz() > 0; }, "initial CAT reconnection");
    check(!cat.lastModeName().isEmpty(), "mode readback");
    daemon.kill();
    check(daemon.waitForFinished(), "stop dummy rig");
    wait([&] { return lost; }, "network loss masked by cached frequency");
    pttOff = false;
    start();
    wait([&] { return cat.isConnected() && cat.lastFrequencyHz() > 0 && pttOff; }, "CAT recovery and PTT readback");
    cat.disconnectRig();
    daemon.kill();
    daemon.waitForFinished();
    std::cout << "PASS rigctld absent at startup, disconnect and reconnect with readback\n";
}

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    app.setApplicationName("MadModem");
    QTemporaryDir profile;
    check(profile.isValid(), "temporary profile");
    qputenv("XDG_DATA_HOME", profile.path().toUtf8());
    qputenv("XDG_CONFIG_HOME", profile.path().toUtf8());
    checkProbeAndWheel();
    checkUpdates();
    MainWindow window;
    checkFt(window);
    checkCapture(window);
    const QString daemon = qEnvironmentVariable("MADMODEM_TEST_RIGCTLD");
    if (!daemon.isEmpty()) checkRigctld(daemon);
    std::cout << "PASS FT8/FT4 QSY, requeue, freshness, CAT mode, capture watchdog, UDP heartbeat, wheel and update timers\n";
}
