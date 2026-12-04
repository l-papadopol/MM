#include "runtime/AsyncCatCommand.h"
#include "runtime/RxDecoderWorker.h"
#include "runtime/LogbookIndexWorker.h"
#include "runtime/TextAssistWorker.h"
#include "modems/rtty/RttyAfc.h"
#include "audio/AudioContinuity.h"
#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include "audio/AudioEngine.h"
#include "audio/BoundedAudioDispatcher.h"
#include "audio/RxAudioRecorder.h"
#include "audio/TxAudioEngine.h"
#include "audio/FtTxWorker.h"
#include "dsp/DspEngine.h"
#include "dsp/common/DspConditioner.h"
#include "dialogs/BandSchedulerDialog.h"
#include "dialogs/AppSettingsDialog.h"
#include "modems/weatherfax/WeatherFaxDecoder.h"
#include "modems/sstv/SstvDecoder.h"
#include "modems/rtty/RttyDecoder.h"
#include "modems/rtty/RttyMultiDecoder.h"
#include "modems/rtty/contest/RttyContestRules.h"
#include "modems/bpsk31/Bpsk31Decoder.h"
#include "modems/mfsk/MfskDecoder.h"
#include "modems/cw/CwDecoder.h"
#include "modems/hell/HellschreiberDecoder.h"
#include "modems/ft8/Ft8Mode.h"
#include "modems/ft8/Ft8RxDecoder.h"
#include "modems/ft8/FtDecodeFilter.h"
#include "modems/ft8/FtCqWorkList.h"
#include "modems/ft8/FtSlotScheduler.h"
#include "modems/ft8/FtQsoSequencer.h"
#include "modems/ft8/FtQsoSession.h"
#include "modems/ft8/FtTxPlan.h"
#include "modems/ft8/FtStandardMessageSet.h"
#include "modems/radiotelescope/RadioTelescopeMode.h"
#include "modems/msk144/Msk144Mode.h"
#include "modems/msk144/Msk144Decoder.h"
#include "modems/q65/Q65Mode.h"
#include "modems/q65/Q65Decoder.h"
#include "settings/AppSettings.h"
#include "logbook/AdifLogbook.h"
#include "widgets/FaxImageWidget.h"
#include "widgets/WaterfallWidget.h"
#include "widgets/RadioTelescopeHeatmapWidget.h"
#include "widgets/CwDiagnosticWidget.h"
#include "widgets/QsoMapWidget.h"
#include "rig/HamlibController.h"
#include "rotator/CatRotatorController.h"
#include "rotator/CatRotatorPanel.h"
#include "rotator/RotatorPeakSearch.h"
#include "third_party/decodium_gpl/port/NtpClient.hpp"

#include <QComboBox>
#include <QColor>
#include <QDateTime>
#include <QImage>
#include <QList>
#include <QPointF>
#include <QHash>
#include <QPointer>
#include <QSet>
#include <QVariantList>
#include <QVariantMap>
#include <QVector>
#include <QMainWindow>
#include <QStackedWidget>
#include <QSerialPort>
#include <QDateTime>
#include <QElapsedTimer>
#include <QTimer>
#include <memory>
#include <QThread>

class QGroupBox;
class SstvImageArchive;
class QToolButton;
class QLabel;
class QProgressBar;
class QPushButton;
class QDoubleSpinBox;
class QSpinBox;
class QSlider;
class QCheckBox;
class QPlainTextEdit;
class QWidget;
class QLineEdit;
class QScrollArea;
class QTableWidget;
class QTableWidgetItem;
class QRadioButton;
class QLCDNumber;
class Ft8SlotClockWidget;
class PowerSwrWindow;
class LocatorSources;
class LotwUsers;
class QAction;
class QActionGroup;
class QMenu;
class RttyScopeWidget;
class QTabWidget;
class QVBoxLayout;
class QGridLayout;
class QCheckBox;
class QCloseEvent;
class LedVuMeterWidget;

QT_BEGIN_NAMESPACE
namespace Ui {
class MainWindow;
}
QT_END_NAMESPACE


/**
 * @brief One decoded CQ waiting for Evil Auto QSO priority selection.
 *
 * Auto QSO must not answer the first CQ that happens to be emitted by the
 * decoder.  A full FT pass can contain many simultaneous CQs; MM buffers them
 * briefly, ranks them by worked-needed value and distance, then starts exactly
 * one QSO.
 */
struct Ft8FullAutoCqCandidate
{
    Ft8RxDecoder::Decode decode;
    QString call;
    QString grid;
    QString distanceGrid;
    QString country;
    QString dxcc;
    QString band;
    QString mode;
    bool valid = false;
    bool cq = true;
    bool workedCall = false;
    bool newCountry = false;
    bool newGrid = false;
    bool newBand = false;
    bool newMode = false;
    double distanceKm = -1.0;
    QDateTime queuedUtc;
    QString priorityText;
    static bool higherPriority(const Ft8FullAutoCqCandidate &a, const Ft8FullAutoCqCandidate &b) {
        if (a.newCountry != b.newCountry) return a.newCountry;
        if (a.newGrid != b.newGrid) return a.newGrid;
        if (a.newBand != b.newBand) return a.newBand;
        if (a.newMode != b.newMode) return a.newMode;
        if (a.workedCall != b.workedCall) return !a.workedCall;
        if (qAbs(a.distanceKm - b.distanceKm) > 1.0) return a.distanceKm > b.distanceKm;
        if (a.decode.snrDb != b.decode.snrDb) return a.decode.snrDb > b.decode.snrDb;
        return a.decode.frequencyHz < b.decode.frequencyHz;
    }
};

/**
 * @brief Main application window for MadModem.
 *
 * Purpose:
 * - Own the main UI.
 * - Load and save persistent settings from settings.mad.
 * - Open the Audio / PTT settings dialog from the menu action.
 * - Start and stop the RX audio path using the saved audio input device.
 * - Show input level diagnostics.
 * - Display the live audio waterfall.
 * - Display the WeatherFax decoded image.
 * - Bind WeatherFax UI settings to the decoder.
 * - Enforce mutual exclusion between RX and TX/PTT operations.
 */
class QrzLookupPanel;
class CwSerialTransmitter;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    /**
     * @brief Creates the main window and initializes UI/device/settings state.
     */
    explicit MainWindow(QWidget *parent = nullptr);

    /**
     * @brief Releases UI resources and disables PTT if active.
     */
    ~MainWindow() override;

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;
    void closeEvent(QCloseEvent *event) override;

