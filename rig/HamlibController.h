#ifndef HAMLIBCONTROLLER_H
#define HAMLIBCONTROLLER_H

#include <QObject>
#include <QByteArray>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QElapsedTimer>
#include "Ts890FilterQuery.h"

class AppSettings;
class QTcpSocket;

/**
 * @brief Optional Hamlib CAT/PTT controller.
 *
 * The class is compiled as a safe stub when Hamlib headers/libraries are not
 * available.  When MadModem is built with MADMODEM_WITH_HAMLIB it owns one
 * Hamlib RIG handle, polls the transceiver frequency, and can key CAT PTT for
 * transmit.  Serial RTS/DTR is a separate, explicitly selected PTT method;
 * this controller never changes PTT route automatically after a failure.
 */
class HamlibController final : public QObject
{
    Q_OBJECT

public:
    struct Config
    {
        bool catEnabled = false;
        bool pttEnabled = false;
        // True for safe read-only tests: open CAT and read frequency only,
        // with Hamlib PTT explicitly disabled even if the dialog PTT checkbox is enabled.
        bool readOnlyTest = false;
        int rigModel = 1;
        QString rigPath;
        int baudRate = 38400;
        int dataBits = 0; // 0 = Hamlib backend default, otherwise 7 or 8
        int stopBits = 0; // 0 = Hamlib backend default, otherwise 1 or 2
        // default, none, xonxoff, hardware
        QString handshake = "default";
        // unchanged, on, off. Never changed unless explicitly selected.
        QString forceDtr = "unchanged";
        QString forceRts = "unchanged";
        // none, cat_hamlib, serial_rts, serial_dtr.
        QString pttMethod = "none";
        QString pttPort;
        int pollIntervalMs = 1000;
        // Rig mode policy: keep the current mode, use USB, or use Data/Pkt.
        // USB/Data also apply on entry to a weak-signal mode in RX.
        // PTT itself remains CAT/RTS/DTR/VOX and is not a vendor route selector.
        QString txAudioRoute = "default";
        // WSJT-X-like transmit audio source hint: front_mic or rear_data.
        // This is not a vendor route selector; it only guides Hamlib MIC/DATA PTT when available.
        QString transmitAudioSource = "rear_data";
    };

    explicit HamlibController(QObject *parent = nullptr);
    ~HamlibController() override;

    static void initializeDiagnosticTrace(); // Global logging only; no CAT I/O.
    static bool isCompiledWithHamlib();
    static int hamRadioDeluxeModelId();
    static bool isHamRadioDeluxeModel(int rigModel);

    void configure(const Config &config);
    void configureFromSettings(const AppSettings &settings);
    Config config() const { return m_config; }

    bool isConnected() const;
    double lastFrequencyHz() const { return m_lastFrequencyHz; }
    QString lastModeName() const { return m_lastModeName; }
    QString lastStatus() const { return m_lastStatus; }
    bool lastPttOn() const { return m_lastPtt; }

public slots:
    bool suspendSerialPortForCw(const QString& port);
    bool resumeSerialPortAfterCw();
    bool connectRig();
    bool disconnectRig();
    void pollNow();
    void setDigitalReceiveMode(bool enabled);
    bool setPtt(bool enabled);
    bool setFrequencyHz(double frequencyHz);
    // Prepare/restore the temporary CAT frequency transaction used by FT4/FT8
    // Split Operation. operation is "rig" or "fake_it"; rfShiftHz is the
    // 500 Hz-quantized dial correction that keeps TX audio in 1500..2000 Hz.
    bool beginFtSplitTx(const QString &operation, int rfShiftHz);
    bool endFtSplitTx();