private slots:
    /**
     * @brief Refreshes hidden compatibility audio and serial device lists.
     */
    void refreshDevices();

    /**
     * @brief Starts the selected RX audio input.
     */
    void startRx();

    /**
     * @brief Stops the active RX audio input.
     */
    void stopRx();

    /** Starts recording the exact live mono RX stream to a WAV file. */
    void startRxAudioRecording();

    /** Stops and finalizes the active RX WAV recording. */
    void stopRxAudioRecording();

    /**
     * @brief Toggles the main receiver state button between Ready and RX.
     */
    void toggleRxReady();

    /**
     * @brief Pulses RTS for a short PTT test.
     */
    void testPtt();

    /**
     * @brief Ends the active PTT test pulse.
     */
    void finishPttTest();

    /**
     * @brief Starts image transmission using the active modem mode.
     */
    void startImageTx();

    /**
     * @brief Stops the active image transmission.
     */
    void stopImageTx();

    /**
     * @brief Loads a still image for WEFAX/SSTV transmission.
     */
    void loadTxImage();

    /**
     * @brief Handles TX audio engine startup.
     */
    void handleTxStarted();

    /**
     * @brief Handles TX audio engine stop.
     */
    void handleTxStopped();

    /**
     * @brief Handles natural end of TX image modulation.
     */
    void handleTxFinished();

    /**
     * @brief Handles TX audio output errors.
     */
    void handleTxError(const QString &message);

    /**
     * @brief Updates the TX progress overlay and progress bar.
     */
    void handleTxProgress(double progress);

    /**
     * @brief Starts image TX from the top operation button.
     */
    void txToneTest();

    /**
     * @brief Handles input level updates from AudioEngine.
     */
    void handleAudioLevel(int percent, double db, double rms);

    /**
     * @brief IC8TEM edition, idea from VU2CPL (JTDX-VU): 10 s without audio
     * from the sound card while receiving restarts the input once, then warns.
     */
    void checkSoundCardAudio();

    /**
     * @brief Handles audio startup confirmation.
     */
    void handleAudioStarted();

    /**
     * @brief Handles audio stop confirmation.
     */
    void handleAudioStopped();

    /**
     * @brief Handles audio engine errors.
     */
    void handleAudioError(const QString &message);

    /**
     * @brief Handles dominant frequency updates from DspEngine.
     */
    void handleDominantFrequency(double frequencyHz, double levelDb);

    /**
     * @brief Handles WeatherFax decoder status text.
     */
    void handleWeatherFaxStatus(const QString &status);

    /**
     * @brief Handles automatic WeatherFax tone updates from the live decoder.
     */
    void handleWeatherFaxToneRangeUpdated(double blackHz, double whiteHz);

    /**
     * @brief Handles completed WEFAX images for optional unattended auto-save.
     */
    void handleWeatherFaxImageCompleted(const QImage &image, const QString &reason);

    /**
     * @brief Handles completed SSTV images.
     */
    void handleSstvImageCompleted(const QImage &image, const QString &reason);

    /**
     * @brief Applies a WEFAX line-count preset to the UI.
     */
    void handleWeatherFaxLinePresetChanged(int index);

    /**
     * @brief Opens a folder picker for automatic WEFAX image saving.
     */
    void browseWeatherFaxOutputFolder();

    /**
     * @brief Updates the image zoom status label.
     */
    void handleFaxImageZoomChanged(int percent, bool fitMode);

    /**
     * @brief Handles mode changes and updates mode-specific UI.
     */
    void handleModeChanged(const QString &modeName);

    /**
     * @brief Requests a user-visible modem mode change.
     *
     * Purpose:
     * - Stop any active RX or TX safely.
     * - Apply the requested mode after the audio path is idle.
     * - Restart RX automatically when the request interrupted an active session.
     */
    void requestModeChange(const QString &modeName);

    /**
     * @brief Routes one audio block to the active modem decoder.
     */
    void handleRxAudioBlock(const AudioBlock &block);

    /**
     * @brief Applies a narrow marker-relative AFC nudge for text modes.
     */

    /**
     * @brief Retunes RTTY markers from AFC without clearing the text decoder.
     */
    void retuneRttyFromAfc(int markHz, int spaceHz);

    /**
     * @brief Updates the waterfall markers using the selected modem metadata.
     */
    void updateWaterfallMarkers();

    /**
     * @brief Applies a waterfall click as a direct marker/tone tuning request.
     */
    void handleWaterfallFrequencyClicked(double frequencyHz, Qt::MouseButton button);

    /**
     * @brief Applies the CW left+right mouse chord as the dedicated TX tone.
     */
    void handleWaterfallFrequencyChordClicked(double frequencyHz);

    /**
     * @brief Applies MeteoFax UI parameters to the decoder and settings file.
     */
    void applyWeatherFaxSettings();

    /**
     * @brief Applies SSTV UI parameters to the decoder and settings file.
     */
    void applySstvSettings();

    /**
     * @brief Applies RTTY UI parameters to the decoder and settings file.
     */
    void applyRttySettings();

    /**
     * @brief Renders RTTY callouts and the live vertical text stream in the waterfall.
     */
    void updateRttyWaterfallOverlays();

    /**
     * @brief Clears the received RTTY text buffer.
     */
    void clearRttyRxText();

    /**
     * @brief Clears the RTTY TX text editor.
     */
    void clearRttyTxText();

    /**
     * @brief Loads RTTY TX text from a plain-text file.
     */
    void loadRttyTxTextFile();

    /**
     * @brief Handles received RTTY decoded text.
     */
    void handleRttyTextUpdated(const QString &text);

    /**
     * @brief Applies an RTTY preset to baud/shift/tone controls.
     */
    void handleRttyPresetChanged(int index);

    /**
     * @brief Applies BPSK UI parameters to the decoder and settings file.
     */
    void applyBpsk31Settings();

    /**
     * @brief Applies MFSK UI parameters to the decoder and settings file.
     */
    void applyMfskSettings();

    /**
     * @brief Applies CW Morse UI parameters to the decoder and settings file.
     */
    void applyCwSettings();

    /**
     * @brief Applies Feld Hell UI parameters to the decoder and settings file.
     */
    void applyHellSettings();

    /**
     * @brief Returns the current Feld Hell paper vertical scale.
     */
    int hellPaperScale() const;

    /**
     * @brief Displays the Feld Hell paper/preview image with the active scale.
     */
    void updateHellRasterDisplay(const QImage &image);

    /**
     * @brief Clears the received BPSK text buffer.
     */
    void clearBpsk31RxText();

    /**
     * @brief Clears the received MFSK text buffer.
     */
    void clearMfskRxText();

    /**
     * @brief Clears only the RX A CW terminal and acquisition state.
     */
    void clearCwRxAText();

    /**
     * @brief Clears only the RX B CW terminal and acquisition state.
     */
    void clearCwRxBText();

    /**
     * @brief Clears the CW Morse TX text editor.
     */
    void clearCwTxText();

    /**
     * @brief Loads CW Morse TX text from a plain-text file.
     */
    void loadCwTxTextFile();

    /**
     * @brief Clears the Feld Hell TX text editor.
     */
    void clearHellTxText();

    /**
     * @brief Loads Feld Hell TX text from a plain-text file.
     */
    void loadHellTxTextFile();

    /**
     * @brief Clears the BPSK TX text editor.
     */
    void clearBpsk31TxText();

    /**
     * @brief Loads BPSK TX text from a plain-text file.
     */
    void loadBpsk31TxTextFile();

    /**
     * @brief Handles received BPSK decoded text.
     */
    void handleBpsk31TextUpdated(const QString &text);

    /**
     * @brief Clears the MFSK TX text editor.
     */
    void clearMfskTxText();

    /**
     * @brief Loads MFSK TX text from a plain-text file.
     */
    void loadMfskTxTextFile();

    /**
     * @brief Handles received MFSK decoded text.
     */
    void handleMfskTextUpdated(const QString &text);

    /**
     * @brief Handles received CW Morse decoded text.
     */

    /**
     * @brief Disables the secondary CW RX marker/decoder.
     */
    void disableCwSecondaryRx();

    /**
     * @brief Sends the pending Feld Hell input line.
     */
    void sendHellTxText();

    /**
     * @brief Opens and analyzes a WEFAX WAV test file.
     */
    void openWeatherFaxWavFile();

    /**
     * @brief Opens and analyzes an FT4/FT8 WAV test file through the isolated FT decoder worker.
     */
    void openFtWavFile();


    /**
     * @brief Forces live MeteoFax reception to start without waiting for APT start/phasing.
     */
    void forceWeatherFaxManualRx();

    /**
     * @brief Clears the current MeteoFax image.
     */
    void resetWeatherFaxImage();

    /**
     * @brief Saves the current MeteoFax image as PNG.
     */
    void saveWeatherFaxImage();

    /**
     * @brief Opens and analyzes an SSTV WAV test file.
     */
    void openSstvWavFile();

    /**
     * @brief Forces live SSTV reception to start in manual/free-running mode.
     */
    void forceSstvManualRx();

    /**
     * @brief Clears the current SSTV image.
     */
    void resetSstvImage();

    /**
     * @brief Saves the current SSTV image as PNG.
     */
    void saveSstvImage();

    /**
     * @brief Opens the ADIF logbook browser/editor window.
     */
    void showLogbookDialog();
    QJsonObject qlogAppearance() const;

    /**
     * @brief Opens the unified WSJT-X-style application settings dialog.
     */
    void showAppSettingsDialog();

    /**
     * @brief Opens the unified settings dialog on a specific page.
     */
    void showAppSettingsDialogPage(AppSettingsDialog::InitialPage page);

    void pointCatRotatorToDirectTarget(const QString &query);

    /**
     * @brief Opens the SSTV image editor dialog.
     */
    void openSstvImageEditor();

    /**
     * @brief Rebuilds the prepared SSTV TX card preview from the base image and side-panel QSO fields.
     */
    void updateSstvTxPreparedImage();

    /**
     * @brief Updates read-only UTC fields in all QSO forms.
     */
    void updateQsoUtcFields();

    /**
     * @brief Sends the pending RTTY input line.
     */
    void sendRttyTxText();

    /**
     * @brief Sends the pending BPSK31 input line.
     */
    void sendBpsk31TxText();

    /**
     * @brief Sends the pending MFSK input line.
     */
    void sendMfskTxText();

    /**
     * @brief Sends the pending CW Morse input line.
     */
    void sendCwTxText();

    /**
     * @brief Applies FT8 shell UI values to settings and waterfall markers.
     */
    void applyFt8Settings();

    /**
     * @brief Applies MSK144 RX/TX controls and updates scheduler/waterfall state.
     */
    void applyMsk144Settings();
    void refreshMsk144StandardMessages();
    void startMsk144RxShell();
    void startMsk144TxShell();
    void stopMsk144Shell();
    void handleMsk144DecodeReady(const Msk144Decode &decode);
    void handleMsk144Ping(double frequencyHz, int snrDb, double tSeconds);
    void clearMsk144RxTable();
    void updateMsk144SequencerFromDecode(const QString &message, int snrDb);

    /**
     * @brief Applies radio-telescope UI values and updates the marker pair/heatmap status.
     */
    void applyRadioTelescopeSettings();
    void setupRadioTelescopePage();
    void loadRadioTelescopeSettings();
    void saveRadioTelescopeSettings();
    void clearRadioTelescopeHeatmap();
    void startRadioTelescopeScan();
    void stopRadioTelescopeScan(bool automatic = false);
    void advanceRadioTelescopeScan();
    void updateRadioTelescopeHeatmapWidget();
    bool radioTelescopeRotatorReadyForScan(QString *reason = nullptr) const;
    bool radioTelescopeTileWithinRotatorLimits(double azimuthDeg, double elevationDeg, bool useElevation) const;
    void exportRadioTelescopeCsv();
    void pointRadioTelescopeMaxNoise();
    bool continueRadioTelescopePeakRefinement();
    bool radioTelescopeTileMeasuredNear(double azimuthDeg, double elevationDeg, double toleranceDeg = 0.35) const;
    void syncRadioTelescopeBeamFromActiveRotator();
    void handleRadioTelescopeRotatorPosition(double azimuthDeg, double elevationDeg);
    double measureRadioTelescopeBandPower(const AudioBlock &block) const;

    /**
     * @brief Applies Q65 RX/TX controls and updates scheduler/waterfall state.
     */
    void applyQ65Settings();
    void refreshQ65StandardMessages();
    void startQ65RxShell();
    void startQ65TxShell();
    void stopQ65Shell();
    void handleQ65DecodeReady(const Q65Decode &decode);
    void clearQ65RxTable();
    void updateQ65SequencerFromDecode(const QString &message, int snrDb);
    Q65Mode::Submode currentQ65Submode() const;

    /**
     * @brief Arms/cancels the single UTC-period TX scheduler shared by MSK144
     * and Q65. RX remains active until the selected first/second period starts.
     */
    void scheduleNativeWeakSignalPeriodTx();
    void cancelNativeWeakSignalPeriodTx(const QString &reason = QString());
    void handleNativeWeakSignalPeriodTxDue();
    int nativeTxPrearmLeadMs() const;

    QString ft8TxFrequencyStrategyKey() const;
    int chooseFt8AutoFreeTxFrequency(int wantedHz = 0, QString *reason = nullptr) const;
    int resolveFt8TxFrequencyForStrategy(int correspondentHz, QString *reason = nullptr) const;
    void applyFt8RuntimeFrequencySelection(int rxHz, const QString &source, bool updateTx = true);
    void rememberFt8AudioActivity(const Ft8RxDecoder::Decode &decode, const QString &callHint = QString());
    void pruneFt8AudioActivity();

    /**
     * @brief Refreshes FT8 standard message preview from current calls/grid fields.
     */
    void refreshFt8StandardMessages();

    /**
     * @brief Updates the FT4/FT8 UTC slot status label from the scheduler clock.
     */
    void updateFt8SlotStatus();

    /**
     * @brief Shows the FT UTC clock only while an FT4/FT8 mode is selected.
     */
    void updateFtUtcClockVisibility(const QString &modeName = QString());

    void handleFtSlotUpdated(const QString &modeLabel,
                             int slotMs,
                             int cycleMs,
                             bool firstPeriodNow,
                             bool txWindow,
                             int cyclePosMs,
                             int slotElapsedMs,
                             int remainMs,
                             qint64 nowUtcMs);
    void handleFtScheduledPttPrearmDue(const QString &token,
                                        qint64 slotBoundaryUtcMs,
                                        int audioTargetDelayMs,
                                        int pttLeadMs,
                                        qint64 nowUtcMs);
    void handleFtScheduledTxDue(const QString &token,
                                qint64 slotBoundaryUtcMs,
                                int audioTargetDelayMs,
                                int pttLeadMs,
                                qint64 nowUtcMs);
    void handleFtSchedulerPendingChanged(bool pending, qint64 slotBoundaryUtcMs);

    /**
     * @brief Copies a decoded FT8 callsign/grid from the selected RX row into the QSO fields.
     */
    void handleFt8DecodeDoubleClicked(QTableWidgetItem *item);
    void handleFt8QsoHistoryDoubleClicked(QTableWidgetItem *item);

    /**
     * @brief Clears the visible FT4/FT8 decode table and transient waterfall callouts.
     */
    void clearFt8DecodeList();

    /**
     * @brief Starts the FT8 live receiver/decoder.
     */
    void startFt8RxShell();

    /**
     * @brief Appends one decoded FT8 message to the RX table.
     */
    void handleFt8DecodeBatchStarted(qint64 slotStartUtcMs, const QString &phase);
    void handleFt8DecodeReady(const Ft8RxDecoder::Decode &decode);
    void handleFt8DecodeBatchFinished(qint64 slotStartUtcMs, const QString &phase);

    /**
     * @brief Shows profiling data for the latest background FT8 slot decode.
     */
    void handleFt8DecodePerformance(const Ft8RxDecoder::PerfStats &stats);
    void handleFtOfflineAnalysisFinished(const QString &filePath, bool ok, int decodeCount, const QString &message);
    void handleFt8NtpStatus(bool synced, const QString &statusText);
    void handleFt8NtpOffset(double offsetMs);

    /**
     * @brief Refreshes the FT8 decode performance label after language changes.
     */
    void updateFt8DecodePerformanceUi();

    /**
     * @brief Updates transient FT8 CQ/reply callouts drawn over the waterfall.
     */
    void updateFt8WaterfallOverlays();

    /**
     * @brief Adds a CQ or direct-reply callout from one decoded FT8 message.
     */
    void addFt8WaterfallOverlayForDecode(const Ft8RxDecoder::Decode &decode, bool blacklistedDecode = false);

    /**
     * @brief Feeds one received FT8 decode into the QSO auto-sequencer.
     */
    void processFt8SequencerDecode(const Ft8RxDecoder::Decode &decode);
    void queueFt8SequencerDecode(const Ft8RxDecoder::Decode &decode);
    int selectBestFt8SequencerDecode(const QVector<Ft8RxDecoder::Decode> &decodes) const;
    // Passive caller queue: direct callers are remembered while another QSO is
    // active, but the existing linear sequencer remains the sole owner of TX.
    void considerFt8CallerForQueue(const Ft8RxDecoder::Decode &decode, bool blacklistedDecode);
    int nextFreshFtCaller(qint64 now) const;
    void pauseFtForBandChange();
    void stopAndRequeueFtTarget();
    bool activateNextFt8QueuedCaller();
    void removeFt8QueuedCaller(const QString &call);
    void clearFt8CallerQueue(const QString &reason = QString());
    void updateFt8SessionQueueUi();
    void showFt8CallerQueue();
    void refreshFt8CallerQueueUi();
    bool addFtDecodeToCqWorkList(QTableWidgetItem *item, bool cqOnly);
    void addSelectedFtCqsToWorkList();
    void showFtCqWorkList();
    void refreshFtCqWorkListUi();
    void processFtCqWorkList();

    /**
     * @brief Starts a supervised WSJT-Z-style full-auto answer to a decoded CQ when enabled.
     */
    bool tryStartFt8FullAutoQso(const Ft8RxDecoder::Decode &decode, const QVariantMap &logbookStatus);


    /**
     * @brief Gates WSJT-Z-style unattended helpers behind the explicit Evil Mode unlock.
     */
    void handleFt8EvilModeToggled(bool enabled);

    /**
     * @brief Shows/hides Auto CQ and Auto QSO controls according to Evil Mode state.
     */
    void updateFt8EvilModeVisibility();

    /**
     * @brief Starts/stops WSJT-Z-style Auto CQ when the gated checkbox is toggled.
     */
    void handleFt8AutoCqToggled(bool enabled);

    /**
     * @brief Enables/disables supervised WSJT-Z-style Auto QSO CQ answering for FT4/FT8.
     */
    void handleFt8FullAutoQsoToggled(bool enabled);
    void traceFtAutomation(const QString &action, const QString &reason,
                           QJsonObject details = {}, bool coalesce = false);
    QString ftAutomationWaitReason() const;

    /**
     * @brief Selects the opposite transmit period from the decoded station slot.
     */
    void selectFt8OppositePeriodFromDecode(const Ft8RxDecoder::Decode &decode);

    /**
     * @brief Updates the visible FT8 sequencer status label.
     */
    void updateFt8SequencerUi();

    /**
     * @brief Moves the FT standard-message arrow to the row currently armed by the sequencer.
     */
    void setFt8ActiveTxRow(int row, bool clearWhenIdle = false);

    /**
     * @brief Updates the large FT4/FT8 TX banner with the exact armed/on-air message.
     */
    void updateFt8TxBannerUi();

    /**
     * @brief Updates the FT8 SNR/signal-report display from the latest or selected decode.
     */
    void updateFt8SignalReportUi();

    /**
     * @brief Starts or restarts repeated CQ calling with the configured timeout.
     */
    void startFt8CqRepeat();
    void handleFt8CqRepeatCountChanged(int count);

    /**
     * @brief Stops the FT8 automatic sequencer and CQ repeat state.
     */
    void stopFt8Sequencer(const QString &reason = QString());

    /**
     * @brief Schedules one FT8 message for the next selected TX period.
     */
    void scheduleFt8SequencerMessage(const QString &message,
                                     const QString &tag,
                                     bool allowManualLatePartial = false);

    /**
     * @brief Handles state transitions after a locally generated FT8 slot finished.
     */
    void handleFt8TxCompleted();

    /**
     * @brief Completes an FT8 QSO, optionally logs it, and resumes CQ if requested.
     */
    void completeFt8Qso(const QString &reason);

    /**
     * @brief Saves the current FT8 QSO to the ADIF logbook without modal prompts.
     */
    void autoLogFt8Qso(const QString &reason);

    /**
     * @brief Selects one standard FT8 TX row and returns its generated text.
     */
    QString selectFt8TxRow(int row);

    /**
     * @brief Schedules/sends the selected FT8 standard message using the MSHV-derived TX path.
     */
    void startFt8TxShell();

    /**
     * @brief Stops live FT8 RX, pending FT8 TX, or active FT8 TX.
     */
    void stopFt8Shell();

    /**
     * @brief Starts a finite FT8 tune tone at the TX marker.
     */
    void tuneFt8Shell();

    /**
     * @brief Starts the pending FT8 transmission when the selected UTC slot opens.
     */
    void beginScheduledFt8Transmit();

    /**
     * @brief Minimal low-latency FT TX path used by the UTC scheduler.
     */
    void prearmFtPreparedSlotTransmit();
    void deferPendingFtTx(const QString &reason);
    qint64 pendingFt8AudioStartDeadlineUtcMs() const;

    /**
     * @brief Starts the already pre-armed FT audio worker at the scheduled waveform time.
     */
    void startFtPreparedSlotTransmit();

    /**
     * @brief Shows application information.
     */
    void showAboutMadModem();

    /**
     * @brief Opens the built-in MM help browser.
     */
    void showOnlineHelp();

    /**
     * @brief Enters Qt What's This context-help mode.
     */
    void enterWhatsThisMode();

    /**
     * @brief Opens the daily band/frequency scheduler editor.
     */
    void showBandSchedulerDialog();

    /**
     * @brief Periodically checks whether a scheduled QSY is due.
     */
    void handleBandSchedulerTick();

private:
    struct QsoFormWidgets
    {
        QWidget *container = nullptr;
        QLineEdit *callsign = nullptr;
        QLineEdit *rstSent = nullptr;
        QLineEdit *rstReceived = nullptr;
        QLineEdit *band = nullptr;
        QLineEdit *mode = nullptr;
        QLineEdit *grid = nullptr;
        QLineEdit *utc = nullptr;
        QPushButton *addButton = nullptr;
    };


    /**
     * @brief Returns true when Evil Auto QSO is unlocked, idle and allowed to answer a CQ.
     */
    bool canStartFt8FullAutoQsoNow() const;
    bool canCollectFt8FullAutoCqs() const;
    void observeFt8AutoCqActivity(const Ft8RxDecoder::Decode &decode);

    /**
     * @brief Builds the worked-needed priority record for one decoded CQ.
     */
    Ft8FullAutoCqCandidate buildFt8FullAutoCqCandidate(const Ft8RxDecoder::Decode &decode, const QVariantMap &logbookStatus) const;

    /**
     * @brief Collects a decoded CQ in the persistent, bounded Auto QSO priority queue.
     */
    bool queueFt8FullAutoCqCandidate(const Ft8RxDecoder::Decode &decode, const QVariantMap &logbookStatus);

    /**
     * @brief Selects and starts the best buffered Auto QSO CQ candidate.
     */
    void processFt8FullAutoCqCandidates();

    /**
     * @brief Computes the earliest safe retry-arm time after an FT TX slot.
     *
     * A retry must not stop the receiver before the just-started opposite RX
     * slot has reached the WSJT-X-style decode gate.
     */

    /**
     * @brief Selects the next sequencer message without arming the UTC TX scheduler yet.
     *
     * This is the important FT separation between the QSO state machine and
     * the radio/audio TX path: the sequencer may know the next retry/message
     * while the receiver must still keep collecting and decoding the current
     * opposite slot.  Actual PTT/audio arming remains deferred until the guard
     * time has expired.
     */

    /**
     * @brief Starts the actual FT QSO after priority selection has chosen a candidate.
     */
    bool startFt8FullAutoQsoFromCandidate(const Ft8FullAutoCqCandidate &candidate, bool fromCqWorkList = false);

    void setupBandSchedulerTab();
    void updateBandSchedulerTabForMode(const QString &modeName);
    void updateDspTabForMode(const QString &modeName);
    QWidget *createDspConditionerControls(const QString &modeKey, QWidget *parent);
    QString dspModeKeyForModeName(const QString &modeName) const;
    bool dspNoiseReductionEnabledForModeKey(const QString &modeKey) const;
    bool dspAgcEnabledForModeKey(const QString &modeKey) const;
    void setDspNoiseReductionEnabledForModeKey(const QString &modeKey, bool enabled);
    void setDspAgcEnabledForModeKey(const QString &modeKey, bool enabled);

    QString schedulerModeGroup(const QString &modeName) const;
    QString activeSchedulerModeGroup() const;
    bool isBandSchedulerEnabledForMode(const QString &modeName) const;
    void setBandSchedulerEnabledForMode(const QString &modeName, bool enabled);
    QList<ScheduledQsyEntry> schedulerEntries() const;
    bool shouldRunScheduledQsyForMode(const QString &modeName) const;
    bool canApplyScheduledQsyNow() const;
    void requestScheduledQsy(const ScheduledQsyEntry &entry, const QString &reason);
    void applyScheduledQsy(const ScheduledQsyEntry &entry);
    QString scheduledQsyDescription(const ScheduledQsyEntry &entry) const;

    /**
     * @brief Initializes static UI state.
     */
    void setupUiState();

    /**
     * @brief Creates custom runtime widgets inside Designer placeholders.
     */
    void setupCustomWidgets();

    /**
     * @brief Applies delayed tooltips and dense side-panel sizing.
     */
    void setupHelpTooltips();

    /**
     * @brief Connects audio, DSP, waterfall, and decoder signals.
     */
    void setupProcessingConnections();

    /**
     * @brief Connects UI actions and mode-specific controls.
     */
    void setupUiConnections();

    /**
     * @brief Populates standard WEFAX image line-count presets.
     */
    void populateWeatherFaxLinePresets();

    /**
     * @brief Loads current WeatherFax settings into UI controls.
     */
    void loadWeatherFaxSettingsToUi();

    /**
     * @brief Loads current SSTV settings into UI controls.
     */
    void loadSstvSettingsToUi();

    /**
     * @brief Loads current RTTY settings into runtime-created UI controls.
     */
    void loadRttySettingsToUi();

    /**
     * @brief Loads current BPSK settings into runtime-created UI controls.
     */
    void loadBpsk31SettingsToUi();

    /**
     * @brief Loads current MFSK settings into runtime-created UI controls.
     */
    void loadMfskSettingsToUi();

    /**
     * @brief Loads current CW Morse settings into runtime-created UI controls.
     */
    void loadCwSettingsToUi();

    /**
     * @brief Loads current Feld Hell settings into runtime-created UI controls.
     */
    void loadHellSettingsToUi();

    /**
     * @brief Creates runtime RTTY controls inside the mode stack.
     */
    void setupRttyPage();

    /**
     * @brief Creates runtime BPSK31 controls inside the mode stack.
     */
    void setupBpsk31Page();

    /**
     * @brief Creates runtime MFSK controls inside the mode stack.
     */
    void setupMfskPage();

    /**
     * @brief Creates runtime CW Morse controls inside the mode stack.
     */
    void setupCwPage();
    void configureCwTransmission();
    void updateCwTxMethodNotice();
    void startCwSerialTransmission(const QString& text);
    void finishCwSerialTransmission(bool natural, const QString& error);

    /**
     * @brief Creates runtime Feld Hell controls inside the mode stack.
     */
    void setupHellPage();

    /**
     * @brief Creates the MSK144 meteor-scatter UI shell and controls.
     */
    void setupMsk144Page();

    /**
     * @brief Creates the Q65 weak-signal UI shell and controls.
     */
    void setupQ65Page();

    /**
     * @brief Creates the FT8 UI shell and side-panel settings.
     */
    void setupFt8Page();

    /**
     * @brief Loads current FT8 shell settings into runtime-created controls.
     */
    void loadFt8SettingsToUi();

    /**
     * @brief Returns the selected FT8 TX table message, falling back to Tx 1.
     */
    QString selectedFt8TxMessage() const;

    /**
     * @brief Calculates milliseconds until the next selected FT8 TX period boundary.
     */
    int millisecondsToNextFt8TxPeriod() const;

    /**
     * @brief Returns the UTC epoch ms of the selected FT4/FT8 TX slot boundary.
     *
     * This is used by the FT TX scheduler to align the generated waveform to
     * the UTC slot in the same spirit as WSJT-X: if the audio engine starts
     * late, the beginning of the waveform is skipped rather than delaying the
     * whole over-the-air frame.
     */
    qint64 selectedFt8TxSlotBoundaryUtcMs(bool allowManualLatePartial = false) const;

    /**
     * @brief Updates FT8 table/status after a local transmission has been requested.
     */
    void appendFt8LocalTxRow(const QString &message, int frequencyHz, const QString &tag);
    void appendFt8QsoHistoryRow(const QString &utc,
                                const QString &direction,
                                const QString &dbOrTag,
                                const QString &dt,
                                int frequencyHz,
                                const QString &message,
                                const QColor &background,
                                const QColor &foreground = QColor(Qt::black));
    void scheduleFt8RetryIfNeeded();
    void finishFt8ResponseWait(quint64 retryGeneration, qint64 replySlotUtcMs);
    void refreshQrzStationPanel();

    /**
     * @brief Creates the central text terminal pages used by RTTY/BPSK.
     */
    void setupTextTerminalPages();

    /**
     * @brief Builds one central text terminal page for a text modem.
     */
    QWidget *createTextTerminalPage(const QString &title,
                                    QPlainTextEdit **rxTerminal,
                                    QPlainTextEdit **txInput,
                                    QPushButton **clearRxButton,
                                    QPushButton **loadTextButton,
                                    QPushButton **clearInputButton,
                                    QPushButton **sendButton,
                                    QList<QPushButton *> *macroButtons,
                                    QsoFormWidgets **qsoForm);

    /**
     * @brief Builds the dedicated dual-receiver CW page with separate RX A/RX B terminals.
     */
    QWidget *createCwTerminalPage();

    /**
     * @brief Wraps a text/FT display page with a second QSO map tab.
     */
    QWidget *wrapTextDisplayPageWithMap(QWidget *mainPage,
                                        const QString &mainTabTitle,
                                        const QString &modeFilter,
                                        QsoMapWidget **mapOut = nullptr,
                                        QTabWidget **tabsOut = nullptr,
                                        QWidget **mapPageOut = nullptr);
    void setSstvQsoMapVisible(bool visible);

    /**
     * @brief Refreshes all QSO map widgets from the current ADIF logbook.
     */
    void refreshQsoMaps();
    void recordHeardStationForMaps(const QString &callsign,
                                   const QString &grid,
                                   const QString &mode,
                                   const QString &band = QString(),
                                   const QString &comment = QString());

    /**
     * @brief Updates the FT map filter when FT4/FT8 selection changes.
     */
    void updateFtQsoMapModeFilter();

    /**
     * @brief Creates the QSO log-entry strip shown under text-mode RX areas.
     */
    QWidget *createQsoFormPanel(QWidget *parent, const QString &modeLabel, QsoFormWidgets **qsoForm);
    void placeQsoFormInModePanel(QVBoxLayout *layout, QsoFormWidgets *form);

    /**
     * @brief Returns the QSO form belonging to the current active text mode.
     */
    QsoFormWidgets *activeQsoForm() const;

    /**
     * @brief Returns the QSO form associated with a specific RX terminal.
     */
    QsoFormWidgets *qsoFormForTerminal(QPlainTextEdit *terminal) const;

    /**
     * @brief Updates a QSO form with current mode/default values.
     */
    void populateQsoFormDefaults(QsoFormWidgets *form, const QString &modeName);

    /**
     * @brief Writes a QSO form to the ADIF logbook.
     */
    bool addQsoToLogFromForm(QsoFormWidgets *form);

    /**
     * @brief Best-effort WSJT-X/JTDX UDP notification after a QSO is saved locally.
     */
    void broadcastLoggedQsoUdp(const LogbookEntry &entry);

    /**
     * @brief Installs right-click helpers on one RX text terminal.
     */
    void installRxTextContextMenu(QPlainTextEdit *terminal);

    /**
     * @brief Sends selected RX text to a selected QSO form field.
     */
    void sendSelectedRxTextToQsoField(QPlainTextEdit *terminal, const QString &fieldName);

    /**
     * @brief Highlights callsigns in one RX terminal using logbook duplicate state.
     */
    /** Requests background text parsing/highlighting for one terminal snapshot. */
    void highlightCallsignsInTerminal(QPlainTextEdit *terminal, bool recentOnly = false);

    /** Coalesces high-frequency character updates before queueing a background analysis. */
    void scheduleTerminalHighlight(QPlainTextEdit *terminal);

    QString textAssistConsumerId(QPlainTextEdit *terminal) const;
    QPlainTextEdit *textAssistTerminal(const QString &consumerId) const;
    QString textAssistMode(QPlainTextEdit *terminal) const;
    bool textAssistContestEnabled(QPlainTextEdit *terminal) const;
    void handleTextAssistAnalysisReady(quint64 requestId,
                                       const QString &consumerId,
                                       const QVariantList &annotations,
                                       const QVariantMap &contestCandidate,
                                       const QVariantList &heardStations);
    void handleLogbookLookupReady(quint64 requestId,
                                  const QString &consumerId,
                                  const QStringList &workedCalls);
    void applyTextAssistResult(quint64 requestId, const QStringList &workedCalls);
    void applyTextAssistContestCandidate(const QVariantMap &candidate);

    // FT worked/needed metadata is resolved asynchronously by LogbookIndexWorker.
    QVariantMap makeFtLogbookQuery(const QString &call,
                                   const QString &band,
                                   const QString &mode,
                                   const QString &dxcc = QString(),
                                   const QString &grid = QString(),
                                   int recentHours = 0,
                                   int recentBandModeMinutes = 0) const;
    QVariantMap cachedFtLogbookStatus(const QVariantMap &query) const;
    void queueFtLogbookQueries(const QVariantList &queries);
    void queueFtLogbookQueriesForDecode(const Ft8RxDecoder::Decode &decode, bool retryAutoQso);
    void handleFtLogbookLookupReady(quint64 requestId,
                                    const QString &consumerId,
                                    const QVariantList &results);
    void invalidateFtLogbookCache();
    void finishAutoLogFt8Qso(const LogbookEntry &entry,
                             const QString &reason,
                             const QVariantMap &logbookStatus);

    void queueLogbookIndexRebuild();
    void queueLogbookIndexAdd(const LogbookEntry &entry);
    void queueContestIndexRebuild();
    LogbookIndexWorker::ContestConfig currentLogbookContestConfig() const;

    // Data-driven contest mode shared by RTTY and CW. Contest-specific exchange,
    // macros and scoring stay in external runtime files (rtty_rules / cw_rules).
    QString rttyContestRulesPath() const;
    QString cwContestRulesPath() const;
    bool loadRttyContestRules(bool userRequested = false);
    bool loadCwContestRules(bool userRequested = false);
    bool contestContextIsCw() const;
    QString contestSettingsRoot() const;
    QString contestAdifRuleKey() const;
    QString contestAdifSessionKey() const;
    QString contestFieldAdifKey(const QString &direction, const QString &fieldId) const;
    QString contestModeForLog() const;
    QsoFormWidgets *contestQsoForm() const;
    RttyContestRules *activeContestRules();
    const RttyContestRules *activeContestRules() const;
    void populateActiveContestProfiles();
    void syncContestQsoMirrorFromActiveForm();
    const RttyContestProfile *currentRttyContestProfile() const;
    void refreshRttyContestUi();
    void updateRttyContestTabVisibility(const QString &modeName);
    void rebuildRttyContestFieldEditors();
    void updateRttyContestBandFromCat();
    void refreshRttyContestScore();
    void ensureRttyContestSession(bool forceNew = false);
    int nextRttyContestSerialFromLog(const RttyContestProfile &profile) const;
    QString rttyContestFieldValue(const RttyContestFieldRule &field, bool sent) const;
    QString rttyContestExchange(bool sent) const;
    QString expandRttyContestTemplate(const QString &source) const;
    bool fillRttyContestFieldFromClick(QPlainTextEdit *terminal, int clickPos, const QString &text);
    bool rttyContestConditionMatches(const QJsonObject &condition,
                                     const LogbookEntry *entry = nullptr,
                                     const QString &dxCall = QString()) const;
    void refreshFt8DecodeWorkedHighlights();
    bool isFtCallBlacklisted(const QString &call) const;
    bool isFtCallWatched(const QString &call) const;

    /**
     * @brief Re-highlights all RX text terminals after logbook changes.
     */
    void refreshLogbookHighlights(bool recentOnly = false);

    /**
     * @brief Extracts a plausible ham-radio callsign from arbitrary selected text.
     */
    QString extractCallsignFromText(const QString &text) const;

    /**
     * @brief Returns the current mode name formatted for ADIF.
     */
    QString currentAdifMode() const;

    /**
     * @brief Switches the main central display between image and text-terminal pages.
     */
    void updateCentralDisplayForMode(const QString &modeName);

    /**
     * @brief Creates the modem-selection menu and keeps it synchronized with the hidden mode combo.
     */
    void setupModeMenu();

    /**
     * @brief Returns the short user-facing label for a modem mode.
     */
    QString shortModeLabel(const QString &modeName) const;

    /**
     * @brief Completes a pending automatic mode change after RX/TX has stopped.
     */
    void finishPendingModeChange();

    /**
     * @brief Populates standard RTTY presets.
     */
    void populateRttyPresets();

    /**
     * @brief Applies persistent settings to decoder/runtime state.
     */
    void applyPersistentSettingsToRuntime(const AppSettings *previousSettings = nullptr);
    void applyDecodeTableVisualSettings();
    void applyDecodeTableVisualSettings(QTableWidget *table);

    QString rigModeReadbackText(bool &mismatch) const;
    void updateRigControlStatusUi();
    void setupCatRotatorModule();
    void setupCatRotatorSideTab();
    void applyCatRotatorSettings();
    void updateCatRotatorQsoTarget(const QString &reason = QString());
    void updateCatRotatorTextQsoTarget(const QString &reason = QString());
    void updateQsoSignalPeakTracking();
    void resetQsoSignalPeakTracking(const QString &reason = QString(), bool clearCorrection = false);
    void pauseQsoSignalPeakForTransmit();
    void resumeQsoSignalPeakAfterTransmit();
    bool qsoSignalPeakMetricBand(int *lowHz, int *highHz) const;
    void configureQsoSignalPeakMetric(bool enabled);
    int qsoSignalPeakAudioCenterHz() const;
    mm::CatRotatorController::Config catRotatorConfigFromSettings() const;
    void handleRigFrequencyChanged(double frequencyHz);
    void handleRigStatusChanged(const QString &status);
    QString bandFromFrequencyHz(double frequencyHz) const;
    double ftStandardFrequencyHz(const QString &modeName, const QString &band) const;
    QString ftBandFromFrequencyHz(double frequencyHz) const;
    bool isFtFrequencyOnStandardSlot(double frequencyHz, const QString &modeName, const QString &band) const;
    void updateFtBandFrequencyUi();
    void qsyRigToSelectedFtBand();
    void applyLoggingStation(LogbookEntry &entry) const;
    QString stationCallsign() const;
    QString stationLocator() const;
    bool stationIdentityReady(QString *reason = nullptr) const;
    bool ensureStationIdentityForTx(const QString &modeLabel);
    void showTxBlockedWarning(const QString &modeLabel,
                              const QString &reason,
                              AppSettingsDialog::InitialPage settingsPage,
                              const QString &openSettingsText = QString());
    QString formatRigFrequency(double frequencyHz) const;

    /**
     * @brief Saves persistent settings and logs failures.
     */
    void savePersistentSettings();

    /**
     * @brief Returns the default output directory for automatic WEFAX PNG files.
     */
    QString defaultWeatherFaxOutputFolder() const;

    /**
     * @brief Builds an automatic WeatherFAX PNG file name.
     */
    QString makeWeatherFaxAutoSaveFileName() const;

    /**
     * @brief Saves a WEFAX image to a specific PNG file.
     */
    bool saveWeatherFaxImageToFile(const QImage &image, const QString &fileName);

    /**
     * @brief Updates the line preset combo when manual values no longer match a preset.
     */
    void updateLinePresetSelectionFromCurrentValues();

    /**
     * @brief Builds the currently selected TX image modulator.
     */
    std::unique_ptr<TxModulator> buildCurrentTxModulator(const QString &textSnapshot = QString());

    /**
     * @brief Updates the displayed TX preview after image/mode changes.
     */
    void updateTxPreview();

    /**
     * @brief Applies enabled/disabled state to TX controls.
     */
    void updateTxControlState();

    /**
     * @brief Opens the configured RTS PTT line for image TX.
     */
    void keyPttForTx(std::function<void(bool)> completion);
    // IC8TEM Power and SWR window: meters while transmitting, tune power, SWR block.
    void installPowerSwrWindow();
    void installLocatorLookup();
    void installLotwUsers();
    void installLogReset();
    void refreshFtLotwFilter();
    bool ftRowHiddenByLotw(const QString &message) const;
    void showFtDecodeFilters();
    void updateFtDecodeRowVisibility(int row);
    FtDecodeFilter m_ftDecodeFilter;
    // IC8TEM: call the DX again when he is decoded after the TX stopped.
    void startSelectedFt8Tx(bool operatorRequested);
    void maybeRestartFt8TxForDx(const QString &senderCall, const Ft8RxDecoder::Decode &decode);
    QMenu *toolsMenu();
    bool txAllowedBySwr();
    void prepareFtTunePower(std::function<void(bool)> completion);
    void powerSwrTxStarted();
    void powerSwrTxEnded();
    void stopTxForPowerProtection(const QString &reason);

    /**
     * @brief Releases the RTS PTT line after image TX.
     */
    void unkeyPttAfterTx();

    /**
     * @brief Returns the active audio output backend name.
     */
    QString selectedAudioOutputName() const;
    bool requestAudioInputStart(const QString &deviceName, int sampleRate);
    void stopAudioInputBlocking();
    void requestAudioInputStop(std::function<void()> completion = {});

    /**
     * @brief Returns the active audio output display label.
     */
    QString selectedAudioOutputLabel() const;

    /**
     * @brief Selects one item in a combo by its backend itemData().
     */
    void selectComboByBackendName(QComboBox *combo, const QString &backendName);

    /**
     * @brief Appends a timestamped line to the log panel.
     */
    void appendLog(const QString &message);
    void showRuntimeLogDialog();
    void appendRuntimeLogLine(const QString &line);
    void invokeRigConfigureFromSettings();
    void invokeRigSetFrequency(double frequencyHz);

    QString ftSplitOperationKey() const;
    QString weakSignalSplitLabel(int logicalTxHz) const; // IC8TEM
    int ftEffectiveTxAudioFrequency(int logicalFrequencyHz, int *rfShiftHz = nullptr) const;
    void prepareFtSplitForTx(std::function<void(bool)> completion, int logicalTxHz = -1);
    void keyPttForTxWithSplit(bool split, int logicalTxHz, qint64 deadlineUtcMs,
                              std::function<void(bool)> completion);
    void restoreFtSplitAfterTx();

    /**
     * @brief Applies receiver running/stopped UI state.
     */
    void setReceiverRunning(bool running);

    /**
     * @brief Updates the compact Ready/RX/TX main-state button.
     */
    void updateMainStateButton();

    /**
     * @brief Safely leaves live RX before an offline WAV analysis pass.
     */
    bool prepareForOfflineAnalysis(const QString &label);

    /**
     * @brief Populates available audio input devices.
     */
    void populateAudioInputs();

    /**
     * @brief Populates available audio output devices.
     */
    void populateAudioOutputs();

    /**
     * @brief Populates available serial ports.
     */
    void populateSerialPorts();

    /**
     * @brief Returns the active audio input backend name.
     */
    QString selectedAudioInputName() const;

    /**
     * @brief Returns the active audio input display label.
     */
    QString selectedAudioInputLabel() const;

    /**
     * @brief Returns the active PTT serial port name.
     */
    QString selectedPttPort() const;

    /**
     * @brief Decodes a PCM/float WAV file directly through the RX DSP chain.
     */
    bool analyzeWeatherFaxWavFile(const QString &fileName);

    /**
     * @brief Decodes a PCM/float WAV file directly through the active SSTV path.
     */
    bool analyzeSstvWavFile(const QString &fileName);

    /**
     * @brief Applies the shared DSP conditioning profile for the active modem.
     */
    AudioBlock conditionAudioForActiveMode(const AudioBlock &block);
    AudioBlock conditionAudioForWaterfall(const AudioBlock &block);

    /**
     * @brief Refreshes text macro button labels after settings changes.
     */
    void refreshTextMacroButtons();

    /**
     * @brief Expands QSO text variables inside a macro/template.
     */
    QString expandTextTemplate(const QString &source) const;

    /**
     * @brief Appends local TX echo text into the current text terminal.
     */
    void appendTextTerminal(QPlainTextEdit *terminal, const QString &prefix, const QString &text);
    void appendCwDecoderText(const QString &channel, const QString &text, const QColor &color, bool *lineOpen);
    void recolorCwChannelPrefixes(QPlainTextEdit *terminal);
    void updateCwDualRxStatusLabel();

    /**
     * @brief Prepares the active text TX editor for progress highlighting.
     */
    void beginTextTxHighlight(QPlainTextEdit *editor);

    /**
     * @brief Resets all character formatting inside one text TX editor.
     */
    void resetTextTxHighlight(QPlainTextEdit *editor);

    /**
     * @brief Updates the green transmitted-character highlight from TX progress.
     */
    void updateTextTxHighlight(double progress, int characterPosition = -1);

    /**
     * @brief Clears the active text TX progress highlighter state.
     */
    void endTextTxHighlight();

    /**
     * @brief Appends decoded RX text as a continuous terminal stream.
     */
    void appendRxTextTerminal(QPlainTextEdit *terminal,
                              const QString &text,
                              bool requireLineBreakPair,
                              bool *pendingLineBreak);

    /**
     * @brief Starts text transmission in the active text mode.
     */
    bool startTextModeTx(const QString &text);

    /**
     * @brief Expands and transmits one stored standard text macro.
     */
    void sendTextMacro(int index);
    void editRttyMacros();
    void sendRttyQuickReply();

    /**
     * @brief Expands and transmits one RTTY contest macro from the active rtty_rules profile.
     */
    void sendRttyContestMacro(int index);

    /**
     * @brief Clears the worker-thread DSP engine safely.
     */
    void resetDspEngine();

    /**
     * @brief Sends selected WAV analysis blocks to the waterfall DSP engine.
     *
     * WAV decoding can run much faster than real time; the waterfall is only a
     * diagnostic display, so this path decimates display updates and never blocks
     * the decoder on FFT work.
     */
    void processDspAudioBlockForWav(const AudioBlock &block);

    /**
     * @brief Resets the local TX-side RTTY CRT trace state.
     */
    void resetRttyTxScopeState();