    // IC8TEM Power and SWR: meters read while transmitting, RF power control.
    // The meter values are NaN when the rig (or its Hamlib backend) cannot
    // report them.
    void setMeterPolling(bool enabled);
    bool setRfPower(double fraction);
    void readRfPower();
    bool prepareTunePower(double fraction);
    // Call after PTT OFF, or use recoverTxCatState to also release CAT PTT.
    bool restoreTxCatSettings();
    bool recoverTxCatState();

signals:
    void statusChanged(const QString &status);
    void errorOccurred(const QString &message);
    void frequencyChanged(double frequencyHz);
    void modeChanged(const QString &modeName);
    // source: 0 unavailable, 1 backend-reported (may be nominal), 2 direct CAT.
    void receiverFilterChanged(const QString &modeName, int widthHz, int source);
    void networkLinkLost();
    void pttReadback(bool known, bool on);
    void pttChanged(bool enabled);
    /** Po in W, Po as 0..1, SWR (1 = 1:1), ALC 0..1; NaN when not available. */
    void metersChanged(double watts, double powerFraction, double swr, double alc);
    /** RF power setting 0..1 and the full scale in W at this frequency (0 = unknown). */
    void rfPowerChanged(double fraction, double fullScaleWatts);
    /** What the connected rig offers through Hamlib. */
    void powerCapabilitiesChanged(bool meters, bool powerControl);

private:
    void setStatus(const QString &status);
    void emitError(const QString &message);
    bool prepareDigitalTxAudioRoute();
    bool forceUsbMode(bool required);
    bool forceDataUsbMode(bool required);
#ifdef MADMODEM_WITH_HAMLIB
    void capturePreTxMode();
    void restorePreTxMode();
#endif
    bool sendRawCatCommand(const QByteArray &command);
    bool setHamlibPttMode(bool enabled, int onMode, const QString &label, bool reportErrors = true);
    bool setWsjtLikeCatPtt(bool enabled);

    bool connectHrd();
    void disconnectHrd();
    bool pollHrd();
    bool setHrdPtt(bool enabled);
    QString hrdEndpoint() const;
    bool hrdSendCommand(const QString &command,
                        QString *reply,
                        bool prependContext = true,
                        QString *errorMessage = nullptr);
    bool hrdSendSimpleCommand(const QString &command, QString *errorMessage = nullptr);
    bool hrdWriteAll(const QByteArray &data);
    bool hrdReadResponse(const QString &command, QString *reply, QString *errorMessage);
    int hrdFindButton(const QStringList &patterns) const;

    bool m_cwPortSuspended = false;
    bool m_cwReconnect = false;
    // IC8TEM edition, idea from VU2CPL (JTDX-VU): a network CAT link (rigctld,
    // FLRig or a LAN radio written as host:port) that is lost, or not there
    // yet, is opened again every 5 s with one status message.
    void trackNetworkRead(bool success);
    bool m_recoverPtt = false;
    bool m_verifyRelease = false;
    bool networkEndpoint() const;
    void startReconnect(bool lost);
    void tryReconnect();
    QTimer *m_reconnectTimer = nullptr;
    int m_reconnectAttempts = 0;
    int m_pollFailures = 0;
    bool m_quietReconnect = false;
    Config m_config;
    QTimer *m_pollTimer = nullptr;
    QTimer *m_meterTimer = nullptr;
    bool m_meterPolling = false;
    void pollMeters();
    void reportPowerCapabilities();
    double readRfPowerSetting();
    bool applyRfPower(double fraction);
    double m_preTunePower = -1.0;
    double m_lastFrequencyHz = 0.0;
    QString m_lastModeName;
    Ts890FilterQuery m_ts890Filter;
    QString m_filterContext;
    QElapsedTimer m_filterRetryClock;
    bool m_digitalReceiveMode = false;
    bool m_rxModeSyncPending = false;
    bool m_lastPtt = false;
    QString m_lastStatus;

    QTcpSocket *m_hrdSocket = nullptr;
    int m_hrdProtocol = 0;
    unsigned m_hrdCurrentRadio = 0;
    QStringList m_hrdButtons;
    int m_hrdPttButton = -1;
    int m_hrdAltPttButton = -1;
    bool m_vendorDataPttActive = false;

    // FT Split Operation is a single bounded transaction owned by the CAT
    // controller. While active, normal CAT frequency polling/writes are
    // suppressed so the temporary TX dial never leaks into the RX/band UI.
    bool m_ftSplitTxActive = false;
    QString m_ftSplitTxOperation;
    double m_ftSplitRxFrequencyHz = 0.0;
    double m_ftSplitTxFrequencyHz = 0.0;

#ifdef MADMODEM_WITH_HAMLIB
    struct RigDeleter;
    void *m_rig = nullptr;
    bool m_havePreTxMode = false;
    bool m_txModeChangedByMadModem = false;
    qint64 m_preTxMode = 0;
    qint64 m_preTxPassband = 0;
    qint64 m_preTxModeVfo = 0;
    bool m_preTxModeWasSplit = false;

    qint64 m_ftSplitRxVfo = 0;
    qint64 m_ftSplitTxVfo = 0;
    int m_ftSplitPreviousState = 0;
    qint64 m_ftSplitPreviousTxVfo = 0;
    double m_ftSplitPreviousTxFrequencyHz = 0.0;
#endif
};

#endif // HAMLIBCONTROLLER_H