private:
    void setUiLanguageFromAction(QAction *action);
    void setupLanguageMenu();
    void loadUiLanguageSetting();
    void saveUiLanguageSetting() const;
    void loadUiTranslationFile(const QString &languageCode);
    void applyUiLanguage();
    void applyUiLanguageToObjectTree(QObject *root);
    void applyUiAppearanceSettings();
    void translateObjectTree(QObject *object);
    QString uiText(const QString &key, const QString &fallback) const;
    QString uiTextFromSource(const QString &prefix, const QString &source) const;
    QString localizedRuntimeText(const QString &prefix, const QString &message) const;
    void shutdownRuntime(const char *reason);
    void shutdownLog(const QString &message) const;
    void beginPendingRxAudioRecording();
    void updateRxAudioRecordingActions();

    Ui::MainWindow *ui = nullptr;

    AppSettings m_settings;
    AdifLogbook m_logbook{QString()};
    class AsyncLogbook *m_logbookStore = nullptr;
    class LogbookDialog *m_logbookDialog = nullptr;
    QSet<QsoFormWidgets *> m_pendingLogForms;
    QSet<QString> m_pendingFtLogKeys;
    bool m_closeAwaitingLogbook = false;
    QTimer m_qsoUtcTimer;
    bool m_shutdownInProgress = false;
    bool m_runtimeShutdownComplete = false;
    bool m_appSettingsDialogActive = false;
    QString m_uiLanguageCode = QStringLiteral("en");
    QHash<QString, QString> m_uiTranslations;
    QActionGroup *m_languageActionGroup = nullptr;
    QMenu *m_menuLanguage = nullptr;
    QAction *m_actionLogbook = nullptr;
    QAction *m_actionSstvEditor = nullptr;
    QAction *m_actionAppSettings = nullptr;
    QAction *m_actionStartRxRecording = nullptr;
    QAction *m_actionStopRxRecording = nullptr;
    QAction *m_actionHelpContents = nullptr;
    QAction *m_actionWhatsThisMode = nullptr;

    AudioEngine *m_audioEngine = nullptr;
    BoundedAudioDispatcher *m_rxUiAudioDispatcher = nullptr;
    QThread *m_audioThread = nullptr;
    RxAudioRecorder *m_rxAudioRecorder = nullptr;
    QThread *m_rxAudioRecorderThread = nullptr;
    QString m_pendingRxRecordingPath;
    bool m_rxAudioRecordingActive = false;
    TxAudioEngine *m_txAudioEngine = nullptr;
    CwSerialTransmitter *m_cwSerialTx = nullptr;
    bool m_cwSerialActive = false;
    bool m_cwKeyReleaseFailed = false;
    bool m_cwSerialFinishing = false;
    bool m_cwCatPortSuspended = false;
    quint64 m_cwSerialGeneration = 0;
    QLabel *m_lblCwTxMethodNotice = nullptr;
    QPushButton *m_btnCwTxSettings = nullptr;
    FtTxWorker *m_ftTxWorker = nullptr;
    QThread *m_ftTxThread = nullptr;
    bool m_ftTxWorkerRunning = false;
    quint64 m_ftTxActiveRequest = 0;
    DspEngine *m_dspEngine = nullptr;
    BoundedAudioDispatcher *m_dspAudioDispatcher = nullptr;
    QThread *m_dspThread = nullptr;
    WeatherFaxDecoder *m_weatherFaxDecoder = nullptr;
    SstvDecoder *m_sstvDecoder = nullptr;
    RttyDecoder *m_rttyDecoder = nullptr;
    RttyMultiDecoder *m_rttyMultiDecoder = nullptr;
    Bpsk31Decoder *m_bpsk31Decoder = nullptr;
    MfskDecoder *m_mfskDecoder = nullptr;
    CwDecoder *m_cwDecoder = nullptr;
    bool m_cwPrimaryLineOpen = false;
    bool m_cwSecondaryEnabled = false;
    bool m_cwSecondaryLineOpen = false;
    int m_cwSecondaryToneHz = 1400;
    double m_cwTrackedWpmA = 0.0;
    double m_cwTrackedWpmB = 0.0;
    HellschreiberDecoder *m_hellDecoder = nullptr;
    AudioContinuity m_rxContinuity;
    Ft8RxDecoder *m_ft8RxDecoder = nullptr;
    QThread *m_ft8RxThread = nullptr;
    NtpClient *m_ntpClient = nullptr;
    HamlibController *m_rigController = nullptr;
    PowerSwrWindow *m_powerSwr = nullptr;      // IC8TEM
    LocatorSources *m_locatorSources = nullptr; // IC8TEM
    LotwUsers *m_lotwUsers = nullptr;           // IC8TEM
    QAction *m_actionFtRestart = nullptr;       // IC8TEM TX restart option
    QHash<QString, int> m_ftRestartCounts;
    QMenu *m_toolsMenu = nullptr;              // IC8TEM
    bool m_powerSwrMetering = false;
    bool m_tunePowerPreparedForTx = false;
    QThread *m_rigThread = nullptr;
    bool m_rigCatConnected = false;
    QString m_rigStatusMirror;
    QString m_lastRigModeName;
    int m_lastRigFilterWidthHz = 0;
    int m_lastRigFilterSource = 0;
    QDialog *m_runtimeLogDialog = nullptr;
    QPlainTextEdit *m_runtimeLogText = nullptr;
    QPushButton *m_btnShowRuntimeLog = nullptr;
    QStringList m_runtimeLogBuffer;
    DspConditioner m_decoderConditioner;
    DspConditioner m_waterfallConditioner;
    int m_wavWaterfallDecimationCounter = 0;

    WaterfallWidget *m_waterfallWidget = nullptr;
    FaxImageWidget *m_faxImageWidget = nullptr;
    QStackedWidget *m_mainDisplayStack = nullptr;
    QWidget *m_imageDisplayPage = nullptr;
    QTabWidget *m_imageDisplayTabs = nullptr;
    QWidget *m_sstvMapPage = nullptr;
    QsoMapWidget *m_sstvQsoMapWidget = nullptr;
    QWidget *m_rttyDisplayPage = nullptr;
    QWidget *m_bpsk31DisplayPage = nullptr;
    QWidget *m_mfskDisplayPage = nullptr;
    QWidget *m_cwDisplayPage = nullptr;
    QTabWidget *m_cwDisplayTabs = nullptr;
    CwDiagnosticWidget *m_cwDiagnosticWidget = nullptr;
    QWidget *m_hellDisplayPage = nullptr;
    QWidget *m_ft8DisplayPage = nullptr;
    QLabel *m_lblHellRaster = nullptr;
    QScrollArea *m_scrollHellRaster = nullptr;

    QGroupBox *m_grpTxImage = nullptr;
    QLabel *m_lblTxImageName = nullptr;
    QLabel *m_lblTxMode = nullptr;
    QProgressBar *m_progressTx = nullptr;
    QPushButton *m_btnLoadTxImage = nullptr;
    QPushButton *m_btnStartImageTx = nullptr;
    QPushButton *m_btnStopImageTx = nullptr;
    QLabel *m_lblSstvTxPreview = nullptr;
    QLabel *m_lblSstvTxCall = nullptr;
    QLabel *m_lblSstvTxName = nullptr;
    QLabel *m_lblSstvTxQth = nullptr;
    QLabel *m_lblSstvTxInfo = nullptr;
    QLineEdit *m_editSstvTxCall = nullptr;
    QLineEdit *m_editSstvTxName = nullptr;
    QLineEdit *m_editSstvTxQth = nullptr;
    QLineEdit *m_editSstvTxReport = nullptr;
    QPushButton *m_btnSstvEditor = nullptr;
    QPushButton *m_btnFaxForceRx = nullptr;
    QPushButton *m_btnSstvForceRx = nullptr;
    QCheckBox *m_chkSstvAutoVis=nullptr;
    SstvImageArchive *m_sstvImageArchive=nullptr;
    QCheckBox *m_chkSstvAutoSave=nullptr;
    QLineEdit *m_editSstvOutputFolder=nullptr;
    QPushButton *m_btnSstvBrowseFolder=nullptr;
    QPushButton *m_btnSstvOpenFolder=nullptr;
    QLabel *m_lblSstvArchiveStatus=nullptr;
    int m_sstvArchiveStatus=0;
    QString m_sstvArchiveDetail;
    void refreshSstvArchiveStatus();
    void browseSstvOutputFolder();
    void openSstvOutputFolder();
    QToolButton *m_btnSstvAdjust=nullptr;
    QGroupBox *m_grpSstvAdjust=nullptr;
    QPushButton *m_btnSstvClearAdjust=nullptr;
    QLabel *m_lblSstvManualHelp=nullptr;
    QImage m_sstvTxBaseImage;
    QByteArray m_sstvEditorProject;

    QWidget *m_pageRttySettings = nullptr;
    QComboBox *m_cmbRttyPreset = nullptr;
    QDoubleSpinBox *m_spinRttyBaud = nullptr;
    QSpinBox *m_spinRttyShiftHz = nullptr;
    QSpinBox *m_spinRttyMarkHz = nullptr;
    QCheckBox *m_chkRttyReverse = nullptr;
    QCheckBox *m_chkRttyNarrowFilter = nullptr;
    QCheckBox *m_chkRttyAfc = nullptr;
    QSpinBox *m_spinRttyAfcRangeHz = nullptr;
    QCheckBox *m_chkRttyMultiDecode = nullptr;
    QComboBox *m_cmbRttySkimmerDisplay = nullptr;
    QCheckBox *m_chkRttyWaterfallTextOverlay = nullptr;
    QSpinBox *m_spinRttyMaxDecoders = nullptr;
    RttyScopeWidget *m_rttyScopeWidget = nullptr;
    QPlainTextEdit *m_txtRttyRx = nullptr;
    QPlainTextEdit *m_txtRttyTx = nullptr;
    QPlainTextEdit *m_txtRttyQuickReply = nullptr;
    QPushButton *m_btnRttyQuickReplySend = nullptr;
    QPushButton *m_btnRttyMacroEdit = nullptr;
    QString m_rttyTxOverrideText;
    QString m_pendingTextTxText;
    QString m_pendingTextTxMode;
    QString m_pendingRttyQuickReply;
    QPushButton *m_btnRttyClearRx = nullptr;
    QPushButton *m_btnRttyLoadTxText = nullptr;
    QPushButton *m_btnRttyClearTx = nullptr;
    QPushButton *m_btnRttySend = nullptr;
    QList<QPushButton *> m_rttyMacroButtons;
    QsoFormWidgets *m_rttyQsoForm = nullptr;

    // Shared RTTY/CW Contest Engine UI/state. Each mode has its own authoritative
    // runtime rules file while the UI and scoring path have one active owner.
    RttyContestRules m_rttyContestRules;
    RttyContestRules m_cwContestRules;
    QWidget *m_tabRttyContest = nullptr;
    QCheckBox *m_chkRttyContestMode = nullptr;
    QComboBox *m_cmbRttyContest = nullptr;
    QPushButton *m_btnRttyContestReloadRules = nullptr;
    QPushButton *m_btnRttyContestNewSession = nullptr;
    QSpinBox *m_spinRttyContestSerial = nullptr;
    QLabel *m_lblRttyContestSerial = nullptr;
    QLabel *m_lblRttyContestRuleStatus = nullptr;
    QLabel *m_lblRttyContestSessionStatus = nullptr;
    QLabel *m_lblRttyContestExchange = nullptr;
    QLabel *m_lblRttyContestBandSource = nullptr;
    QLabel *m_lblRttyContestSessionQsoCount = nullptr;
    QLabel *m_lblRttyContestQsoCount = nullptr;
    QLabel *m_lblRttyContestMultiplierCount = nullptr;
    QLabel *m_lblRttyContestPoints = nullptr;
    QLabel *m_lblRttyContestTotal = nullptr;
    QWidget *m_rttyContestFieldsHost = nullptr;
    QGridLayout *m_rttyContestFieldsLayout = nullptr;
    QHash<QString, QLineEdit *> m_rttyContestSentFieldEdits;
    QHash<QString, QLineEdit *> m_rttyContestReceivedFieldEdits;
    QString m_rttyContestActiveSessionId;
    QDateTime m_rttyContestActiveSessionStartedUtc;
    int m_rttyContestSessionQsoCount = 0;
    QLineEdit *m_editRttyContestQsoCall = nullptr;
    QLineEdit *m_editRttyContestQsoBand = nullptr;
    QLineEdit *m_editRttyContestQsoRstSent = nullptr;
    QLineEdit *m_editRttyContestQsoRstReceived = nullptr;
    QLineEdit *m_editRttyContestQsoMode = nullptr;
    QLineEdit *m_editRttyContestQsoGrid = nullptr;
    QLineEdit *m_editRttyContestQsoUtc = nullptr;
    QPushButton *m_btnRttyContestAddQso = nullptr;

    QWidget *m_pageBpsk31Settings = nullptr;
    QComboBox *m_cmbBpsk31Variant = nullptr;
    QSpinBox *m_spinBpsk31ToneHz = nullptr;
    QCheckBox *m_chkBpsk31Afc = nullptr;
    QSpinBox *m_spinBpsk31AfcRangeHz = nullptr;
    QCheckBox *m_chkBpsk31Invert = nullptr;
    QPlainTextEdit *m_txtBpsk31Rx = nullptr;
    QPlainTextEdit *m_txtBpsk31Tx = nullptr;
    QPushButton *m_btnBpsk31ClearRx = nullptr;
    QPushButton *m_btnBpsk31LoadTxText = nullptr;
    QPushButton *m_btnBpsk31ClearTx = nullptr;
    QPushButton *m_btnBpsk31Send = nullptr;
    QList<QPushButton *> m_bpsk31MacroButtons;
    QsoFormWidgets *m_bpsk31QsoForm = nullptr;

    QWidget *m_pageMfskSettings = nullptr;
    QComboBox *m_cmbMfskVariant = nullptr;
    QSpinBox *m_spinMfskCenterHz = nullptr;
    QCheckBox *m_chkMfskAfc = nullptr;
    QSpinBox *m_spinMfskAfcRangeHz = nullptr;
    QPlainTextEdit *m_txtMfskRx = nullptr;
    QPlainTextEdit *m_txtMfskTx = nullptr;
    QPushButton *m_btnMfskClearRx = nullptr;
    QPushButton *m_btnMfskLoadTxText = nullptr;
    QPushButton *m_btnMfskClearTx = nullptr;
    QPushButton *m_btnMfskSend = nullptr;
    QList<QPushButton *> m_mfskMacroButtons;
    QsoFormWidgets *m_mfskQsoForm = nullptr;

    QWidget *m_pageCwSettings = nullptr;
    QSpinBox *m_spinCwToneHz = nullptr;
    QComboBox *m_cmbCwDecodeEngine = nullptr;
    QSpinBox *m_spinCwTxToneHz = nullptr;
    QSpinBox *m_spinCwWpmA = nullptr;
    QSpinBox *m_spinCwWpmB = nullptr;
    QSpinBox *m_spinCwTxWpm = nullptr;
    QCheckBox *m_chkCwAutoWpmA = nullptr;
    QCheckBox *m_chkCwAutoWpmB = nullptr;
    QLabel *m_lblCwTrackedWpmA = nullptr;
    QLabel *m_lblCwTrackedWpmB = nullptr;
    QLabel *m_lblCwDualRx = nullptr;
    QPushButton *m_btnCwDisableSecondary = nullptr;
    QSpinBox *m_spinCwBandwidthHz = nullptr;
    QCheckBox *m_chkCwAutoBandwidth = nullptr;
    QCheckBox *m_chkCwSkimmer = nullptr;
    QComboBox *m_cmbCwSkimmerDisplay = nullptr;
    QCheckBox *m_chkCwAfc = nullptr;
    QSpinBox *m_spinCwAfcRangeHz = nullptr;
    QLabel *m_lblCwReceptionTitle = nullptr;
    QLabel *m_lblCwRxATitle = nullptr;
    QLabel *m_lblCwRxBTitle = nullptr;
    QPlainTextEdit *m_txtCwRx = nullptr;
    QPlainTextEdit *m_txtCwRxB = nullptr;
    QPlainTextEdit *m_txtCwTx = nullptr;
    QPushButton *m_btnCwClearRx = nullptr;
    QPushButton *m_btnCwClearRxB = nullptr;
    QPushButton *m_btnCwLoadTxText = nullptr;
    QPushButton *m_btnCwClearTx = nullptr;
    QPushButton *m_btnCwSend = nullptr;
    QList<QPushButton *> m_cwMacroButtons;
    QsoFormWidgets *m_cwQsoForm = nullptr;

    QWidget *m_pageHellSettings = nullptr;
    QComboBox *m_cmbHellVariant = nullptr;
    QSpinBox *m_spinHellToneHz = nullptr;
    QDoubleSpinBox *m_spinHellColumnRate = nullptr;
    QSpinBox *m_spinHellBandwidthHz = nullptr;
    QCheckBox *m_chkHellAfc = nullptr;
    QSpinBox *m_spinHellAfcRangeHz = nullptr;
    QSlider *m_sliderHellPaperScale = nullptr;
    QLabel *m_lblHellPaperScale = nullptr;
    QPlainTextEdit *m_txtHellTx = nullptr;
    QPushButton *m_btnHellLoadTxText = nullptr;
    QPushButton *m_btnHellClearTx = nullptr;
    QPushButton *m_btnHellSend = nullptr;
    QPushButton *m_btnHellResetImage = nullptr;
    QList<QPushButton *> m_hellMacroButtons;
    QsoFormWidgets *m_hellQsoForm = nullptr;

    QWidget *m_msk144DisplayPage = nullptr;
    QWidget *m_pageMsk144Settings = nullptr;
    QTableWidget *m_tableMsk144Rx = nullptr;
    QTableWidget *m_tableMsk144TxMessages = nullptr;
    QPushButton *m_btnMsk144ClearRx = nullptr;
    QPushButton *m_btnMsk144GenerateStd = nullptr;
    QPushButton *m_btnMsk144Rx = nullptr;
    QPushButton *m_btnMsk144Tx = nullptr;
    QPushButton *m_btnMsk144Stop = nullptr;
    QPushButton *m_btnMsk144Tune = nullptr;
    QComboBox *m_cmbMsk144Period = nullptr;
    QComboBox *m_cmbMsk144DecodeDepth = nullptr;
    QSpinBox *m_spinMsk144RxFreq = nullptr;
    QSpinBox *m_spinMsk144TxFreq = nullptr;
    QComboBox *m_cmbMsk144FrequencyTolerance = nullptr;
    QCheckBox *m_chkMsk144ShortMessages = nullptr;
    QCheckBox *m_chkMsk144Swl = nullptr;
    QCheckBox *m_chkMsk144Contest = nullptr;
    QCheckBox *m_chkMsk144TxFirst = nullptr;
    QLineEdit *m_editMsk144DxCall = nullptr;
    QLineEdit *m_editMsk144DxGrid = nullptr;
    QsoFormWidgets *m_msk144QsoForm = nullptr;
    QLabel *m_lblMsk144Status = nullptr;
    QLabel *m_lblMsk144PeriodStatus = nullptr;
    QLabel *m_lblMsk144SequencerStatus = nullptr;
    Msk144Decoder *m_msk144Decoder = nullptr;
    QVector<WaterfallTextOverlay> m_msk144PingOverlays;

    struct RadioTelescopeTileRecord
    {
        double azimuthDeg = 0.0;
        double elevationDeg = 0.0;
        double beamWidthDeg = 15.0;
        double noiseDb = -120.0;
        // Normalized sky-plane center used by the Radio Telescope honeycomb renderer.
        // For Alt-Az scans: x/y are in the unit sky disk, zenith at (0,0), horizon at r=1.
        // For azimuth-only scans: x/y are on the annular midline.
        double skyX = 0.0;
        double skyY = 0.0;
        bool hasSkyPosition = false;
        bool measured = false;
    };

    enum class RadioTelescopeScanPhase
    {
        Idle,
        MovingToPark,
        WaitingForRotator,
        Settling,
        Sampling
    };

    QWidget *m_radioTelescopeDisplayPage = nullptr;
    QWidget *m_pageRadioTelescopeSettings = nullptr;
    RadioTelescopeHeatmapWidget *m_radioTelescopeHeatmapWidget = nullptr;
    QTableWidget *m_tableRadioTelescopeSamples = nullptr;
    QPushButton *m_btnRadioTelescopeStartScan = nullptr;
    QPushButton *m_btnRadioTelescopeStopScan = nullptr;
    QPushButton *m_btnRadioTelescopeClearMap = nullptr;
    QPushButton *m_btnRadioTelescopeExportCsv = nullptr;
    QPushButton *m_btnRadioTelescopePointMax = nullptr;
    QComboBox *m_cmbRadioTelescopeRotatorMode = nullptr;
    QDoubleSpinBox *m_spinRadioTelescopeBeamWidthDeg = nullptr;
    QSpinBox *m_spinRadioTelescopeLowHz = nullptr;
    QSpinBox *m_spinRadioTelescopeHighHz = nullptr;
    QSpinBox *m_spinRadioTelescopeDwellMs = nullptr;
    QSpinBox *m_spinRadioTelescopeSettleMs = nullptr;
    QCheckBox *m_chkRadioTelescopeInterpolate = nullptr;
    QCheckBox *m_chkRadioTelescopeAllowNoRotator = nullptr;
    QCheckBox *m_chkRadioTelescopeAutoPointPeak = nullptr;
    QLabel *m_lblRadioTelescopeSummary = nullptr;
    QLabel *m_lblRadioTelescopeStatus = nullptr;
    QLabel *m_lblRadioTelescopeProgress = nullptr;
    QTimer m_radioTelescopeScanTimer;
    QVector<RadioTelescopeTileRecord> m_radioTelescopeTiles;
    RadioTelescopeScanPhase m_radioTelescopeScanPhase = RadioTelescopeScanPhase::Idle;
    int m_radioTelescopeCurrentTileIndex = -1;
    qint64 m_radioTelescopePhaseDeadlineMs = 0;
    double m_radioTelescopeAccumulatedPower = 0.0;
    int m_radioTelescopeAccumulatedBlocks = 0;
    double m_radioTelescopeCurrentAzimuthDeg = 0.0;
    double m_radioTelescopeCurrentElevationDeg = 0.0;
    double m_radioTelescopeTargetAzimuthDeg = 0.0;
    double m_radioTelescopeTargetElevationDeg = 0.0;
    double m_radioTelescopeReturnAzimuthDeg = 0.0;
    double m_radioTelescopeReturnElevationDeg = 0.0;
    bool m_radioTelescopeReturnPositionValid = false;
    bool m_radioTelescopeScanActive = false;
    bool m_radioTelescopePeakRefineActive = false;
    int m_radioTelescopePeakRefineStepsRemaining = 0;
    mm::RotatorPeakSearch::Session m_radioTelescopePeakSearchSession;

    QWidget *m_q65DisplayPage = nullptr;
    QWidget *m_pageQ65Settings = nullptr;
    QTableWidget *m_tableQ65Rx = nullptr;
    QTableWidget *m_tableQ65TxMessages = nullptr;
    QPushButton *m_btnQ65ClearRx = nullptr;
    QPushButton *m_btnQ65GenerateStd = nullptr;
    QPushButton *m_btnQ65Rx = nullptr;
    QPushButton *m_btnQ65Tx = nullptr;
    QPushButton *m_btnQ65Stop = nullptr;
    QPushButton *m_btnQ65ClearAvg = nullptr;
    QComboBox *m_cmbQ65Submode = nullptr;
    QComboBox *m_cmbQ65Period = nullptr;
    QComboBox *m_cmbQ65DecodeDepth = nullptr;
    QSpinBox *m_spinQ65RxFreq = nullptr;
    QSpinBox *m_spinQ65TxFreq = nullptr;
    QSpinBox *m_spinQ65DfTolerance = nullptr;
    QCheckBox *m_chkQ65AverageDecode = nullptr;
    QCheckBox *m_chkQ65AutoClearAvg = nullptr;
    QCheckBox *m_chkQ65SingleDecode = nullptr;
    QCheckBox *m_chkQ65ApDecode = nullptr;
    QCheckBox *m_chkQ65MaxDrift = nullptr;
    QCheckBox *m_chkQ65EmeDelay = nullptr;
    QCheckBox *m_chkQ65TxFirst = nullptr;
    QLineEdit *m_editQ65DxCall = nullptr;
    QLineEdit *m_editQ65DxGrid = nullptr;
    QsoFormWidgets *m_q65QsoForm = nullptr;
    QLabel *m_lblQ65Status = nullptr;
    QLabel *m_lblQ65AverageStatus = nullptr;
    QLabel *m_lblQ65SequencerStatus = nullptr;
    Q65Decoder *m_q65Decoder = nullptr;
    QThread *m_q65Thread = nullptr;

    using Ft8SequencerState = FtQsoSequencer::State;

    QWidget *m_pageFt8Settings = nullptr;
    QWidget *m_pageFt8Time = nullptr;
    QTableWidget *m_tableFt8Rx = nullptr;
    QTableWidget *m_tableFt8QsoHistory = nullptr;
    QPushButton *m_btnFt8ClearRx = nullptr;
    QCheckBox *m_chkFt8AutoScroll = nullptr;
    QTableWidget *m_tableFt8TxMessages = nullptr;
    QLineEdit *m_editFt8MyCall = nullptr;
    QLineEdit *m_editFt8MyGrid = nullptr;
    QLineEdit *m_editFt8DxCall = nullptr;
    QLineEdit *m_editFt8DxGrid = nullptr;
    QComboBox *m_cmbFt8Band = nullptr;
    QLabel *m_lblFt8BandStatus = nullptr;
    QSpinBox *m_spinFt8RxFreq = nullptr;
    QSpinBox *m_spinFt8TxFreq = nullptr;
    QLabel *m_lblFt8DecodeEngine = nullptr;
    QRadioButton *m_radioFt8TxFirst = nullptr;
    QRadioButton *m_radioFt8TxSecond = nullptr;
    QWidget *m_grpFt8UtcClock = nullptr;
    Ft8SlotClockWidget *m_ft8SlotClock = nullptr;
    QLCDNumber *m_lcdFt8UtcClock = nullptr;
    QLabel *m_lblFt8WindowStatus = nullptr;
    QPushButton *m_btnFt8GenerateStd = nullptr;
    QComboBox *m_cmbFtCqTarget = nullptr;
    QPushButton *m_btnFt8Rx = nullptr;
    QPushButton *m_btnFt8Tx = nullptr;
    QPushButton *m_btnFt8Stop = nullptr;
    QPushButton *m_btnFt8Tune = nullptr;
    QCheckBox *m_chkFt8AutoSeq = nullptr;
    QCheckBox *m_chkFt8CqRepeat = nullptr;
    QLabel *m_lblFt8CqTimeout = nullptr;
    QCheckBox *m_chkFt8AutoLog = nullptr;
    QCheckBox *m_chkFt8FullAutoQso = nullptr;
    QCheckBox *m_chkFt8CallerQueue = nullptr;
    QLabel *m_lblFt8SessionQueue = nullptr;
    QCheckBox *m_chkFt8EvilMode = nullptr;
    bool m_ft8EvilModeUnlocked = false;
    QString m_ftAutomationTraceId;
    QHash<QString, QPair<QByteArray, qint64>> m_ftAutomationLastTrace;
    bool m_ft8OperatorStopLatched = false;
    bool m_ft8SelectionOnly = false;
    QVector<Ft8FullAutoCqCandidate> m_ft8FullAutoCqCandidates;
    QHash<QString, qint64> m_ft8AutoCqBusySlots;
    QTimer m_ft8FullAutoCqSelectionTimer;
    bool m_ft8DecodeBatchActive = false;
    qint64 m_ft8DecodeBatchSlotStartUtcMs = 0;
    QString m_ft8DecodeBatchPhase;
    QVector<Ft8RxDecoder::Decode> m_ft8PendingSequencerBatch;
    QVector<Ft8RxDecoder::Decode> m_ft8PendingDisplayBatch;
    QStringList m_ft8DeferredDecodeLogs;
    bool m_ft8UiBatchApplying = false;
    QString m_lastFtResourceAdjustment;
    QHash<QString, QDateTime> m_ft8AutoNoResponseCooldown;
    struct Ft8QueuedCaller
    {
        Ft8RxDecoder::Decode latestDecode;
        QString call;
        QString grid;
        QDateTime firstSeenUtc;
        QDateTime lastSeenUtc;
    };
    QVector<Ft8QueuedCaller> m_ft8CallerQueue;
    QPushButton *m_btnFt8CallerList = nullptr;
    QDialog *m_ft8CallerDialog = nullptr;
    QTableWidget *m_ft8CallerTable = nullptr;
    QLabel *m_ft8CallerEmpty = nullptr;
    QCheckBox *m_chkFtCqQueue = nullptr;
    FtCqWorkList m_ftCqWorkList;
    QTimer m_ftCqWorkListTimer;
    QDialog *m_ftCqDialog = nullptr;
    QTableWidget *m_ftCqTable = nullptr;
    QPushButton *m_btnFtCqAdd = nullptr, *m_btnFtCqList = nullptr, *m_btnFtCqRun = nullptr;
    int m_ftSessionQsoCount = 0;
    QString m_ftCallerQueueMode;
    QWidget *m_tabBandScheduler = nullptr;
    QWidget *m_tabDspSettings = nullptr;
    QLabel *m_lblDspMode = nullptr;
    QGroupBox *m_grpDspCore = nullptr;
    QGroupBox *m_grpDspRtty = nullptr;
    QGroupBox *m_grpDspBpsk = nullptr;
    QGroupBox *m_grpDspImage = nullptr;
    QCheckBox *m_chkDspSoftwareAgc = nullptr;
    QCheckBox *m_chkDspNoiseReduction = nullptr;
    QCheckBox *m_chkDspAdaptiveLineEnhancer = nullptr;
    QCheckBox *m_chkDspBpskCoherentTracking = nullptr;
    QCheckBox *m_chkDspImageWaveletDenoise = nullptr;
    QWidget *m_tabFtDecodeDiagnostics = nullptr;
    QLabel *m_lblBandSchedulerMode = nullptr;
    QCheckBox *m_chkBandSchedulerEnabled = nullptr;
    QPushButton *m_btnBandSchedulerSettings = nullptr;
    QLabel *m_lblBandSchedulerHint = nullptr;
    QTimer m_bandSchedulerTimer;
    QHash<QString, QList<QCheckBox *>> m_dspNoiseReductionChecks;
    QHash<QString, QList<QCheckBox *>> m_dspAgcChecks;
    QSet<QString> m_bandSchedulerTriggeredKeys;
    bool m_hasPendingScheduledQsy = false;
    ScheduledQsyEntry m_pendingScheduledQsy;
    QString m_pendingScheduledQsyReason;
    QCheckBox *m_chkFt8HoldTxFreq = nullptr;
    QComboBox *m_cmbFt8TxStrategy = nullptr;
    QCheckBox *m_chkFt8DeepDecode = nullptr;
    QCheckBox *m_chkFt8DspPlusDecode = nullptr;
    QComboBox *m_cmbFtLiveDecodeDepth = nullptr;
    QPushButton *m_btnFt8AnalyzeWav = nullptr;
    QPushButton *m_btnFtDecodeAnalyzeWav = nullptr;
    QSpinBox *m_spinFt8CqTimeoutMin = nullptr;
    QSpinBox *m_spinFt8NoResponseLimit = nullptr;
    QLabel *m_lblFt8NoResponseLimit = nullptr;
    QLabel *m_lblFt8TxBanner = nullptr;
    QLabel *m_lblFt8LastSnr = nullptr;
    QLabel *m_lblFt8TxReport = nullptr;
    QGroupBox *m_grpFt8DecodePerformance = nullptr;
    QLabel *m_lblFt8DecodePerformance = nullptr;
    QsoMapWidget *m_ftQsoMapWidget = nullptr;
    QVector<QsoMapWidget *> m_qsoMapWidgets;
    Ft8RxDecoder::PerfStats m_lastFt8PerfStats;
    bool m_haveFt8PerfStats = false;
    QVector<double> m_ft8RecentLiveDecodeMs;
    QVector<QString> m_ft8RecentLiveDecodeSlots;
    QString m_ft8RecentLiveDecodeModeName;

    // 0.5.78: FT display-path diagnostics.  These counters are
    // deliberately UI-only; they do not affect decoder, LDPC, CRC,
    // duplicate decisions or the sequencer.  They exist to prove whether a
    // CRC-valid FT4/FT8 decode reached the visible tables.
    QString m_ftDisplayDiagSlotKey;
    int m_ftDisplayDiagDecodeSignals = 0;
    int m_ftDisplayDiagRowsInserted = 0;
    int m_ftDisplayDiagRowsUpdated = 0;
    int m_ftDisplayDiagBlacklisted = 0;
    int m_ftDisplayDiagRowsBefore = 0;
    int m_ftDisplayDiagRowsAfter = 0;

    QVector<double> m_ft8RecentDtSeconds;

    QString m_lastFt8RxTableUtc;
    bool m_ft8NtpSynced = false;
    double m_ft8NtpOffsetMs = 0.0;
    double m_ft8NtpRttMs = 0.0;
    int m_ft8NtpServers = 0;
    QString m_ft8NtpStatusText = QStringLiteral("NTP: starting");
    QDateTime m_ft8NtpLastSyncUtc;
    QGroupBox *m_grpWaterfallDisplay = nullptr;
    QSlider *m_sliderWaterfallScale = nullptr;
    QLabel *m_lblWaterfallScale = nullptr;
    QComboBox *m_cmbWaterfallPalette = nullptr;
    QLabel *m_lblVuMeterDb = nullptr;
    LedVuMeterWidget *m_ledVuMeter = nullptr;
    QGroupBox *m_grpRigStatus = nullptr;
    QLabel *m_lblRigCatStatus = nullptr;
    QLabel *m_lblRigFrequency = nullptr;
    QLabel *m_lblRigPttStatus = nullptr;
    FtSlotScheduler *m_ftSlotScheduler = nullptr;
    QThread *m_ftSlotThread = nullptr;
    bool m_ft8PendingTxArmed = false;
    QString m_ft8PendingTxToken;
    quint64 m_ft8TxArmGeneration = 0;
    bool m_ft8AudioStartRequested = false;
    int m_ft8TxStartFailureCount = 0;
    qint64 m_ft8LastAttemptedSlotBoundaryUtcMs = 0;
    bool m_pendingFt8PttPrearmed = false;
    bool m_pendingFt8PttKeyed = false;
    bool m_ftSplitPreparedForTx = false;
    bool m_ftSplitRestoreFailed = false;
    std::unique_ptr<TxModulator> m_pendingFt8PreparedModulator;
    class WeakSignalTxPreparer *m_txWaveformPreparer = nullptr;
    FtTxPlan m_pendingFt8TxPlan;
    bool m_hasDeferredFt8TxPlan = false;
    FtTxPlan m_deferredFt8TxPlan;
    FtQsoSession m_ftSession;
    QString m_lastCompletedFt8Call;
    QDateTime m_lastCompletedFt8Utc;
    QString m_lastCompletedFt8Reason;
    struct Ft8AudioActivity
    {
        int frequencyHz = 0;
        qint64 slotStartUtcMs = 0;
        QDateTime heardUtc;
        QString call;
    };
    QVector<Ft8AudioActivity> m_ft8RecentAudioActivity;
    FtStandardMessageSet m_ftStandardMessages;
    double m_lastRigFrequencyHz = 0.0;
    bool m_rigPttKnown = true;
    bool m_lastRigPttOn = false;
    mm::CatRotatorController *m_catRotatorController = nullptr;
    QWidget *m_tabCatRotator = nullptr;
    mm::CatRotatorPanel *m_catRotatorSidePanel = nullptr;

    // QSO signal peak tracking is deliberately discrete and rate-limited. It
    // shares the mathematical optimiser with Radio Telescope but has separate
    // state and a signal-centred RX metric; no telescope noise tile is reused.
    mm::RotatorPeakSearch::Session m_qsoPeakSearchSession;
    bool m_qsoPeakSearchActive = false;
    bool m_qsoPeakProbeSettled = false;
    qint64 m_qsoPeakSettleUntilMs = 0;
    qint64 m_qsoPeakDwellUntilMs = 0;
    qint64 m_qsoPeakProbeCommandMs = 0;
    qint64 m_qsoPeakLastCompletedMs = 0;
    bool m_qsoPeakReturnAfterTx = false;
    QVector<double> m_qsoPeakDwellMetricsDb;
    QString m_qsoPeakTargetKey;
    QString m_qsoPeakCorrectionKey;
    double m_qsoPeakTheoreticalAzDeg = 0.0;
    double m_qsoPeakTheoreticalElDeg = 0.0;
    double m_qsoPeakCorrectionAzDeg = 0.0;
    double m_qsoPeakCorrectionElDeg = 0.0;
    bool m_qsoPeakCorrectionValid = false;
    double m_qsoPeakLatestMetricDb = -99.0;
    bool m_qsoPeakLatestMetricValid = false;
    qint64 m_qsoPeakLatestMetricMs = 0;
    qint64 m_qsoPeakLastMetricConsumedMs = 0;
    qint64 m_qsoPeakLastControlTickMs = 0;
    bool m_qsoPeakMetricWorkerEnabled = false;
    int m_qsoPeakMetricWorkerLowHz = 0;
    int m_qsoPeakMetricWorkerHighHz = 0;

    struct Ft8WaterfallCallout
    {
        int frequencyHz = 0;
        QString label;
        QColor color;
        QDateTime expiresUtc;
        bool directReplyToMe = false;
        bool blacklisted = false;
    };
    QVector<Ft8WaterfallCallout> m_ft8WaterfallCallouts;
    QVector<SkimmerSpot> m_rttySkimmerSpots;
    QString m_rttyWaterfallLiveText;

    QImage m_txSourceImage;
    QImage m_txPreparedImage;
    QString m_txImageFileName;
    QString m_txImageOwnerMode;
    bool m_returnToRxAfterTx = false;
    bool m_txFinishedNaturally = false;
    bool m_currentTxIsTextMode = false;
    bool m_preserveTextTerminalOnNextRx = false;
    // CW/RTTY contest turnaround: after our own TX, keep the learned decoder
    // state and resume capture immediately instead of performing a cold RX start.
    bool m_fastResumeCwRttyRxPending = false;
    QString m_fastResumeCwRttyMode;
    QTimer m_nativeWeakSignalTxTimer;
    bool m_nativeWeakSignalTxPending = false;
    bool m_nativeWeakSignalTxBoundaryStart = false;
    QString m_nativeWeakSignalTxMode;
    qint64 m_nativeWeakSignalTxBoundaryUtcMs = 0;
    std::unique_ptr<TxModulator> m_nativeWeakSignalPreparedModulator;
    quint64 m_nativeTxPreparationGeneration = 0;
    QPlainTextEdit *m_activeTextTxEditor = nullptr;
    int m_activeTextTxLength = 0;
    int m_textTxHighlightedChars = -1;

    qint64 m_ftBandChangedUtcMs = 0;
    bool m_rxRunning = false;
    bool m_rxStartPending = false;
    bool m_rxStopPending = false;
    quint64 m_audioInputRequest = 0;
    std::function<void()> m_audioStopCompletion;
    // IC8TEM: sound card audio watchdog and the time of the last QSO sent by UDP.
    QTimer *m_soundCardWatchdog = nullptr;
    qint64 m_captureRecoveryLastBlock = 0;
    int m_soundCardWatchdogStage = 0;
    QDateTime m_lastQsoUdpSentUtc;
    QWidget *m_tabQrz = nullptr;
    QrzLookupPanel *m_qrzLookupPanel = nullptr;
    bool m_txRunning = false;
    bool m_offlineAnalysisActive = false;
    AsyncCatCommand *m_catCommand = nullptr;
    bool m_txPreparationPending = false;
    quint64 m_txRequestGeneration = 0;
    void requestRigPtt(bool enabled,std::function<void(bool)> completion);
    RxDecoderWorker *m_rxDecoderWorker = nullptr;
    QThread *m_rxDecoderThread = nullptr;
    bool m_rxConfigPending = false;
    void scheduleLiveRxConfig();
    void syncLiveRxConfig();
    DspConditioner::Config decoderConditionerConfig() const;
    template<class T, class Method, class... Args>
    void invokeRxDecoder(T *target, Method method, Args... args) {
        m_rxDecoderWorker->command(target,method,m_offlineAnalysisActive,std::move(args)...);
        scheduleLiveRxConfig();
    }
    qint64 m_lastRxDispatcherDropLogUtcMs = 0;

    QString m_pendingModeName;
    bool m_pendingModeRestartRx = false;

    QString m_lastRttyDecodedText;
    QString m_lastBpsk31DecodedText;
    bool m_rttyPendingRxLineBreak = false;
    bool m_bpsk31PendingRxLineBreak = false;
    bool m_mfskPendingRxLineBreak = false;

    QSerialPort m_pttSerial;
    QTimer m_pttTestTimer;
    QTimer m_terminalHighlightTimer;
    QSet<QPlainTextEdit *> m_pendingTerminalHighlights;
    QThread *m_logbookIndexThread = nullptr;
    LogbookIndexWorker *m_logbookIndexWorker = nullptr;
    quint64 m_ftLogbookRequestCounter = 0;
    quint64 m_ftLogbookCacheGeneration = 1;
    QHash<QString, QVariantMap> m_ftLogbookStatusCache;
    QSet<QString> m_ftLogbookPendingKeys;
    QHash<QString, QVector<Ft8RxDecoder::Decode>> m_ftPendingAutoQsoByKey;
    bool m_ftHighlightRefreshPending = false;
    QThread *m_textAssistThread = nullptr;
    TextAssistWorker *m_textAssistWorker = nullptr;
    quint64 m_textAssistRequestCounter = 0;
    QHash<QPlainTextEdit *, quint64> m_textAssistLatestRequest;
    QHash<QPlainTextEdit *, quint64> m_textTerminalGeneration;
    QHash<quint64, QPointer<QPlainTextEdit>> m_textAssistPendingTerminal;
    QHash<quint64, quint64> m_textAssistPendingGeneration;
    QHash<quint64, int> m_textAssistPendingScanStart;
    QHash<quint64, int> m_textAssistPendingScanEnd;
    QHash<quint64, QVariantList> m_textAssistPendingAnnotations;
    QHash<quint64, QVariantMap> m_textAssistPendingContest;
    QHash<quint64, QVariantList> m_textAssistPendingHeard;
    QHash<quint64, bool> m_textAssistPendingContestScoped;
    QHash<quint64, QString> m_textAssistPendingBand;
    QHash<quint64, QString> m_textAssistPendingPeriod;
};

#endif // MAINWINDOW_H
