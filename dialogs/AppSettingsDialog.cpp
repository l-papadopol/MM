#include "../runtime/SessionDiagnostics.h"
#include <QFileDialog>
#include <QDir>
#include <QDesktopServices>
#include <QUrl>
#include "../network/QsoUdpBroadcaster.h"
#include "AppSettingsDialog.h"
#include <QFormLayout>
#include "../utils/RuntimeI18n.h"
#include "../utils/CockpitTheme.h"

#include "AudioSettingsDialog.h"
#include "LogbookSettingsDialog.h"
#include "RigControlSettingsDialog.h"
#include "../rotator/RotatorPeakSearch.h"
#include "SoundCardCalibrationDialog.h"
#include "TextMacroSettingsDialog.h"

#include <QApplication>
#include <QAbstractItemView>
#include <QCheckBox>
#include <QColorDialog>
#include <QCursor>
#include <QDialogButtonBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFont>
#include <QFontDatabase>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QGuiApplication>
#include <QGroupBox>
#include <QLabel>
#include <QPalette>
#include <QIcon>
#include <QLineEdit>
#include <QListWidget>
#include <QMetaObject>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPixmap>
#include <QPainter>
#include <QPen>
#include <QProgressBar>
#include <QRegularExpression>
#include <QPushButton>
#include <QScrollArea>
#include <QShowEvent>
#include <QSignalBlocker>
#include <QSize>
#include <QSizePolicy>
#include <QStringList>
#include <QSet>
#include <QScreen>
#include <QSpinBox>
#include <QTabWidget>
#include <QTabBar>
#include <QTableWidget>
#include <QHeaderView>
#include <QTimer>
#include <QWindow>
#include <QVBoxLayout>
#include <QtGlobal>

#include <algorithm>
#include <utility>

#ifdef MADMODEM_WITH_HAMLIB
#include <hamlib/rotator.h>
#endif

namespace {
QString uiText(const char *key, const char *fallback)
{
    return MadModemI18n::translate(QString::fromLatin1(key), QString::fromUtf8(fallback));
}
}
namespace {

QString endpointKey(QString value)
{
    value = value.trimmed();
    if (value.isEmpty()) {
        return QString();
    }
    value.replace(QChar('\\'), QChar('/'));
    value = value.toLower();
    while (value.startsWith(QStringLiteral("serial:"))) {
        value = value.mid(7).trimmed();
    }
    while (value.startsWith(QStringLiteral("hamlib:"))) {
        value = value.mid(7).trimmed();
    }
    return value;
}

bool sameEndpoint(const QString &a, const QString &b)
{
    const QString ka = endpointKey(a);
    const QString kb = endpointKey(b);
    return !ka.isEmpty() && !kb.isEmpty() && ka == kb;
}

bool pttMethodUsesDedicatedSerialPort(const AppSettings &settings)
{
    const QString method = settings.pttMethod.trimmed().toLower();
    return method == QStringLiteral("serial_rts") || method == QStringLiteral("serial_dtr");
}

QString pttMethodHumanLabel(const AppSettings &settings)
{
    const QString method = settings.pttMethod.trimmed().toLower();
    if (method == QStringLiteral("serial_rts")) return QStringLiteral("serial RTS PTT port");
    if (method == QStringLiteral("serial_dtr")) return QStringLiteral("serial DTR PTT port");
    if (method == QStringLiteral("cat_hamlib")) return QStringLiteral("CAT/Hamlib PTT");
    return QStringLiteral("PTT port");
}


struct RotatorModelPreset
{
    int id = 1;
    QString manufacturer;
    QString model;
};

void addRotatorPresetIfUnique(QList<RotatorModelPreset> *presets, QSet<int> *seen, int id, const QString &manufacturer, const QString &model)
{
    if (presets == nullptr || seen == nullptr || id <= 0 || seen->contains(id)) {
        return;
    }
    RotatorModelPreset preset;
    preset.id = id;
    preset.manufacturer = manufacturer.trimmed().isEmpty() ? QStringLiteral("Other") : manufacturer.trimmed();
    preset.model = model.trimmed().isEmpty() ? QStringLiteral("Unknown rotator") : model.trimmed();
    presets->append(preset);
    seen->insert(id);
}

#ifdef MADMODEM_WITH_HAMLIB
struct HamlibRotatorPresetBuildContext
{
    QList<RotatorModelPreset> *presets = nullptr;
    QSet<int> *seen = nullptr;
};

int addHamlibRotatorCapsCallback(const struct rot_caps *caps, rig_ptr_t data)
{
    HamlibRotatorPresetBuildContext *ctx = static_cast<HamlibRotatorPresetBuildContext *>(data);
    if (caps == nullptr || ctx == nullptr || ctx->presets == nullptr || ctx->seen == nullptr) {
        return 1;
    }
    addRotatorPresetIfUnique(ctx->presets,
                             ctx->seen,
                             static_cast<int>(caps->rot_model),
                             QString::fromLocal8Bit(caps->mfg_name != nullptr ? caps->mfg_name : "Other"),
                             QString::fromLocal8Bit(caps->model_name != nullptr ? caps->model_name : "Unknown rotator"));
    return 1;
}
#endif

QList<RotatorModelPreset> fallbackRotatorPresets()
{
    QList<RotatorModelPreset> presets;
    QSet<int> seen;

    // Conservative fallback used when Hamlib rotator capability enumeration is
    // unavailable.  Normal Hamlib builds populate the complete backend list
    // through rot_list_foreach(), similar to the CAT radio model dialog.
    addRotatorPresetIfUnique(&presets, &seen, 1,   QStringLiteral("Hamlib"), QStringLiteral("Dummy rotator"));
    addRotatorPresetIfUnique(&presets, &seen, 2,   QStringLiteral("Hamlib"), QStringLiteral("Net rotctld"));

    addRotatorPresetIfUnique(&presets, &seen, 601, QStringLiteral("Yaesu"), QStringLiteral("G-601 / GS-232A azimuth"));
    addRotatorPresetIfUnique(&presets, &seen, 603, QStringLiteral("Yaesu"), QStringLiteral("GS-232B azimuth/elevation"));
    addRotatorPresetIfUnique(&presets, &seen, 611, QStringLiteral("Yaesu"), QStringLiteral("GS-232B azimuth"));
    addRotatorPresetIfUnique(&presets, &seen, 612, QStringLiteral("Yaesu"), QStringLiteral("GS-232B elevation"));

    addRotatorPresetIfUnique(&presets, &seen, 202, QStringLiteral("EasyComm"), QStringLiteral("EasyComm I compatible"));
    addRotatorPresetIfUnique(&presets, &seen, 204, QStringLiteral("EasyComm"), QStringLiteral("EasyComm II compatible"));
    addRotatorPresetIfUnique(&presets, &seen, 401, QStringLiteral("M2"), QStringLiteral("RC2800 / RC2800PX"));
    addRotatorPresetIfUnique(&presets, &seen, 501, QStringLiteral("HyGain"), QStringLiteral("DCU-1 / compatible"));
    addRotatorPresetIfUnique(&presets, &seen, 601, QStringLiteral("Yaesu"), QStringLiteral("GS-232A compatible"));
    addRotatorPresetIfUnique(&presets, &seen, 801, QStringLiteral("Prosistel"), QStringLiteral("D-series compatible"));
    addRotatorPresetIfUnique(&presets, &seen, 901, QStringLiteral("SPID"), QStringLiteral("Rot2Prog compatible"));
    addRotatorPresetIfUnique(&presets, &seen, 1001, QStringLiteral("AlfaSpid"), QStringLiteral("RAK / RAS compatible"));

    return presets;
}

QList<RotatorModelPreset> buildRotatorPresets()
{
    QList<RotatorModelPreset> presets;
    QSet<int> seen;

#ifdef MADMODEM_WITH_HAMLIB
    rig_set_debug(SessionDiagnostics::instance().enabled()?RIG_DEBUG_CACHE:RIG_DEBUG_NONE);
    rot_load_all_backends();
    HamlibRotatorPresetBuildContext ctx;
    ctx.presets = &presets;
    ctx.seen = &seen;
    rot_list_foreach(addHamlibRotatorCapsCallback, &ctx);
#endif

    if (presets.isEmpty()) {
        presets = fallbackRotatorPresets();
        seen.clear();
        for (const RotatorModelPreset &preset : presets) {
            seen.insert(preset.id);
        }
    }

    // Always make the user's Yaesu G-601 / GS-232A easy to find even if a
    // particular Hamlib build reports a sparse or renamed rotator list.
    addRotatorPresetIfUnique(&presets, &seen, 601, QStringLiteral("Yaesu"), QStringLiteral("G-601 / GS-232A azimuth"));

    std::sort(presets.begin(), presets.end(), [](const RotatorModelPreset &a, const RotatorModelPreset &b) {
        const int makerCmp = QString::localeAwareCompare(a.manufacturer, b.manufacturer);
        if (makerCmp != 0) {
            return makerCmp < 0;
        }
        const int modelCmp = QString::localeAwareCompare(a.model, b.model);
        if (modelCmp != 0) {
            return modelCmp < 0;
        }
        return a.id < b.id;
    });

    return presets;
}

const QList<RotatorModelPreset> &allRotatorPresets()
{
    static const QList<RotatorModelPreset> presets = buildRotatorPresets();
    return presets;
}

void populateRotatorModelCombo(QComboBox *combo, int currentModel)
{
    if (combo == nullptr) return;
    combo->setEditable(true);
    combo->clear();

    int selected = -1;
    const QList<RotatorModelPreset> &presets = allRotatorPresets();
    for (const RotatorModelPreset &preset : presets) {
        const QString text = QStringLiteral("%1 %2 — %3")
            .arg(preset.id)
            .arg(preset.manufacturer, preset.model);
        combo->addItem(text, preset.id);
        if (preset.id == currentModel) selected = combo->count() - 1;
    }
    if (selected >= 0) {
        combo->setCurrentIndex(selected);
    } else {
        combo->setEditText(QString::number(qMax(1, currentModel)) + QStringLiteral(" Hamlib rotator model"));
    }
}

int rotatorModelFromCombo(const QComboBox *combo, int fallback)
{
    if (combo == nullptr) return qMax(1, fallback);
    const QVariant data = combo->currentData();
    if (data.isValid()) {
        bool ok = false;
        const int id = data.toInt(&ok);
        if (ok && id > 0) return id;
    }
    const QRegularExpression re(QStringLiteral("(\\d+)"));
    const QRegularExpressionMatch m = re.match(combo->currentText());
    if (m.hasMatch()) {
        bool ok = false;
        const int id = m.captured(1).toInt(&ok);
        if (ok && id > 0) return id;
    }
    return qMax(1, fallback);
}

void populateRotatorPortCombo(QComboBox *combo, const QString &current)
{
    if (combo == nullptr) return;
    combo->setEditable(true);
    combo->clear();
    QStringList ports;
    ports << current.trimmed()
          << QStringLiteral("/dev/ttyUSB0") << QStringLiteral("/dev/ttyUSB1")
          << QStringLiteral("/dev/ttyACM0") << QStringLiteral("/dev/ttyACM1")
          << QStringLiteral("/dev/cu.usbserial") << QStringLiteral("/dev/cu.usbmodem")
          << QStringLiteral("COM1") << QStringLiteral("COM2") << QStringLiteral("COM3") << QStringLiteral("COM4")
          << QStringLiteral("COM5") << QStringLiteral("COM6") << QStringLiteral("COM7") << QStringLiteral("COM8")
          << QStringLiteral("rotctld:localhost:4533");
    QSet<QString> seen;
    for (const QString &port : ports) {
        const QString trimmed = port.trimmed();
        if (trimmed.isEmpty()) continue;
        const QString key = trimmed.toLower();
        if (seen.contains(key)) continue;
        seen.insert(key);
        combo->addItem(trimmed);
    }
    if (combo->count() == 0) combo->addItem(QString());
    const int idx = combo->findText(current.trimmed(), Qt::MatchFixedString);
    combo->setCurrentIndex(idx >= 0 ? idx : 0);
    combo->lineEdit()->setPlaceholderText(MadModemI18n::text(QStringLiteral("independent rotator port, e.g. /dev/ttyUSB1, /dev/cu.usbserial, COM5 or rotctld:localhost:4533")));
}

QString rotatorBandObjectKey(QString band)
{
    band = band.trimmed();
    band.replace(QChar('/'), QChar('_'));
    band.replace(QChar(' '), QChar('_'));
    band.replace(QChar('.'), QChar('_'));
    return band;
}

QString rotatorBandDisplayName(const QString &band)
{
    if (band == QStringLiteral("10GHz")) return QStringLiteral("10 GHz");
    return band;
}

QVector<AppSettings::RotatorBandSettings> defaultRotatorBandRowsForUi()
{
    const QStringList bands = {
        QStringLiteral("40m"), QStringLiteral("30m"), QStringLiteral("20m"), QStringLiteral("17m"),
        QStringLiteral("15m"), QStringLiteral("12m"), QStringLiteral("10m"), QStringLiteral("6m"),
        QStringLiteral("4m"), QStringLiteral("2m"), QStringLiteral("70cm"), QStringLiteral("33cm"),
        QStringLiteral("23cm"), QStringLiteral("13cm"), QStringLiteral("9cm"), QStringLiteral("6cm"),
        QStringLiteral("3cm"), QStringLiteral("10GHz")
    };
    QVector<AppSettings::RotatorBandSettings> rows;
    rows.reserve(bands.size());
    for (const QString &band : bands) {
        AppSettings::RotatorBandSettings row;
        row.band = band;
        row.enabled = false;
        row.azimuthSearchSpanDeg = 30.0;
        row.elevationSearchSpanDeg = (band == QStringLiteral("40m") || band == QStringLiteral("30m") || band == QStringLiteral("20m") || band == QStringLiteral("17m") || band == QStringLiteral("15m") || band == QStringLiteral("12m") || band == QStringLiteral("10m")) ? 0.0 : 10.0;
        row.autoPeakEnabled = false;
        rows.append(row);
    }
    return rows;
}

QVector<AppSettings::RotatorBandSettings> rotatorBandRowsForProfile(const AppSettings::RotatorProfileSettings &profile)
{
    return profile.bandSettings.isEmpty() ? defaultRotatorBandRowsForUi() : profile.bandSettings;
}

QString rotatorAxisModeLabel(bool useElevation)
{
    return useElevation ? QStringLiteral("AZ+EL") : QStringLiteral("AZ only");
}

void populatePeakAlgorithmList(QListWidget *list, bool useElevation, const QString &currentId)
{
    if (list == nullptr) return;
    list->clear();
    const auto axisMode = useElevation ? mm::RotatorPeakSearch::AxisMode::AzimuthElevation
                                       : mm::RotatorPeakSearch::AxisMode::AzimuthOnly;
    QString selectedId = currentId.trimmed();
    if (selectedId.isEmpty() || !mm::RotatorPeakSearch::isCompatible(selectedId, axisMode)) {
        selectedId = mm::RotatorPeakSearch::defaultAlgorithm(axisMode);
    }

    int selectedRow = -1;
    const QVector<mm::RotatorPeakSearch::AlgorithmInfo> algorithms = mm::RotatorPeakSearch::algorithms();
    for (const mm::RotatorPeakSearch::AlgorithmInfo &info : algorithms) {
        const bool compatible = mm::RotatorPeakSearch::isCompatible(info.id, axisMode);
        QListWidgetItem *item = new QListWidgetItem(info.displayName, list);
        item->setData(Qt::UserRole, info.id);
        item->setText(info.displayName);
        item->setToolTip(info.description);
        if (!compatible) {
            Qt::ItemFlags flags = item->flags();
            flags &= ~Qt::ItemIsEnabled;
            flags &= ~Qt::ItemIsSelectable;
            item->setFlags(flags);
            QFont font = item->font();
            font.setStrikeOut(true);
            item->setFont(font);
            item->setForeground(Qt::gray);
            item->setToolTip(info.description + QStringLiteral("\nNot compatible with %1 rotator mode.").arg(rotatorAxisModeLabel(useElevation)));
        }
        if (compatible && info.id == selectedId) {
            selectedRow = list->row(item);
        }
    }
    if (selectedRow >= 0) {
        list->setCurrentRow(selectedRow);
    }
}

QString rotatorEndpointConflictText(const AppSettings &settings)
{
    if (!settings.rotatorEnabled) {
        return QString();
    }

    QStringList messages;
    for (int i = 0; i < 3; ++i) {
        const QString path = settings.rotatorProfiles[i].path.trimmed();
        if (path.isEmpty()) {
            continue;
        }
        QStringList conflicts;
        if (sameEndpoint(path, settings.hamlibSerialPath)) {
            conflicts << QStringLiteral("radio CAT serial port");
        }
        if (sameEndpoint(path, settings.hamlibRigPath)) {
            conflicts << QStringLiteral("radio CAT runtime path");
        }
        if (sameEndpoint(path, settings.hamlibTcpAddress)) {
            conflicts << QStringLiteral("radio CAT TCP endpoint");
        }
        // A stale PTT/serialPort value may remain in settings even when the
        // active PTT method is CAT/Hamlib.  Only reserve the PTT serial port
        // when PTT is really using serial RTS/DTR; otherwise a rotator on the
        // old COM port would be reported as a false conflict.
        if (pttMethodUsesDedicatedSerialPort(settings) && sameEndpoint(path, settings.pttPortName)) {
            conflicts << pttMethodHumanLabel(settings);
        }
        conflicts.removeDuplicates();
        if (!conflicts.isEmpty()) {
            messages << QStringLiteral("Rotator %1 endpoint '%2' matches the %3")
                            .arg(i + 1)
                            .arg(path, conflicts.join(QStringLiteral(", ")));
        }
    }

    if (messages.isEmpty()) {
        return QString();
    }

    return messages.join(QStringLiteral("; ")) + QStringLiteral(". The CatRotator backend must use independent ports/endpoints from radio CAT and from serial RTS/DTR PTT. CAT/Hamlib PTT does not reserve the stale serial PTT combo value. Use shared access only with an external multiplexer/proxy designed for it.");
}
QString colourName(const QColor &colour, const QString &fallback)
{
    return colour.isValid() ? colour.name(QColor::HexRgb).toUpper() : fallback;
}

QStringList callsFromText(const QString &text)
{
    QStringList out;
    const QStringList parts = text.split(QRegularExpression(QStringLiteral("[\\s,;]+")), Qt::SkipEmptyParts);
    for (QString part : parts) {
        part = part.trimmed().toUpper();
        part.remove(QRegularExpression(QStringLiteral("[^A-Z0-9/]+")));
        if (!part.isEmpty() && !out.contains(part)) {
            out << part;
        }
    }
    return out;
}

QString callsToText(const QStringList &calls)
{
    QStringList cleaned;
    for (QString call : calls) {
        call = call.trimmed().toUpper();
        call.remove(QRegularExpression(QStringLiteral("[^A-Z0-9/]+")));
        if (!call.isEmpty() && !cleaned.contains(call)) {
            cleaned << call;
        }
    }
    return cleaned.join(QStringLiteral("\n"));
}

void fitSettingsButtons(QWidget *root)
{
    if (!root) return;
    for (QPushButton *button : root->findChildren<QPushButton *>()) {
        button->ensurePolished();
        const QSize required = button->sizeHint().expandedTo(button->minimumSizeHint());
        button->setMinimumSize(button->minimumSize().expandedTo(required));
        button->setSizePolicy(QSizePolicy::MinimumExpanding, QSizePolicy::Fixed);
    }
}

void compactEmbeddedSettingsWidgets(QWidget *root)
{
    if (root == nullptr) {
        return;
    }

    fitSettingsButtons(root);
    const QList<QComboBox *> combos = root->findChildren<QComboBox *>();
    for (QComboBox *combo : combos) {
        if (combo == nullptr) {
            continue;
        }
        combo->setMinimumWidth(qMin(qMax(combo->minimumWidth(), 170), 260));
        combo->setMaximumWidth(16777215);
        combo->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        if (QAbstractItemView *view = combo->view()) {
            view->setAttribute(Qt::WA_StyledBackground, true);
            view->setAutoFillBackground(true);
            if (QWidget *vp = view->viewport()) {
                vp->setAttribute(Qt::WA_StyledBackground, true);
                vp->setAutoFillBackground(true);
            }
            // Keep the item view inside QComboBox's private popup container.
            // Turning the view itself into a top-level popup makes the dropdown
            // fail to appear on Windows even though wheel selection still works.
            // Use palette roles so a settings page created under Avionica can
            // switch cleanly to Qt Classic (and vice versa).
            view->setStyleSheet(QStringLiteral(
                "QListView, QAbstractItemView { background:palette(base); color:palette(text); border:1px solid palette(mid); "
                "selection-background-color:palette(highlight); selection-color:palette(highlighted-text); outline:0; }"
                "QListView::item, QAbstractItemView::item { color:palette(text); background:transparent; min-height:24px; padding:4px 10px; }"
                "QListView::item:selected, QAbstractItemView::item:selected, "
                "QListView::item:hover, QAbstractItemView::item:hover { background:palette(highlight); color:palette(highlighted-text); }"));
            view->setPalette(qApp != nullptr ? qApp->palette() : combo->palette());
            if (QWidget *vp = view->viewport()) {
                vp->setPalette(view->palette());
            }
        }
    }

    const QList<QLineEdit *> edits = root->findChildren<QLineEdit *>();
    for (QLineEdit *edit : edits) {
        if (edit == nullptr) {
            continue;
        }
        edit->setMinimumWidth(qMin(qMax(edit->minimumWidth(), 170), 280));
        edit->setMaximumWidth(16777215);
        edit->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    }

    const QList<QSpinBox *> spinBoxes = root->findChildren<QSpinBox *>();
    for (QSpinBox *spin : spinBoxes) {
        if (spin == nullptr) {
            continue;
        }
        spin->setMaximumWidth(140);
        spin->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    }

    const QList<QDoubleSpinBox *> doubleSpinBoxes = root->findChildren<QDoubleSpinBox *>();
    for (QDoubleSpinBox *spin : doubleSpinBoxes) {
        if (spin == nullptr) {
            continue;
        }
        spin->setMaximumWidth(160);
        spin->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    }

    const QList<QProgressBar *> progressBars = root->findChildren<QProgressBar *>();
    for (QProgressBar *bar : progressBars) {
        if (bar == nullptr) {
            continue;
        }
        bar->setMaximumWidth(16777215);
        bar->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    }

    const QList<QPlainTextEdit *> plainTextEdits = root->findChildren<QPlainTextEdit *>();
    for (QPlainTextEdit *edit : plainTextEdits) {
        if (edit == nullptr) {
            continue;
        }
        edit->setMaximumWidth(16777215);
        edit->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    }

}

void hideEmbeddedIntroLabels(QWidget *root)
{
    if (root == nullptr) {
        return;
    }

    const QList<QLabel *> labels = root->findChildren<QLabel *>();
    for (QLabel *label : labels) {
        if (label == nullptr) {
            continue;
        }
        const QString text = label->text();
        if (text.startsWith(QStringLiteral("Configure persistent user")) ||
            text.startsWith(QStringLiteral("Daily UTC QSY plan"))) {
            label->hide();
        }
    }
}

} // namespace

AppSettingsDialog::AppSettingsDialog(const AppSettings &settings,
                                     const QString &currentLogbookPath,
                                     const QString &defaultLogbookPath,
                                     const QList<ScheduledQsyEntry> &schedulerEntries,
                                     TextTranslator textTranslator,
                                     SchedulerTranslator schedulerTranslator,
                                     InitialPage initialPage,
                                     QWidget *parent,
                                     ContestMacroBank contestMacros)
    : QDialog(parent),
      m_initialSettings(settings),
      m_resultSettings(settings),
      m_currentLogbookPath(currentLogbookPath),
      m_defaultLogbookPath(defaultLogbookPath),
      m_selectedLogbookPath(currentLogbookPath),
      m_initialSchedulerEntries(schedulerEntries),
      m_resultSchedulerEntries(schedulerEntries),
      m_textTranslator(std::move(textTranslator)),
      m_schedulerTranslator(std::move(schedulerTranslator)),
      m_contestMacros(std::move(contestMacros))
{
    setWindowTitle(L(QStringLiteral("Settings")));
    setWindowModality(Qt::ApplicationModal);
    resize(984, 706);
    setMinimumSize(640, 420);

    QVBoxLayout *outer = new QVBoxLayout(this);
    outer->setContentsMargins(10, 10, 10, 10);
    outer->setSpacing(8);

    m_tabs = new QTabWidget(this);
    m_tabs->setUsesScrollButtons(true);
    if (QTabBar *bar = m_tabs->tabBar()) {
        bar->setElideMode(Qt::ElideRight);
        bar->setExpanding(false);
        bar->setUsesScrollButtons(true);
        bar->setDocumentMode(false);
        // 0.5.78-lab5: keep all Settings tabs visible on compact/fullscreen
        // layouts.  The global cockpit stylesheet is intentionally roomy, but
        // the long tab labels were clipping the rightmost tab on 1366px-wide
        // desktops.  Reduce horizontal chrome without changing label text.
        bar->setStyleSheet(QStringLiteral("QTabBar::tab { min-width: 72px; padding-left: 5px; padding-right: 5px; margin-right: 0px; }"));
    }
    outer->addWidget(m_tabs, 1);

    // Settings opened in about 1.5 s because every heavy page was constructed
    // before the dialog became visible.  Keep the everyday pages immediate and
    // lazily build the heavy pages only when the user actually opens them.
    // collectSettings() already preserves m_initialSettings for pages that were
    // never built, so closing Settings no longer commits blank/default data for
    // deferred pages.
    auto shouldBuildNow = [initialPage](InitialPage tabPage) {
        if (tabPage == InitialPage::UserQthMacros ||
            tabPage == InitialPage::AudioPtt ||
            tabPage == InitialPage::Logbook) {
            return true;
        }
        if (tabPage == initialPage) {
            return true;
        }
        if (tabPage == InitialPage::AudioPtt && initialPage == InitialPage::RadioCat) {
            return true;
        }
        if (tabPage == InitialPage::Logbook && initialPage == InitialPage::Appearance) {
            return true;
        }
        return false;
    };

    addSettingsTab(InitialPage::UserQthMacros, L(QStringLiteral("User / QTH / Macros")), shouldBuildNow(InitialPage::UserQthMacros));
    addSettingsTab(InitialPage::AudioPtt, L(QStringLiteral("Audio / PTT / CAT")), shouldBuildNow(InitialPage::AudioPtt));
    addSettingsTab(InitialPage::Logbook, L(QStringLiteral("Logbook / FT colours")), shouldBuildNow(InitialPage::Logbook));
    addSettingsTab(InitialPage::QrzAccount, QStringLiteral("QRZ.com"), shouldBuildNow(InitialPage::QrzAccount));
    addSettingsTab(InitialPage::FtDecoder, QStringLiteral("FT8 / FT4"), shouldBuildNow(InitialPage::FtDecoder));
    addSettingsTab(InitialPage::Rotator, L(QStringLiteral("Rotator")), shouldBuildNow(InitialPage::Rotator));
    addSettingsTab(InitialPage::Scheduler, L(QStringLiteral("Scheduler")), shouldBuildNow(InitialPage::Scheduler));
    addSettingsTab(InitialPage::SoundCardCalibration, L(QStringLiteral("Soundcard calibration")), shouldBuildNow(InitialPage::SoundCardCalibration));
    addSettingsTab(InitialPage::Diagnostics, L(QStringLiteral("Diagnostics")), shouldBuildNow(InitialPage::Diagnostics));

    connect(m_tabs, &QTabWidget::currentChanged, this, [this](int index) {
        ensureSettingsTabBuilt(index);
    });

    m_buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    m_buttons->setCenterButtons(false);
    auto tuneBottomButton = [](QPushButton *button) {
        if (button == nullptr) return;
        button->setMinimumSize(QSize(112, 34));
        button->setSizePolicy(QSizePolicy::MinimumExpanding, QSizePolicy::Fixed);
        QFont f = button->font();
        f.setPointSizeF(qMax(10.0, f.pointSizeF() + 1.0));
        f.setBold(true);
        button->setFont(f);
    };
    if (QPushButton *ok = m_buttons->button(QDialogButtonBox::Ok)) {
        ok->setText(L(QStringLiteral("OK")));
        tuneBottomButton(ok);
    }
    if (QPushButton *cancel = m_buttons->button(QDialogButtonBox::Cancel)) {
        cancel->setText(L(QStringLiteral("Cancel")));
        tuneBottomButton(cancel);
    }
    connect(m_buttons, &QDialogButtonBox::accepted, this, &AppSettingsDialog::accept);
    connect(m_buttons, &QDialogButtonBox::rejected, this, &AppSettingsDialog::reject);
    outer->addWidget(m_buttons);

    setInitialPage(initialPage);
}

void AppSettingsDialog::prepareEmbeddedDialog(QDialog *dialog)
{
    if (dialog == nullptr) {
        return;
    }

    // These pages are QDialog classes reused as widgets.  They must not receive
    // the top-level cockpit dialog chrome: the title bar/close button looked like
    // a red group collapse control and could hide the embedded page.
    dialog->setProperty("cockpitEmbeddedDialog", true);
    dialog->setProperty("cockpitDialog", false);
    dialog->setProperty("cockpitInstrumentFrame", false);
    dialog->setWindowFlags(Qt::Widget);
    dialog->setModal(false);
    dialog->setMinimumSize(0, 0);
    dialog->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

    const QList<QFrame *> oldChromeBars = dialog->findChildren<QFrame *>(QStringLiteral("cockpitTitleBar"));
    for (QFrame *bar : oldChromeBars) {
        if (bar != nullptr) {
            bar->hide();
            bar->setParent(nullptr);
            bar->deleteLater();
        }
    }
    const QList<QWidget *> oldBezels = dialog->findChildren<QWidget *>(QStringLiteral("cockpitBezelOverlay"));
    for (QWidget *bezel : oldBezels) {
        if (bezel != nullptr) {
            bezel->hide();
            bezel->setParent(nullptr);
            bezel->deleteLater();
        }
    }

    compactEmbeddedSettingsWidgets(dialog);

    const QList<QDialogButtonBox *> buttonBoxes = dialog->findChildren<QDialogButtonBox *>();
    for (QDialogButtonBox *box : buttonBoxes) {
        if (box != nullptr) {
            box->hide();
        }
    }
}

QWidget *AppSettingsDialog::embedDialogPage(QDialog *dialog)
{
    QWidget *page = new QWidget(this);
    QVBoxLayout *layout = new QVBoxLayout(page);
    layout->setContentsMargins(12, 10, 12, 10);
    layout->setSpacing(8);

    if (dialog == nullptr) {
        layout->addStretch(1);
        return page;
    }

    // Qt hides widgets when their window flags are changed.  These settings
    // pages are real QDialog classes reused as child widgets inside the unified
    // Settings dialog; after converting them to Qt::Widget they must be
    // re-parented to the tab page and explicitly shown, otherwise some pages
    // (notably User / QTH / Macros on Windows/Linux builds) can appear as an
    // empty white tab even though the dialog was constructed correctly.
    dialog->setParent(page);
    prepareEmbeddedDialog(dialog);
    layout->addWidget(dialog, 1);
    dialog->show();
    QScrollArea *scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    layout->setSizeConstraint(QLayout::SetMinAndMaxSize);
    scroll->setWidget(page);
    return scroll;
}

QWidget *AppSettingsDialog::makeDeferredSettingsPage(const QString &title)
{
    QWidget *page = new QWidget(this);
    QVBoxLayout *layout = new QVBoxLayout(page);
    layout->setContentsMargins(18, 18, 18, 18);
    layout->setSpacing(10);
    layout->addStretch(1);

    QLabel *label = new QLabel(L(QStringLiteral("This Settings page will be loaded when selected.")), page);
    label->setAlignment(Qt::AlignCenter);
    label->setWordWrap(true);
    label->setProperty("cockpitDeferredSettingsPage", true);
    QFont font = label->font();
    font.setPointSizeF(qMax(10.0, font.pointSizeF() + 1.0));
    label->setFont(font);
    layout->addWidget(label);

    QLabel *name = new QLabel(title, page);
    name->setAlignment(Qt::AlignCenter);
    name->setProperty("cockpitDeferredSettingsPageTitle", true);
    QFont titleFont = name->font();
    titleFont.setBold(true);
    titleFont.setPointSizeF(qMax(11.0, titleFont.pointSizeF() + 2.0));
    name->setFont(titleFont);
    layout->addWidget(name);

    layout->addStretch(1);
    return page;
}

QWidget *AppSettingsDialog::buildSettingsPage(InitialPage page)
{
    switch (page) {
    case InitialPage::UserQthMacros:
        return makeUserQthMacrosPage();
    case InitialPage::AudioPtt:
    case InitialPage::RadioCat:
        return makeAudioCatPage();
    case InitialPage::Logbook:
    case InitialPage::Appearance:
        return makeLogbookPage();
    case InitialPage::Rotator:
        m_rotatorPage = makeRotatorPage();
        applyStoredRotatorConnectionStatuses();
        return m_rotatorPage;
    case InitialPage::QrzAccount:
        return makeQrzAccountPage();
    case InitialPage::Diagnostics:
        return makeDiagnosticsPage();
    case InitialPage::FtDecoder:
        return makeFtDecoderPage();
    case InitialPage::Scheduler:
        m_schedulerPage = new BandSchedulerDialog(m_initialSchedulerEntries,
                                                  m_schedulerTranslator,
                                                  this);
        hideEmbeddedIntroLabels(m_schedulerPage);
        return embedDialogPage(m_schedulerPage);
    case InitialPage::SoundCardCalibration:
        m_calibrationPage = new SoundCardCalibrationDialog(m_initialSettings, this);
        m_calibrationPage->setTextTranslator([this](const QString &source) { return L(source); });
        return embedDialogPage(m_calibrationPage);
    }
    return makeDeferredSettingsPage(L(QStringLiteral("Settings")));
}

int AppSettingsDialog::addSettingsTab(InitialPage page, const QString &title, bool buildNow)
{
    QWidget *widget = buildNow ? buildSettingsPage(page) : makeDeferredSettingsPage(title);
    const int index = m_tabs != nullptr ? m_tabs->addTab(widget, title) : -1;
    if (!buildNow && index >= 0) {
        m_deferredSettingsTabs.insert(index, page);
    }
    return index;
}

void AppSettingsDialog::ensureSettingsTabBuilt(int index)
{
    if (m_tabs == nullptr || !m_deferredSettingsTabs.contains(index)) {
        return;
    }

    const InitialPage page = m_deferredSettingsTabs.take(index);
    const QString tabText = m_tabs->tabText(index);
    const QIcon tabIcon = m_tabs->tabIcon(index);
    QWidget *oldPage = m_tabs->widget(index);

    QSignalBlocker blocker(m_tabs);
    m_tabs->removeTab(index);
    if (oldPage != nullptr) {
        oldPage->deleteLater();
    }

    QWidget *newPage = buildSettingsPage(page);
    m_tabs->insertTab(index, newPage, tabIcon, tabText);
    m_tabs->setCurrentIndex(index);
}

QWidget *AppSettingsDialog::makeQrzAccountPage()
{
    auto *page = new QWidget(this);
    page->setObjectName(QStringLiteral("qrzAccountSettings"));
    auto *layout = new QVBoxLayout(page);
    auto *group = new QGroupBox(QStringLiteral("QRZ.com"), page);
    auto *form = new QFormLayout(group);
    m_editQrzUsername = new QLineEdit(m_initialSettings.qrzUsername, group);
    m_editQrzUsername->setObjectName(QStringLiteral("qrzUsername"));
    m_editQrzPassword = new QLineEdit(m_initialSettings.qrzPassword, group);
    m_editQrzPassword->setObjectName(QStringLiteral("qrzPassword"));
    m_editQrzPassword->setEchoMode(QLineEdit::Password);
    form->addRow(L(QStringLiteral("Username")), m_editQrzUsername);
    form->addRow(L(QStringLiteral("Password")), m_editQrzPassword);
    auto *info = new QLabel(L(QStringLiteral("The account is saved in the local profile and reused after restart. QRZ XML access is required for complete station data.")), group);
    info->setWordWrap(true);
    form->addRow(info);
    layout->addWidget(group);
    layout->addStretch();
    return page;
}

QWidget *AppSettingsDialog::makeFtDecoderPage()
{
    auto *page = new QWidget(this);
    auto *layout = new QVBoxLayout(page);
    auto *gpuGroup = new QGroupBox(QStringLiteral("FT8 / FT4 GPU"), page);
    auto *gpuForm = new QFormLayout(gpuGroup);
    m_chkFtGpuDecode = new QCheckBox(L(QStringLiteral("Try GPU FT8/FT4 decoding (experimental, all bands)")), gpuGroup);
    m_chkFtGpuDecode->setObjectName(QStringLiteral("ftGpuDecodeEnabled"));
    m_chkFtGpuDecode->setChecked(m_initialSettings.ftGpuDecodeEnabled);
    m_chkFtGpuDecode->setToolTip(L(QStringLiteral("Offloads symbol tone energies to OpenCL FP64. Checks CPU parity and total time, with automatic CPU fallback. Independent of drift compensation.")));
    gpuForm->addRow(m_chkFtGpuDecode);
    layout->addWidget(gpuGroup);
    auto *group = new QGroupBox(L(QStringLiteral("RX drift compensation")), page);
    auto *form = new QFormLayout(group);
    m_chkFtGpuSync = new QCheckBox(L(QStringLiteral("Try GPU drift sync (experimental, automatic CPU fallback)")), group);
    m_chkFtGpuSync->setObjectName(QStringLiteral("ftGpuSyncEnabled"));
    m_chkFtGpuSync->setChecked(m_initialSettings.ftGpuSyncEnabled);
    m_chkFtGpuSync->setToolTip(L(QStringLiteral("Requires an OpenCL GPU with double precision. The first batch checks CPU parity and total time; slower or failed devices keep the CPU path. Applies to drift recovery from 144 MHz.")));
    form->addRow(m_chkFtGpuSync);
    m_chkFtDriftRx = new QCheckBox(L(QStringLiteral("Recover drifting signals near the RX marker (experimental)")), group);
    m_chkFtDriftRx->setObjectName(QStringLiteral("ftDriftRxEnabled"));
    m_chkFtDriftRx->setChecked(m_initialSettings.ftDriftRxEnabled);
    form->addRow(m_chkFtDriftRx);
    m_spinFtDriftMax = new QDoubleSpinBox(group);
    m_spinFtDriftMax->setObjectName(QStringLiteral("ftDriftMaxHzPerSec"));
    m_spinFtDriftMax->setRange(0.25, 20.0);
    m_spinFtDriftMax->setDecimals(2);
    m_spinFtDriftMax->setSingleStep(0.25);
    m_spinFtDriftMax->setSuffix(QStringLiteral(" Hz/s"));
    m_spinFtDriftMax->setValue(m_initialSettings.ftDriftMaxHzPerSec);
    m_spinFtDriftMax->setEnabled(m_chkFtDriftRx->isChecked());
    connect(m_chkFtDriftRx, &QCheckBox::toggled, m_spinFtDriftMax, &QWidget::setEnabled);
    form->addRow(L(QStringLiteral("Maximum drift (±)")), m_spinFtDriftMax);
    auto *info = new QLabel(L(QStringLiteral("Select the signal with the RX marker. This option helps decode it when its frequency changes during reception. You control the transmit frequency. Results appear in the runtime log.")), group);
    info->setWordWrap(true);
    form->addRow(info);
    auto *bands = new QLabel(L(QStringLiteral("Active only at 144 MHz and above, up to ±20 Hz/s. Uses CAT frequency, or the selected band without CAT. Keep the entire drifting signal inside the receiver passband.")), group);
    bands->setWordWrap(true);
    form->addRow(bands);
    layout->addWidget(group);
    layout->addStretch();
    return page;
}

QWidget *AppSettingsDialog::makeUserQthMacrosPage()
{
    QWidget *page = new QWidget(this);
    QVBoxLayout *mainLayout = new QVBoxLayout(page);
    mainLayout->setContentsMargins(12, 10, 12, 10);
    mainLayout->setSpacing(8);

    QVBoxLayout *splitLayout = new QVBoxLayout();
    splitLayout->setContentsMargins(0, 0, 0, 0);
    splitLayout->setSpacing(12);
    mainLayout->addLayout(splitLayout, 1);

    auto makeLineEdit = [](QWidget *parent, const QString &placeholder) {
        QLineEdit *edit = new QLineEdit(parent);
        edit->setMinimumHeight(28);
        edit->setMinimumWidth(170);
        edit->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        edit->setPlaceholderText(MadModemI18n::placeholder(placeholder));
        return edit;
    };

    auto makeFieldLabel = [](QWidget *parent, const QString &text) {
        QLabel *label = new QLabel(text, parent);
        label->setMinimumWidth(145);
        label->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        return label;
    };

    auto makeTokenLabel = [](QWidget *parent, const QString &text) {
        QLabel *label = new QLabel(text, parent);
        label->setMinimumWidth(74);
        label->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        label->setTextInteractionFlags(Qt::TextSelectableByMouse);
        label->setProperty("mmRole", QStringLiteral("muted"));
        return label;
    };

    auto addVariableRow = [&](QGridLayout *grid,
                              int row,
                              const QString &labelText,
                              const QString &tokenText,
                              QLineEdit *editor,
                              QWidget *parent) {
        grid->addWidget(makeFieldLabel(parent, labelText), row, 0);
        grid->addWidget(makeTokenLabel(parent, tokenText), row, 1);
        grid->addWidget(editor, row, 2);
        grid->setRowMinimumHeight(row, 32);
    };

    QWidget *variablesContent = new QWidget;
    QVBoxLayout *variablesLayout = new QVBoxLayout(variablesContent);
    variablesLayout->setContentsMargins(8, 8, 8, 8);
    variablesLayout->setSpacing(8);

    QGroupBox *myStationGroup = new QGroupBox(L(QStringLiteral("User / station / QTH")), variablesContent);
    myStationGroup->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Maximum);
    QGridLayout *myStationGrid = new QGridLayout(myStationGroup);
    myStationGrid->setContentsMargins(10, 12, 10, 10);
    myStationGrid->setHorizontalSpacing(8);
    myStationGrid->setVerticalSpacing(5);
    myStationGrid->setColumnStretch(2, 1);

    m_editMyCallsign = makeLineEdit(myStationGroup, QStringLiteral("your callsign"));
    m_editMyName = makeLineEdit(myStationGroup, QStringLiteral("operator name"));
    m_editMyQth = makeLineEdit(myStationGroup, QStringLiteral("town / city"));
    m_editMyLocator = makeLineEdit(myStationGroup, QStringLiteral("Maidenhead locator, e.g. AA00aa"));
    m_editRig = makeLineEdit(myStationGroup, QStringLiteral("radio / SDR / transceiver"));
    m_editAntenna = makeLineEdit(myStationGroup, QStringLiteral("antenna description"));
    m_editPower = makeLineEdit(myStationGroup, QStringLiteral("power in watts"));

    m_editMyCallsign->setText(!m_initialSettings.textMyCallsign.trimmed().isEmpty()
                                  ? m_initialSettings.textMyCallsign
                                  : m_initialSettings.ft8MyCallsign);
    m_editMyName->setText(m_initialSettings.textMyName);
    m_editMyQth->setText(m_initialSettings.textMyQth);
    m_editMyLocator->setText(!m_initialSettings.textMyLocator.trimmed().isEmpty()
                                 ? m_initialSettings.textMyLocator
                                 : m_initialSettings.ft8MyGrid);
    m_editRig->setText(m_initialSettings.textRig);
    m_editAntenna->setText(m_initialSettings.textAntenna);
    m_editPower->setText(m_initialSettings.textPower);

    addVariableRow(myStationGrid, 0, L(QStringLiteral("My callsign")), QStringLiteral("{MYCALL}"), m_editMyCallsign, myStationGroup);
    addVariableRow(myStationGrid, 1, L(QStringLiteral("My name")), QStringLiteral("{MYNAME}"), m_editMyName, myStationGroup);
    addVariableRow(myStationGrid, 2, L(QStringLiteral("My QTH")), QStringLiteral("{MYQTH}"), m_editMyQth, myStationGroup);
    addVariableRow(myStationGrid, 3, L(QStringLiteral("Locator")), QStringLiteral("{LOC}"), m_editMyLocator, myStationGroup);
    addVariableRow(myStationGrid, 4, L(QStringLiteral("Rig")), QStringLiteral("{RIG}"), m_editRig, myStationGroup);
    addVariableRow(myStationGrid, 5, L(QStringLiteral("Antenna")), QStringLiteral("{ANT}"), m_editAntenna, myStationGroup);
    addVariableRow(myStationGrid, 6, L(QStringLiteral("Power")), QStringLiteral("{PWR}"), m_editPower, myStationGroup);

    QGroupBox *coordinatesGroup = new QGroupBox(L(QStringLiteral("Precise station coordinates")), variablesContent);
    coordinatesGroup->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Maximum);
    QGridLayout *coordinatesGrid = new QGridLayout(coordinatesGroup);
    coordinatesGrid->setContentsMargins(10, 12, 10, 10);
    coordinatesGrid->setHorizontalSpacing(8);
    coordinatesGrid->setVerticalSpacing(6);
    coordinatesGrid->setColumnStretch(1, 1);
    coordinatesGrid->setColumnStretch(3, 1);

    m_chkUsePreciseCoordinates = new QCheckBox(L(QStringLiteral("Use precise latitude/longitude instead of locator centre")), coordinatesGroup);
    m_chkUsePreciseCoordinates->setChecked(m_initialSettings.textMyCoordinatesEnabled);
    m_chkUsePreciseCoordinates->setToolTip(L(QStringLiteral("When enabled, rotator and map modules may use exact station coordinates instead of the approximate Maidenhead locator centre.")));

    m_spinMyLatitude = new QDoubleSpinBox(coordinatesGroup);
    m_spinMyLatitude->setRange(-90.0, 90.0);
    m_spinMyLatitude->setDecimals(6);
    m_spinMyLatitude->setSuffix(QStringLiteral(" °"));
    m_spinMyLatitude->setSingleStep(0.000100);
    m_spinMyLatitude->setValue(qBound(-90.0, m_initialSettings.textMyLatitudeDeg, 90.0));
    m_spinMyLatitude->setToolTip(L(QStringLiteral("Station latitude in decimal degrees. North is positive, south is negative.")));

    m_spinMyLongitude = new QDoubleSpinBox(coordinatesGroup);
    m_spinMyLongitude->setRange(-180.0, 180.0);
    m_spinMyLongitude->setDecimals(6);
    m_spinMyLongitude->setSuffix(QStringLiteral(" °"));
    m_spinMyLongitude->setSingleStep(0.000100);
    m_spinMyLongitude->setValue(qBound(-180.0, m_initialSettings.textMyLongitudeDeg, 180.0));
    m_spinMyLongitude->setToolTip(L(QStringLiteral("Station longitude in decimal degrees. East is positive, west is negative.")));

    auto updateCoordinateEditors = [this]() {
        const bool enabled = (m_chkUsePreciseCoordinates != nullptr && m_chkUsePreciseCoordinates->isChecked());
        if (m_spinMyLatitude != nullptr) m_spinMyLatitude->setEnabled(enabled);
        if (m_spinMyLongitude != nullptr) m_spinMyLongitude->setEnabled(enabled);
    };
    connect(m_chkUsePreciseCoordinates, &QCheckBox::toggled, this, [updateCoordinateEditors](bool) { updateCoordinateEditors(); });
    updateCoordinateEditors();

    coordinatesGrid->addWidget(m_chkUsePreciseCoordinates, 0, 0, 1, 4);
    coordinatesGrid->addWidget(new QLabel(L(QStringLiteral("Latitude")), coordinatesGroup), 1, 0);
    coordinatesGrid->addWidget(m_spinMyLatitude, 1, 1);
    coordinatesGrid->addWidget(new QLabel(L(QStringLiteral("Longitude")), coordinatesGroup), 1, 2);
    coordinatesGrid->addWidget(m_spinMyLongitude, 1, 3);

    QLabel *coordinatesHint = new QLabel(L(QStringLiteral("Leave disabled to derive the station position from the Maidenhead locator.")), coordinatesGroup);
    coordinatesHint->setWordWrap(true);
    coordinatesGrid->addWidget(coordinatesHint, 2, 0, 1, 4);

    QGroupBox *tokensGroup = new QGroupBox(L(QStringLiteral("Available tokens")), variablesContent);
    tokensGroup->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Maximum);
    QVBoxLayout *tokensLayout = new QVBoxLayout(tokensGroup);
    tokensLayout->setContentsMargins(10, 12, 10, 10);
    tokensLayout->setSpacing(5);
    QLabel *tokens = new QLabel(L(QStringLiteral("{MYCALL}, {MYNAME}, {MYQTH}, {LOC}, {CALL}, {NAME}, {QTH}, {RST}, {RIG}, {ANT}, {PWR}, {MODE}, {DATE}, {TIME}, {UTC}, {NL}.\n{NL} inserts a new line. Token names are case-insensitive.")),
                                tokensGroup);
    tokens->setWordWrap(true);
    tokens->setTextInteractionFlags(Qt::TextSelectableByMouse);
    tokensLayout->addWidget(tokens);

    variablesLayout->addWidget(myStationGroup);
    variablesLayout->addWidget(coordinatesGroup);
    variablesLayout->addWidget(tokensGroup);
    variablesLayout->addStretch(1);

    auto makeMacroEditors = [this, &makeLineEdit, &makeFieldLabel](int count, const QStringList &labels, const QStringList &texts,
                                   QList<QLineEdit *> &labelEdits, QList<QPlainTextEdit *> &textEdits) {
        auto *macrosContent = new QWidget;
        auto *macrosLayout = new QVBoxLayout(macrosContent);
        macrosLayout->setContentsMargins(8, 8, 8, 8);
        macrosLayout->setSpacing(8);
        labelEdits.clear();
        textEdits.clear();

        for (int i = 0; i < count; ++i) {
            QGroupBox *macroGroup = new QGroupBox(L(QStringLiteral("Macro %1")).arg(i + 1), macrosContent);
            macroGroup->setProperty("i18nSourceTitle", QStringLiteral("Macro %1"));
            macroGroup->setProperty("i18nTitleNumber", i + 1);
            macroGroup->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Maximum);
            QGridLayout *grid = new QGridLayout(macroGroup);
            grid->setContentsMargins(10, 12, 10, 10);
            grid->setHorizontalSpacing(8);
            grid->setVerticalSpacing(5);
            grid->setColumnStretch(1, 1);

            QLineEdit *labelEdit = makeLineEdit(macroGroup, QStringLiteral("button label %1").arg(i + 1));
            QPlainTextEdit *textEdit = new QPlainTextEdit(macroGroup);
            textEdit->setMinimumHeight(62);
            textEdit->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
            textEdit->setPlaceholderText(MadModemI18n::placeholder(QStringLiteral("Macro text with tokens, e.g. CQ CQ CQ de {MYCALL} {MYCALL} pse k")));

            labelEdit->setText(labels.value(i, L(QStringLiteral("Macro %1")).arg(i + 1)));
            textEdit->setPlainText(texts.value(i));

            labelEdits.append(labelEdit);
            textEdits.append(textEdit);

            QLabel *buttonLabel = makeFieldLabel(macroGroup, L(QStringLiteral("Button label")));
            QLabel *textLabel = makeFieldLabel(macroGroup, L(QStringLiteral("Macro text")));
            textLabel->setAlignment(Qt::AlignRight | Qt::AlignTop);

            grid->addWidget(buttonLabel, 0, 0);
            grid->addWidget(labelEdit, 0, 1);
            grid->addWidget(textLabel, 1, 0);
            grid->addWidget(textEdit, 1, 1);

            macrosLayout->addWidget(macroGroup);
        }

        macrosLayout->addStretch(1);
        return macrosContent;
    };

    QWidget *standardMacros = makeMacroEditors(6, m_initialSettings.textMacroLabels,
                                                m_initialSettings.textMacroTexts,
                                                m_macroLabelEdits, m_macroTextEdits);
    splitLayout->addWidget(variablesContent);
    if (m_contestMacros.labels.isEmpty()) {
        splitLayout->addWidget(standardMacros);
    } else {
        auto *macroTabs = new QTabWidget;
        macroTabs->setObjectName(QStringLiteral("textMacroBanks"));
        auto *contestMacros = makeMacroEditors(int(m_contestMacros.labels.size()), m_contestMacros.labels,
                                                m_contestMacros.texts, m_contestMacroLabelEdits,
                                                m_contestMacroTextEdits);
        auto *profileName = new QLabel(m_contestMacros.title, contestMacros);
        profileName->setTextFormat(Qt::PlainText);
        auto *contestLayout = static_cast<QVBoxLayout *>(contestMacros->layout());
        contestLayout->insertWidget(0, profileName);
        macroTabs->addTab(contestMacros, L(QStringLiteral("Contest macros")));
        macroTabs->addTab(standardMacros, L(QStringLiteral("Standard macros")));
        splitLayout->addWidget(macroTabs);
    }
    QScrollArea *scroll = new QScrollArea(this);
    scroll->setObjectName(QStringLiteral("userQthCombinedScroll"));
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    mainLayout->setSizeConstraint(QLayout::SetMinAndMaxSize);
    scroll->setWidget(page);
    return scroll;
}

QWidget *AppSettingsDialog::makeAudioCatPage()
{
    QScrollArea *scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    scroll->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);

    QWidget *holder = new QWidget(scroll);
    QVBoxLayout *layout = new QVBoxLayout(holder);
    layout->setContentsMargins(12, 10, 12, 10);
    layout->setSpacing(10);

    QGroupBox *audioGroup = new QGroupBox(L(QStringLiteral("Audio / PTT")), holder);
    audioGroup->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Maximum);
    QVBoxLayout *audioLayout = new QVBoxLayout(audioGroup);
    audioLayout->setContentsMargins(10, 8, 10, 10);
    audioLayout->setSpacing(0);
    m_audioPage = new AudioSettingsDialog(m_initialSettings, audioGroup);
    m_audioPage->setTextTranslator([this](const QString &source) { return L(source); });
    prepareEmbeddedDialog(m_audioPage);
    compactEmbeddedSettingsWidgets(m_audioPage);
    audioLayout->addWidget(m_audioPage);
    layout->addWidget(audioGroup);

    QGroupBox *catGroup = new QGroupBox(L(QStringLiteral("Radio / CAT")), holder);
    catGroup->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    QVBoxLayout *catLayout = new QVBoxLayout(catGroup);
    catLayout->setContentsMargins(10, 8, 10, 10);
    catLayout->setSpacing(0);
    m_rigPage = new RigControlSettingsDialog(m_initialSettings, catGroup);
    m_rigPage->setTextTranslator([this](const QString &source) { return L(source); });
    connect(m_rigPage, &RigControlSettingsDialog::catTestRequested,
            this, &AppSettingsDialog::catTestRequested);
    connect(m_rigPage, &RigControlSettingsDialog::pttTestRequested,
            this, &AppSettingsDialog::pttTestRequested);
    prepareEmbeddedDialog(m_rigPage);
    compactEmbeddedSettingsWidgets(m_rigPage);
    connect(m_audioPage, &AudioSettingsDialog::pttConfigurationChanged,
            m_rigPage, &RigControlSettingsDialog::setExternalPttConfiguration);
    const AppSettings audioSettings = m_audioPage->settings();
    m_rigPage->setExternalPttConfiguration(audioSettings.pttMethod, audioSettings.pttPortName);
    catLayout->addWidget(m_rigPage);
    layout->addWidget(catGroup);
    layout->addStretch(1);

    scroll->setWidget(holder);
    return scroll;
}

QWidget *AppSettingsDialog::makeLogbookPage()
{
    QScrollArea *scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    scroll->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);

    QWidget *holder = new QWidget(scroll);
    QVBoxLayout *layout = new QVBoxLayout(holder);
    layout->setContentsMargins(12, 10, 12, 10);
    layout->setSpacing(10);

    QVBoxLayout *topRow = new QVBoxLayout;
    topRow->setContentsMargins(0, 0, 0, 0);
    topRow->setSpacing(10);
    if (!m_defaultLogbookPath.isEmpty()) {
        auto *logbookGroup = new QGroupBox(L(QStringLiteral("Logbook file")), holder);
        logbookGroup->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Maximum);
        auto *logbookLayout = new QVBoxLayout(logbookGroup);
        logbookLayout->setContentsMargins(10, 8, 10, 10);
        logbookLayout->setSpacing(0);
        m_logbookPage = new LogbookSettingsDialog(m_currentLogbookPath, m_defaultLogbookPath, logbookGroup);
        m_logbookPage->setTextTranslator([this](const QString &source) { return L(source); });
        prepareEmbeddedDialog(m_logbookPage);
        compactEmbeddedSettingsWidgets(m_logbookPage);
        logbookLayout->addWidget(m_logbookPage);
        topRow->addWidget(logbookGroup, 1);
    }
    QWidget *appearancePanel = makeAppearancePage();
    appearancePanel->setParent(holder);
    appearancePanel->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Maximum);
    topRow->addWidget(appearancePanel, 1);
    layout->addLayout(topRow);

    QGroupBox *displayGroup = new QGroupBox(L(QStringLiteral("Logbook display")), holder);
    displayGroup->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Maximum);
    QVBoxLayout *displayLayout = new QVBoxLayout(displayGroup);
    displayLayout->setContentsMargins(10, 8, 10, 10);
    displayLayout->setSpacing(6);
    m_chkLogbookStrikeWorkedCalls = new QCheckBox(L(QStringLiteral("Strike through callsigns already worked")), displayGroup);
    m_chkLogbookStrikeWorkedCalls->setToolTip(L(QStringLiteral("Mark callsigns already present in the ADIF log with a strike-through line in RX/decode views.")));
    m_chkLogbookStrikeWorkedCalls->setChecked(m_initialSettings.logbookStrikeWorkedCalls);
    displayLayout->addWidget(m_chkLogbookStrikeWorkedCalls);
    layout->addWidget(displayGroup);

    QGroupBox *udpGroup = new QGroupBox(L(QStringLiteral("UDP QSO logging")), holder);
    udpGroup->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Maximum);
    QGridLayout *udpGrid = new QGridLayout(udpGroup);
    udpGrid->setContentsMargins(10, 8, 10, 10);
    udpGrid->setHorizontalSpacing(10);
    udpGrid->setVerticalSpacing(6);

    m_chkLogbookUdpEnabled = new QCheckBox(L(QStringLiteral("Send logged QSOs to UDP server")), udpGroup);
    m_chkLogbookUdpEnabled->setChecked(m_initialSettings.logbookUdpEnabled);
    udpGrid->addWidget(m_chkLogbookUdpEnabled, 0, 0, 1, 4);

    m_editLogbookUdpServer = new QLineEdit(udpGroup);
    m_editLogbookUdpServer->setText(m_initialSettings.logbookUdpServer.trimmed().isEmpty()
                                        ? QStringLiteral("127.0.0.1")
                                        : m_initialSettings.logbookUdpServer.trimmed());
    m_editLogbookUdpServer->setPlaceholderText(QStringLiteral("127.0.0.1"));
    m_editLogbookUdpServer->setToolTip(L(QStringLiteral("IP address of the logger application. Use 127.0.0.1 when it runs on this computer.")));

    m_spinLogbookUdpPort = new QSpinBox(udpGroup);
    m_spinLogbookUdpPort->setRange(1, 65535);
    m_spinLogbookUdpPort->setValue(qBound(1, m_initialSettings.logbookUdpPort, 65535));
    m_spinLogbookUdpPort->setToolTip(L(QStringLiteral("UDP destination port. WSJT-X/JTDX commonly use port 2237.")));

    udpGrid->addWidget(new QLabel(L(QStringLiteral("Server address")), udpGroup), 1, 0);
    udpGrid->addWidget(m_editLogbookUdpServer, 1, 1);
    udpGrid->addWidget(new QLabel(L(QStringLiteral("UDP port")), udpGroup), 1, 2);
    udpGrid->addWidget(m_spinLogbookUdpPort, 1, 3);
    udpGrid->setColumnStretch(1, 1);

    QLabel *udpInfo = new QLabel(L(QStringLiteral("Sends a WSJT-X/JTDX-compatible Logged ADIF message after the QSO has been saved locally.")), udpGroup);
    udpInfo->setWordWrap(true);
    udpInfo->setStyleSheet(QStringLiteral("color: palette(mid);"));
    udpGrid->addWidget(udpInfo, 2, 0, 1, 4);

    m_comboLogbookUdpFormat = new QComboBox(udpGroup);
    m_comboLogbookUdpFormat->addItems({QStringLiteral("CW/RTTY: QSO + ADIF"), QStringLiteral("CW/RTTY: QSO Logged (5)"), QStringLiteral("CW/RTTY: Logged ADIF (12)")});
    m_comboLogbookUdpFormat->setCurrentIndex(m_initialSettings.logbookUdpTextFormat);
    udpGrid->addWidget(m_comboLogbookUdpFormat, 3, 0, 1, 4);
    auto *probe = new QPushButton(uiText("udp_probe", "Send test"), udpGroup);
    auto *resultLabel = new QLabel(udpGroup);
    resultLabel->setWordWrap(true);
    resultLabel->setTextFormat(Qt::PlainText);
    udpGrid->addWidget(probe, 4, 0);
    udpGrid->addWidget(resultLabel, 4, 1, 1, 3);
    connect(probe, &QPushButton::clicked, this, [this, resultLabel] {
        const auto result = QsoUdpBroadcaster::sendProbe(m_editLogbookUdpServer->text(), static_cast<quint16>(m_spinLogbookUdpPort->value()));
        resultLabel->setText(result.ok ? uiText("udp_probe_sent", "Heartbeat sent. Check the receiving logger.") : result.error);
    });
    auto refreshUdpControls = [this](bool enabled) {
        if (m_comboLogbookUdpFormat) m_comboLogbookUdpFormat->setEnabled(enabled);
        if (m_editLogbookUdpServer != nullptr) m_editLogbookUdpServer->setEnabled(enabled);
        if (m_spinLogbookUdpPort != nullptr) m_spinLogbookUdpPort->setEnabled(enabled);
    };
    connect(m_chkLogbookUdpEnabled, &QCheckBox::toggled, this, refreshUdpControls);
    refreshUdpControls(m_chkLogbookUdpEnabled->isChecked());
    layout->addWidget(udpGroup);

    QGroupBox *decodeTableGroup = new QGroupBox(L(QStringLiteral("Decode table readability")), holder);
    decodeTableGroup->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Maximum);
    QGridLayout *decodeTableGrid = new QGridLayout(decodeTableGroup);
    decodeTableGrid->setContentsMargins(10, 8, 10, 10);
    decodeTableGrid->setHorizontalSpacing(10);
    decodeTableGrid->setVerticalSpacing(6);

    m_comboDecodeTablePreset = new QComboBox(decodeTableGroup);
    m_comboDecodeTablePreset->addItem(L(QStringLiteral("Custom")), QStringLiteral("custom"));
    m_comboDecodeTablePreset->addItem(L(QStringLiteral("Compact")), QStringLiteral("compact"));
    m_comboDecodeTablePreset->addItem(L(QStringLiteral("Normal")), QStringLiteral("normal"));
    m_comboDecodeTablePreset->addItem(L(QStringLiteral("Large")), QStringLiteral("large"));
    m_comboDecodeTablePreset->addItem(L(QStringLiteral("Low vision")), QStringLiteral("low_vision"));
    m_comboDecodeTablePreset->setToolTip(L(QStringLiteral("Choose a readability preset for FT/MSK/Q65 decode and message tables.")));

    m_comboDecodeTableFontFamily = new QComboBox(decodeTableGroup);
    m_comboDecodeTableFontFamily->setEditable(false);
    m_comboDecodeTableFontFamily->addItem(L(QStringLiteral("Use global UI font")), QString());
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    const QStringList decodeFamilies = QFontDatabase::families();
#else
    const QStringList decodeFamilies = QFontDatabase().families();
#endif
    for (const QString &family : decodeFamilies) {
        m_comboDecodeTableFontFamily->addItem(family, family);
    }
    const QString decodeFamily = m_initialSettings.decodeTableFontFamily.trimmed();
    if (decodeFamily.isEmpty()) {
        m_comboDecodeTableFontFamily->setCurrentIndex(0);
    } else {
        int decodeFontIndex = m_comboDecodeTableFontFamily->findText(decodeFamily, Qt::MatchFixedString);
        if (decodeFontIndex < 0) {
            m_comboDecodeTableFontFamily->insertItem(1, decodeFamily, decodeFamily);
            decodeFontIndex = 1;
        }
        m_comboDecodeTableFontFamily->setCurrentIndex(decodeFontIndex);
    }
    m_comboDecodeTableFontFamily->setToolTip(L(QStringLiteral("Font family used only by FT/MSK/Q65 decode tables. Use the global UI font to inherit the selected application font.")));

    m_spinDecodeTableFontSize = new QSpinBox(decodeTableGroup);
    m_spinDecodeTableFontSize->setRange(8, 18);
    m_spinDecodeTableFontSize->setSuffix(QStringLiteral(" pt"));
    m_spinDecodeTableFontSize->setValue(qBound(8, m_initialSettings.decodeTableFontPointSize, 18));
    m_spinDecodeTableFontSize->setToolTip(L(QStringLiteral("Font size used by FT/MSK/Q65 decode tables.")));

    m_spinDecodeTableRowHeight = new QSpinBox(decodeTableGroup);
    m_spinDecodeTableRowHeight->setRange(16, 48);
    m_spinDecodeTableRowHeight->setSuffix(QStringLiteral(" px"));
    m_spinDecodeTableRowHeight->setValue(qBound(16, m_initialSettings.decodeTableRowHeightPx, 48));
    m_spinDecodeTableRowHeight->setToolTip(L(QStringLiteral("Row height used by FT/MSK/Q65 decode tables. Lower values show more decodes at once.")));

    auto setPresetComboToCustom = [this]() {
        if (m_comboDecodeTablePreset == nullptr) return;
        if (m_comboDecodeTablePreset->currentData().toString() == QStringLiteral("custom")) return;
        const int customIndex = m_comboDecodeTablePreset->findData(QStringLiteral("custom"));
        if (customIndex >= 0) {
            m_comboDecodeTablePreset->setCurrentIndex(customIndex);
        }
    };
    auto applyDecodePreset = [this](const QString &preset) {
        if (preset == QStringLiteral("custom") || m_spinDecodeTableFontSize == nullptr ||
            m_spinDecodeTableRowHeight == nullptr || m_comboDecodeTableFontFamily == nullptr) {
            return;
        }
        int fontPt = 9;
        int rowPx = 20;
        if (preset == QStringLiteral("compact")) {
            fontPt = 8;
            rowPx = 16;
        } else if (preset == QStringLiteral("large")) {
            fontPt = 12;
            rowPx = 28;
        } else if (preset == QStringLiteral("low_vision")) {
            fontPt = 14;
            rowPx = 36;
        }
        const QSignalBlocker b1(m_spinDecodeTableFontSize);
        const QSignalBlocker b2(m_spinDecodeTableRowHeight);
        const QSignalBlocker b3(m_comboDecodeTableFontFamily);
        m_spinDecodeTableFontSize->setValue(fontPt);
        m_spinDecodeTableRowHeight->setValue(rowPx);
        m_comboDecodeTableFontFamily->setCurrentIndex(0);
    };
    connect(m_comboDecodeTablePreset, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this, applyDecodePreset](int) {
                if (m_comboDecodeTablePreset != nullptr) {
                    applyDecodePreset(m_comboDecodeTablePreset->currentData().toString());
                }
            });
    connect(m_spinDecodeTableFontSize, QOverload<int>::of(&QSpinBox::valueChanged), this,
            [setPresetComboToCustom](int) { setPresetComboToCustom(); });
    connect(m_spinDecodeTableRowHeight, QOverload<int>::of(&QSpinBox::valueChanged), this,
            [setPresetComboToCustom](int) { setPresetComboToCustom(); });
    connect(m_comboDecodeTableFontFamily, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [setPresetComboToCustom](int) { setPresetComboToCustom(); });

    auto deriveDecodePreset = [this]() -> QString {
        const QString stored = m_initialSettings.decodeTablePreset.trimmed().toLower();
        const QString family = m_initialSettings.decodeTableFontFamily.trimmed();
        const int fontPt = qBound(8, m_initialSettings.decodeTableFontPointSize, 18);
        const int rowPx = qBound(16, m_initialSettings.decodeTableRowHeightPx, 48);
        if (family.isEmpty()) {
            if (fontPt == 8 && rowPx == 16) return QStringLiteral("compact");
            if (fontPt == 9 && rowPx == 20) return QStringLiteral("normal");
            if (fontPt == 12 && rowPx == 28) return QStringLiteral("large");
            if (fontPt == 14 && rowPx == 36) return QStringLiteral("low_vision");
        }
        if (stored == QStringLiteral("compact") || stored == QStringLiteral("normal") ||
            stored == QStringLiteral("large") || stored == QStringLiteral("low_vision")) {
            return stored;
        }
        return QStringLiteral("custom");
    };
    const int presetIndex = m_comboDecodeTablePreset->findData(deriveDecodePreset());
    if (presetIndex >= 0) {
        const QSignalBlocker blocker(m_comboDecodeTablePreset);
        m_comboDecodeTablePreset->setCurrentIndex(presetIndex);
    }

    decodeTableGrid->addWidget(new QLabel(L(QStringLiteral("Preset")), decodeTableGroup), 0, 0);
    decodeTableGrid->addWidget(m_comboDecodeTablePreset, 0, 1, 1, 3);
    decodeTableGrid->addWidget(new QLabel(L(QStringLiteral("Decode font family")), decodeTableGroup), 1, 0);
    decodeTableGrid->addWidget(m_comboDecodeTableFontFamily, 1, 1, 1, 3);
    decodeTableGrid->addWidget(new QLabel(L(QStringLiteral("Font size")), decodeTableGroup), 2, 0);
    decodeTableGrid->addWidget(m_spinDecodeTableFontSize, 2, 1);
    decodeTableGrid->addWidget(new QLabel(L(QStringLiteral("Row height")), decodeTableGroup), 2, 2);
    decodeTableGrid->addWidget(m_spinDecodeTableRowHeight, 2, 3);
    decodeTableGrid->setColumnStretch(4, 1);
    layout->addWidget(decodeTableGroup);

    QWidget *colourEditor = makeFtColourEditor();
    colourEditor->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Minimum);
    layout->addWidget(colourEditor);
    layout->addStretch(1);

    fitSettingsButtons(holder);
    layout->setSizeConstraint(QLayout::SetMinAndMaxSize);
    scroll->setWidget(holder);
    return scroll;
}

QWidget *AppSettingsDialog::makeDiagnosticsPage()
{
    auto *holder=new QWidget(this);auto *layout=new QVBoxLayout(holder);
    layout->setContentsMargins(10,10,10,10);
    auto *diagnostics = new QGroupBox(L(QStringLiteral("Session diagnostics")), holder);
    auto *diagnosticLayout = new QVBoxLayout(diagnostics);
    m_chkSessionDiagnostics = new QCheckBox(L(QStringLiteral("Record complete session diagnostics to a file")), diagnostics);
    m_chkSessionDiagnostics->setObjectName("sessionDiagnosticsEnabled");
    m_chkSessionDiagnostics->setChecked(m_initialSettings.sessionDiagnosticsEnabled);
    diagnosticLayout->addWidget(m_chkSessionDiagnostics);
    auto *folderRow = new QHBoxLayout;
    m_editDiagnosticsFolder = new QLineEdit(diagnostics);
    m_editDiagnosticsFolder->setObjectName("sessionDiagnosticsFolder");
    m_editDiagnosticsFolder->setReadOnly(true);
    m_editDiagnosticsFolder->setText(m_initialSettings.sessionDiagnosticsFolder.isEmpty()?SessionDiagnostics::defaultFolder():m_initialSettings.sessionDiagnosticsFolder);
    auto *browse = new QPushButton("...", diagnostics);
    auto *open = new QPushButton(L(QStringLiteral("Open log folder")), diagnostics);
    folderRow->addWidget(m_editDiagnosticsFolder,1);folderRow->addWidget(browse);folderRow->addWidget(open);
    diagnosticLayout->addLayout(folderRow);
    connect(browse,&QPushButton::clicked,this,[this]{
        const QString folder=QFileDialog::getExistingDirectory(this,L(QStringLiteral("Session diagnostics")),m_editDiagnosticsFolder->text());
        if(!folder.isEmpty())m_editDiagnosticsFolder->setText(folder);
    });
    auto *diagnosticHint = new QLabel(L(QStringLiteral("Records audio timing, decoder attempts, messages, CAT, TX and UI events. Saved directly as compressed .jsonl.gz without omitting events. Audio samples use the separate WAV recorder. Changes apply with OK.")), diagnostics);
    diagnosticHint->setWordWrap(true);diagnosticLayout->addWidget(diagnosticHint);
    auto *diagnosticStatus = new QLabel(diagnostics);diagnosticStatus->setObjectName("sessionDiagnosticsStatus");diagnosticStatus->setWordWrap(true);diagnosticLayout->addWidget(diagnosticStatus);
    diagnosticStatus->setTextFormat(Qt::PlainText);
    diagnosticStatus->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
    connect(open,&QPushButton::clicked,this,[this,diagnosticStatus]{
        const QString folder=m_editDiagnosticsFolder->text();
        if(!QDir(folder).exists())diagnosticStatus->setText(L(QStringLiteral("Folder does not exist yet.")));
        else if(!QDesktopServices::openUrl(QUrl::fromLocalFile(folder)))diagnosticStatus->setText(L(QStringLiteral("Unable to open log folder.")));
    });
    auto updateDiagnosticStatus=[this,diagnosticStatus]{
        auto &log=SessionDiagnostics::instance();
        QString text=log.enabled()?L(QStringLiteral("Recording: %1")).arg(log.path()):L(QStringLiteral("Logging is disabled."));
        if(!log.enabled()&&!log.path().isEmpty())text+="\n"+L(QStringLiteral("Last file: %1")).arg(log.path());
        if(!log.error().isEmpty())text+="\n"+log.error();
        if(log.lost()>0)text+="\n"+L(QStringLiteral("Events lost: %1. Log is incomplete.")).arg(log.lost());
        diagnosticStatus->setText(text);
    };
    auto *statusTimer=new QTimer(diagnostics);connect(statusTimer,&QTimer::timeout,diagnostics,updateDiagnosticStatus);statusTimer->start(500);updateDiagnosticStatus();
    layout->addWidget(diagnostics);
    layout->addStretch(1);return holder;
}

QWidget *AppSettingsDialog::makeAppearancePage()
{
    QWidget *holder = new QWidget(this);
    auto *layout = new QVBoxLayout(holder);
    layout->setContentsMargins(10, 10, 10, 10);
    layout->setSpacing(10);

    QGroupBox *themeGroup = new QGroupBox(L(QStringLiteral("General UI theme")), holder);
    auto *themeGrid = new QGridLayout(themeGroup);
    themeGrid->setColumnStretch(1, 1);

    m_comboUiTheme = new QComboBox(themeGroup);
    m_comboUiTheme->addItem(L(QStringLiteral("Avionica")), QStringLiteral("avionica"));
    m_comboUiTheme->addItem(L(QStringLiteral("Qt Default")), QStringLiteral("qt_default"));
    m_comboUiTheme->addItem(L(QStringLiteral("Hacker Green")), QStringLiteral("hacker_green"));
    m_comboUiTheme->addItem(L(QStringLiteral("Classic Dark")), QStringLiteral("classic_dark"));
    m_comboUiTheme->addItem(L(QStringLiteral("High Contrast")), QStringLiteral("high_contrast"));
    m_comboUiTheme->addItem(QStringLiteral("YA-NEC (IC8TEM)"), QStringLiteral("ya_nec"));
    const int themeIndex = m_comboUiTheme->findData(m_initialSettings.uiTheme.trimmed().isEmpty()
                                                        ? QStringLiteral("avionica")
                                                        : m_initialSettings.uiTheme.trimmed().toLower());
    m_comboUiTheme->setCurrentIndex(themeIndex >= 0 ? themeIndex : 0);
    m_comboUiTheme->setToolTip(L(QStringLiteral("Select the global MadModem colour palette.")));

    m_chkUiUseThemeFont = new QCheckBox(L(QStringLiteral("Use theme default font")), themeGroup);
    m_chkUiUseThemeFont->setChecked(m_initialSettings.uiUseThemeFont);
    m_chkUiUseThemeFont->setToolTip(L(QStringLiteral("When enabled, each theme applies its recommended UI font. Disable it to choose a custom font family and size.")));

    m_comboUiFontFamily = new QComboBox(themeGroup);
    m_comboUiFontFamily->setEditable(false);
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    const QStringList families = QFontDatabase::families();
#else
    const QStringList families = QFontDatabase().families();
#endif
    for (const QString &family : families) {
        m_comboUiFontFamily->addItem(family, family);
    }
    QString initialFamily = m_initialSettings.uiFontFamily.trimmed();
    if (initialFamily.isEmpty()) {
        initialFamily = QApplication::font().family();
    }
    int fontIndex = m_comboUiFontFamily->findText(initialFamily, Qt::MatchFixedString);
    if (fontIndex < 0) {
        m_comboUiFontFamily->insertItem(0, initialFamily, initialFamily);
        fontIndex = 0;
    }
    m_comboUiFontFamily->setCurrentIndex(fontIndex);
    m_comboUiFontFamily->setToolTip(L(QStringLiteral("Global font family for labels, buttons, tabs and settings pages when theme default font is disabled.")));

    m_spinUiFontSize = new QSpinBox(themeGroup);
    m_spinUiFontSize->setRange(8, 24);
    m_spinUiFontSize->setSuffix(QStringLiteral(" pt"));
    m_spinUiFontSize->setValue(qBound(8, m_initialSettings.uiFontPointSize, 24));
    m_spinUiFontSize->setToolTip(L(QStringLiteral("Global UI font size. Use a larger value when controls or labels are difficult to read.")));

    auto updateFontOverrideEnabled = [this]() {
        const bool custom = (m_chkUiUseThemeFont == nullptr || !m_chkUiUseThemeFont->isChecked());
        if (m_comboUiFontFamily != nullptr) m_comboUiFontFamily->setEnabled(custom);
        if (m_spinUiFontSize != nullptr) m_spinUiFontSize->setEnabled(custom);
    };
    connect(m_chkUiUseThemeFont, &QCheckBox::toggled, this, [updateFontOverrideEnabled](bool) { updateFontOverrideEnabled(); });
    updateFontOverrideEnabled();

    QPushButton *reset = new QPushButton(L(QStringLiteral("Reset theme defaults")), themeGroup);
    reset->setToolTip(L(QStringLiteral("Restore Avionica theme and theme-managed font settings.")));
    connect(reset, &QPushButton::clicked, this, [this, updateFontOverrideEnabled]() {
        if (m_comboUiTheme != nullptr) {
            const int idx = m_comboUiTheme->findData(QStringLiteral("avionica"));
            if (idx >= 0) m_comboUiTheme->setCurrentIndex(idx);
        }
        if (m_chkUiUseThemeFont != nullptr) m_chkUiUseThemeFont->setChecked(true);
        if (m_spinUiFontSize != nullptr) m_spinUiFontSize->setValue(10);
        updateFontOverrideEnabled();
    });

    themeGrid->addWidget(new QLabel(L(QStringLiteral("Theme")), themeGroup), 0, 0);
    themeGrid->addWidget(m_comboUiTheme, 0, 1, 1, 2);
    themeGrid->addWidget(m_chkUiUseThemeFont, 1, 0, 1, 3);
    themeGrid->addWidget(new QLabel(L(QStringLiteral("Font family")), themeGroup), 2, 0);
    themeGrid->addWidget(m_comboUiFontFamily, 2, 1, 1, 2);
    themeGrid->addWidget(new QLabel(L(QStringLiteral("Font size")), themeGroup), 3, 0);
    themeGrid->addWidget(m_spinUiFontSize, 3, 1);
    themeGrid->addWidget(reset, 4, 0, 1, 3);

    QLabel *hint = new QLabel(L(QStringLiteral("Theme changes are applied after closing Settings with OK. Some window chrome details may require restarting MadModem.")), holder);
    hint->setWordWrap(true);
    hint->setStyleSheet(QStringLiteral("font-style: italic;"));


    layout->addWidget(themeGroup);
    layout->addWidget(hint);
    layout->addStretch(1);
    return holder;
}

QWidget *AppSettingsDialog::makeFtColourEditor()
{
    QGroupBox *group = new QGroupBox(L(QStringLiteral("FT4 / FT8 decode highlighting")), this);
    QGridLayout *grid = new QGridLayout(group);
    grid->setContentsMargins(10, 10, 10, 10);
    grid->setHorizontalSpacing(12);
    grid->setVerticalSpacing(8);

    auto addRow = [this, grid](int row,
                               const QString &label,
                               ColourButton *background,
                               const QString &backgroundValue,
                               ColourButton *foreground,
                               const QString &foregroundValue) {
        QLabel *caption = new QLabel(L(label), grid->parentWidget());
        caption->setMinimumWidth(190);
        grid->addWidget(caption, row, 0);

        QLabel *bgLabel = new QLabel(L(QStringLiteral("Background")), grid->parentWidget());
        grid->addWidget(bgLabel, row, 1);
        background->title = label + QStringLiteral(" — ") + QStringLiteral("Background");
        background->value = colourName(colourFromString(backgroundValue, QColor(Qt::white)), backgroundValue);
        background->button = new QPushButton(grid->parentWidget());
        background->button->setMinimumWidth(110);
        setColourButton(background->button, colourFromString(background->value, QColor(Qt::white)));
        connect(background->button, &QPushButton::clicked, this, [this, background]() { chooseColour(background); });
        grid->addWidget(background->button, row, 2);

        QLabel *fgLabel = new QLabel(L(QStringLiteral("Text")), grid->parentWidget());
        grid->addWidget(fgLabel, row, 3);
        foreground->title = label + QStringLiteral(" — ") + QStringLiteral("Text");
        foreground->value = colourName(colourFromString(foregroundValue, QColor(Qt::black)), foregroundValue);
        foreground->button = new QPushButton(grid->parentWidget());
        foreground->button->setMinimumWidth(110);
        setColourButton(foreground->button, colourFromString(foreground->value, QColor(Qt::black)));
        connect(foreground->button, &QPushButton::clicked, this, [this, foreground]() { chooseColour(foreground); });
        grid->addWidget(foreground->button, row, 4);
    };

    addRow(0, QStringLiteral("My call in message"),
           &m_colourMyCallBg, m_initialSettings.ftHighlightMyCallBackground,
           &m_colourMyCallFg, m_initialSettings.ftHighlightMyCallForeground);
    addRow(1, QStringLiteral("CQ message"),
           &m_colourCqBg, m_initialSettings.ftHighlightCqBackground,
           &m_colourCqFg, m_initialSettings.ftHighlightCqForeground);
    addRow(2, QStringLiteral("Worked before"),
           &m_colourWorkedBg, m_initialSettings.ftHighlightWorkedBackground,
           &m_colourWorkedFg, m_initialSettings.ftHighlightWorkedForeground);
    addRow(3, QStringLiteral("Local TX row"),
           &m_colourTxBg, m_initialSettings.ftHighlightTxBackground,
           &m_colourTxFg, m_initialSettings.ftHighlightTxForeground);

    m_chkHighlightNewCountry = new QCheckBox(L(QStringLiteral("Highlight new DXCC countries with a red row outline")), group);
    m_chkHighlightNewCountry->setChecked(m_initialSettings.ftHighlightNewCountryEnabled);
    grid->addWidget(m_chkHighlightNewCountry, 4, 0, 1, 5);

    m_chkWatchListIcon = new QCheckBox(L(QStringLiteral("Show alert icon for calls in watch list")), group);
    m_chkWatchListIcon->setChecked(m_initialSettings.ftWatchListIconEnabled);
    grid->addWidget(m_chkWatchListIcon, 5, 0, 1, 5);

    QLabel *blackLabel = new QLabel(L(QStringLiteral("Blacklist calls")), group);
    m_editFtBlacklist = new QPlainTextEdit(group);
    m_editFtBlacklist->setPlainText(callsToText(m_initialSettings.ftBlacklistCalls));
    m_editFtBlacklist->setPlaceholderText(L(QStringLiteral("one callsign per line; hidden from FT traffic and ignored by Evil Auto QSO")));
    m_editFtBlacklist->setMinimumHeight(78);
    m_editFtBlacklist->setMaximumHeight(96);
    grid->addWidget(blackLabel, 6, 0);
    grid->addWidget(m_editFtBlacklist, 6, 1, 1, 4);

    QLabel *watchLabel = new QLabel(L(QStringLiteral("Watch-list calls")), group);
    m_editFtWatchList = new QPlainTextEdit(group);
    m_editFtWatchList->setPlainText(callsToText(m_initialSettings.ftWatchListCalls));
    m_editFtWatchList->setPlaceholderText(L(QStringLiteral("one callsign per line; rows get an alert icon")));
    m_editFtWatchList->setMinimumHeight(78);
    m_editFtWatchList->setMaximumHeight(96);
    grid->addWidget(watchLabel, 7, 0);
    grid->addWidget(m_editFtWatchList, 7, 1, 1, 4);

    QLabel *autoPolicyLabel = new QLabel(L(QStringLiteral("Evil Auto QSO duplicate policy")), group);
    m_cmbAutoQsoDuplicatePolicy = new QComboBox(group);
    m_cmbAutoQsoDuplicatePolicy->addItem(L(QStringLiteral("Answer all non-blacklisted CQs")), QStringLiteral("none"));
    m_cmbAutoQsoDuplicatePolicy->addItem(L(QStringLiteral("Exclude calls already in log")), QStringLiteral("never_worked"));
    m_cmbAutoQsoDuplicatePolicy->addItem(L(QStringLiteral("Exclude calls worked in the last period")), QStringLiteral("recent"));
    int policyIndex = m_cmbAutoQsoDuplicatePolicy->findData(m_initialSettings.ftAutoQsoDuplicatePolicy);
    m_cmbAutoQsoDuplicatePolicy->setCurrentIndex(policyIndex >= 0 ? policyIndex : 1);
    m_spinAutoQsoRecentHours = new QSpinBox(group);
    m_spinAutoQsoRecentHours->setRange(1, 168);
    m_spinAutoQsoRecentHours->setSuffix(QStringLiteral(" h"));
    m_spinAutoQsoRecentHours->setValue(qBound(1, m_initialSettings.ftAutoQsoRecentHours, 168));
    grid->addWidget(autoPolicyLabel, 8, 0);
    grid->addWidget(m_cmbAutoQsoDuplicatePolicy, 8, 1, 1, 3);
    grid->addWidget(m_spinAutoQsoRecentHours, 8, 4);

    QLabel *cqRepeatLabel = new QLabel(L(QStringLiteral("CQ retry count")), group);
    m_spinCqRepeatCount = new QSpinBox(group);
    m_spinCqRepeatCount->setRange(1, 99);
    m_spinCqRepeatCount->setValue(qBound(1, m_initialSettings.ft8CqRepeatCount, 99));
    grid->addWidget(cqRepeatLabel, 9, 0);
    grid->addWidget(m_spinCqRepeatCount, 9, 1);


    QPushButton *reset = new QPushButton(L(QStringLiteral("Reset highlight colours")), group);
    connect(reset, &QPushButton::clicked, this, [this]() {
        const AppSettings defaults;
        m_colourMyCallBg.value = defaults.ftHighlightMyCallBackground;
        m_colourMyCallFg.value = defaults.ftHighlightMyCallForeground;
        m_colourCqBg.value = defaults.ftHighlightCqBackground;
        m_colourCqFg.value = defaults.ftHighlightCqForeground;
        m_colourWorkedBg.value = defaults.ftHighlightWorkedBackground;
        m_colourWorkedFg.value = defaults.ftHighlightWorkedForeground;
        m_colourTxBg.value = defaults.ftHighlightTxBackground;
        m_colourTxFg.value = defaults.ftHighlightTxForeground;
        const QList<ColourButton *> entries = {&m_colourMyCallBg, &m_colourMyCallFg,
                                               &m_colourCqBg, &m_colourCqFg,
                                               &m_colourWorkedBg, &m_colourWorkedFg,
                                               &m_colourTxBg, &m_colourTxFg};
        for (ColourButton *entry : entries) {
            if (entry != nullptr && entry->button != nullptr) {
                setColourButton(entry->button, colourFromString(entry->value, QColor(Qt::white)));
            }
        }
    });
    grid->addWidget(reset, 11, 0, 1, 5, Qt::AlignLeft);
    grid->setColumnStretch(0, 1);
    grid->setColumnStretch(5, 2);
    return group;
}


QWidget *AppSettingsDialog::makeRotatorPage()
{
    QScrollArea *scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    scroll->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);

    QWidget *page = new QWidget(scroll);
    QVBoxLayout *outer = new QVBoxLayout(page);
    outer->setContentsMargins(12, 10, 12, 10);
    outer->setSpacing(10);

    QGroupBox *global = new QGroupBox(L(QStringLiteral("Module and tracking")), page);
    QGridLayout *globalGrid = new QGridLayout(global);
    m_chkRotatorEnabled = new QCheckBox(L(QStringLiteral("Enable CatRotator module")), global);
    m_chkRotatorEnabled->setChecked(m_initialSettings.rotatorEnabled);
    m_chkRotatorAutoConnect = new QCheckBox(L(QStringLiteral("Auto-connect selected rotator at startup")), global);
    m_chkRotatorAutoConnect->setChecked(m_initialSettings.rotatorAutoConnect);
    m_chkRotatorTrackSelectedQso = new QCheckBox(L(QStringLiteral("Automatically point at the selected QSO (opt-in)")), global);
    m_chkRotatorTrackSelectedQso->setChecked(m_initialSettings.rotatorTrackSelectedQso);
    m_chkRotatorTrackOnlyQso = new QCheckBox(L(QStringLiteral("Only move while a QSO is active")), global);
    m_chkRotatorTrackOnlyQso->setChecked(m_initialSettings.rotatorTrackOnlyWhenQsoActive);
    globalGrid->addWidget(m_chkRotatorEnabled, 0, 0);
    globalGrid->addWidget(m_chkRotatorAutoConnect, 1, 0);
    globalGrid->addWidget(m_chkRotatorTrackSelectedQso, 2, 0);
    globalGrid->addWidget(m_chkRotatorTrackOnlyQso, 3, 0);
    outer->addWidget(global);

    QTabWidget *rotTabs = new QTabWidget(page);
    rotTabs->setObjectName(QStringLiteral("rotatorProfileTabs"));
    rotTabs->setDocumentMode(false);

    auto makeRotatorTab = [this](int index, QTabWidget *parentTabs) {
        const AppSettings::RotatorProfileSettings &profile = m_initialSettings.rotatorProfiles[index];
        QWidget *tab = new QWidget(parentTabs);
        QVBoxLayout *v = new QVBoxLayout(tab);
        v->setContentsMargins(10, 10, 10, 10);
        v->setSpacing(10);

        QGroupBox *connGroup = new QGroupBox(L(QStringLiteral("Connection")), tab);
        QGridLayout *conn = new QGridLayout(connGroup);
        QComboBox *model = new QComboBox(connGroup);
        model->setObjectName(QStringLiteral("rotatorModel_%1").arg(index));
        populateRotatorModelCombo(model, qMax(1, profile.hamlibModel));
        model->setToolTip(L(QStringLiteral("Select the Hamlib rotator model. The first number is the model ID passed to rot_init().")));
        QComboBox *path = new QComboBox(connGroup);
        path->setObjectName(QStringLiteral("rotatorPath_%1").arg(index));
        populateRotatorPortCombo(path, profile.path);
        QComboBox *baud = new QComboBox(connGroup);
        baud->setObjectName(QStringLiteral("rotatorBaud_%1").arg(index));
        for (int rate : {300, 600, 1200, 2400, 4800, 9600, 19200, 38400, 57600, 115200, 230400, 460800})
            baud->addItem(QString::number(rate), rate);
        const int savedBaud = baud->findData(profile.baudRate);
        baud->setCurrentIndex(savedBaud >= 0 ? savedBaud : baud->findData(9600));
        baud->setToolTip(L(QStringLiteral("Select the serial speed configured on the rotator controller.")));

        QLabel *connLed = new QLabel(connGroup);
        connLed->setObjectName(QStringLiteral("rotatorConnectionLed_%1").arg(index));
        connLed->setFixedSize(18, 18);
        connLed->setStyleSheet(QStringLiteral("QLabel { background-color: #202020; border: 1px solid #707070; border-radius: 9px; }"));
        connLed->setToolTip(L(QStringLiteral("Connection state for this rotator profile.")));
        QLabel *connStatus = new QLabel(L(QStringLiteral("Disconnected")), connGroup);
        connStatus->setObjectName(QStringLiteral("rotatorConnectionStatus_%1").arg(index));
        connStatus->setWordWrap(true);
        QPushButton *connButton = new QPushButton(L(QStringLiteral("Connect")), connGroup);
        connButton->setObjectName(QStringLiteral("rotatorConnectButton_%1").arg(index));
        connButton->setProperty("connected", false);
        connButton->setToolTip(L(QStringLiteral("Connect or disconnect this rotator profile immediately, without leaving Settings.")));

        conn->addWidget(new QLabel(L(QStringLiteral("Model")), connGroup), 0, 0);
        conn->addWidget(model, 0, 1, 1, 3);
        conn->addWidget(new QLabel(L(QStringLiteral("COM port / rotctld endpoint")), connGroup), 1, 0);
        conn->addWidget(path, 1, 1, 1, 3);
        conn->addWidget(new QLabel(L(QStringLiteral("Speed")), connGroup), 2, 0);
        conn->addWidget(baud, 2, 1);
        conn->addWidget(new QLabel(L(QStringLiteral("State")), connGroup), 3, 0);
        conn->addWidget(connLed, 3, 1, Qt::AlignLeft | Qt::AlignVCenter);
        conn->addWidget(connStatus, 3, 2);
        conn->addWidget(connButton, 3, 3);
        QLabel *endpointHint = new QLabel(L(QStringLiteral("Use a dedicated serial port such as /dev/ttyUSB1, /dev/cu.usbserial or COM5, or a dedicated rotctld endpoint such as rotctld:localhost:4533.")), connGroup);
        endpointHint->setWordWrap(true);
        conn->addWidget(endpointHint, 4, 0, 1, 4);
        conn->setColumnStretch(1, 0);
        conn->setColumnStretch(2, 1);

        QVBoxLayout *profileTopLayout = new QVBoxLayout();
        profileTopLayout->setContentsMargins(0, 0, 0, 0);
        profileTopLayout->setSpacing(12);
        profileTopLayout->addWidget(connGroup, 1);

        connect(connButton, &QPushButton::clicked, this, [this, index, connButton, connLed, connStatus]() {
            if (m_chkRotatorEnabled != nullptr) {
                m_chkRotatorEnabled->setChecked(true);
            }
            const bool requestConnect = !connButton->property("connected").toBool();
            connButton->setEnabled(false);
            connStatus->setText(requestConnect ? L(QStringLiteral("Connecting...")) : L(QStringLiteral("Disconnecting...")));
            connLed->setStyleSheet(QStringLiteral("QLabel { background-color: #ffb300; border: 1px solid #ffe082; border-radius: 9px; }"));
            collectSettings();
            emit rotatorConnectionRequested(index, requestConnect);
            QTimer::singleShot(900, this, [connButton]() {
                if (connButton != nullptr) connButton->setEnabled(true);
            });
        });

        QGroupBox *settingsGroup = new QGroupBox(L(QStringLiteral("Settings")), tab);
        QGridLayout *settingsGrid = new QGridLayout(settingsGroup);
        QLineEdit *labelEdit = new QLineEdit(profile.label.trimmed().isEmpty() ? QStringLiteral("Rotator %1").arg(index + 1) : profile.label, settingsGroup);
        labelEdit->setObjectName(QStringLiteral("rotatorLabel_%1").arg(index));
        QDoubleSpinBox *parkAz = new QDoubleSpinBox(settingsGroup);
        parkAz->setObjectName(QStringLiteral("rotatorParkAz_%1").arg(index));
        parkAz->setRange(0.0, 359.9);
        parkAz->setDecimals(1);
        parkAz->setSuffix(QStringLiteral("°"));
        parkAz->setValue(qBound(0.0, profile.parkAzimuth, 359.9));
        QDoubleSpinBox *parkEl = new QDoubleSpinBox(settingsGroup);
        parkEl->setObjectName(QStringLiteral("rotatorParkEl_%1").arg(index));
        parkEl->setRange(-10.0, 180.0);
        parkEl->setDecimals(1);
        parkEl->setSuffix(QStringLiteral("°"));
        parkEl->setValue(qBound(-10.0, profile.parkElevation, 180.0));
        QComboBox *geometry = new QComboBox(settingsGroup);
        geometry->setObjectName(QStringLiteral("rotatorGeometryPreset_%1").arg(index));
        geometry->addItem(L(QStringLiteral("Standard 360°, stop at North (N-E-S-W-N)")), QStringLiteral("north-stop-360"));
        geometry->addItem(L(QStringLiteral("Standard 360°, stop at South (S-W-N-E-S)")), QStringLiteral("south-stop-360"));
        geometry->addItem(L(QStringLiteral("Yaesu 450° overlap (N-E-S-W-N-E)")), QStringLiteral("yaesu-450"));
        geometry->addItem(L(QStringLiteral("Custom mechanical range")), QStringLiteral("custom"));
        QString geometryPreset = profile.azimuthGeometryPreset.trimmed();
        if (geometryPreset.isEmpty()) geometryPreset = profile.overlap ? QStringLiteral("yaesu-450") : QStringLiteral("north-stop-360");
        int geometryIndex = geometry->findData(geometryPreset);
        if (geometryIndex < 0) geometryIndex = geometry->findData(QStringLiteral("custom"));
        geometry->setCurrentIndex(qMax(0, geometryIndex));
        geometry->setToolTip(L(QStringLiteral("Describe the real mechanical azimuth scale, including where the stop is and whether the rotor has 450 degree overlap.")));

        QCheckBox *overlap = new QCheckBox(L(QStringLiteral("Overlap / 450° rotator")), settingsGroup);
        overlap->setObjectName(QStringLiteral("rotatorOverlap_%1").arg(index));
        overlap->setChecked(profile.overlap || geometryPreset == QStringLiteral("yaesu-450"));
        QCheckBox *autoReverse = new QCheckBox(L(QStringLiteral("Auto-reverse if end-stop is detected")), settingsGroup);
        autoReverse->setObjectName(QStringLiteral("rotatorAutoReverseOnStall_%1").arg(index));
        autoReverse->setChecked(profile.autoReverseOnStall);
        autoReverse->setToolTip(L(QStringLiteral("If a movement command produces no appreciable position change, stop and retry using the other valid mechanical path.")));
        QCheckBox *useElevation = new QCheckBox(L(QStringLiteral("Use elevation axis")), settingsGroup);
        useElevation->setObjectName(QStringLiteral("rotatorUseElevation_%1").arg(index));
        useElevation->setChecked(profile.useElevation);
        QSpinBox *tolerance = new QSpinBox(settingsGroup);
        tolerance->setObjectName(QStringLiteral("rotatorTolerance_%1").arg(index));
        tolerance->setRange(0, 45);
        tolerance->setSuffix(QStringLiteral("°"));
        tolerance->setValue(qBound(0, profile.targetToleranceDeg, 45));
        QDoubleSpinBox *antennaBeam = new QDoubleSpinBox(settingsGroup);
        antennaBeam->setObjectName(QStringLiteral("rotatorAntennaBeamWidth_%1").arg(index));
        antennaBeam->setRange(2.0, 120.0);
        antennaBeam->setDecimals(1);
        antennaBeam->setSuffix(QStringLiteral("°"));
        antennaBeam->setValue(qBound(2.0, profile.antennaBeamWidthDeg, 120.0));
        antennaBeam->setToolTip(L(QStringLiteral("Main antenna beam width used by Radio Telescope tiling and peak search.")));
        QSpinBox *poll = new QSpinBox(settingsGroup);
        poll->setObjectName(QStringLiteral("rotatorPollMs_%1").arg(index));
        poll->setRange(250, 10000);
        poll->setSuffix(QStringLiteral(" ms"));
        poll->setValue(qBound(250, profile.pollIntervalMs, 10000));

        QDoubleSpinBox *azMin = new QDoubleSpinBox(settingsGroup);
        azMin->setObjectName(QStringLiteral("rotatorAzMin_%1").arg(index));
        azMin->setRange(-360.0, 540.0);
        azMin->setDecimals(1);
        azMin->setSuffix(QStringLiteral("°"));
        azMin->setValue(qBound(-360.0, profile.azimuthMinDeg, 540.0));
        QDoubleSpinBox *azMax = new QDoubleSpinBox(settingsGroup);
        azMax->setObjectName(QStringLiteral("rotatorAzMax_%1").arg(index));
        azMax->setRange(-359.0, 540.0);
        azMax->setDecimals(1);
        azMax->setSuffix(QStringLiteral("°"));
        azMax->setValue(qBound(1.0, profile.azimuthMaxDeg, 540.0));
        QDoubleSpinBox *elMin = new QDoubleSpinBox(settingsGroup);
        elMin->setObjectName(QStringLiteral("rotatorElMin_%1").arg(index));
        elMin->setRange(-10.0, 180.0);
        elMin->setDecimals(1);
        elMin->setSuffix(QStringLiteral("°"));
        elMin->setValue(qBound(-10.0, profile.elevationMinDeg, 180.0));
        QDoubleSpinBox *elMax = new QDoubleSpinBox(settingsGroup);
        elMax->setObjectName(QStringLiteral("rotatorElMax_%1").arg(index));
        elMax->setRange(-10.0, 180.0);
        elMax->setDecimals(1);
        elMax->setSuffix(QStringLiteral("°"));
        elMax->setValue(qBound(-10.0, profile.elevationMaxDeg, 180.0));
        QDoubleSpinBox *azMs = new QDoubleSpinBox(settingsGroup);
        azMs->setObjectName(QStringLiteral("rotatorAzMsPerDeg_%1").arg(index));
        azMs->setRange(0.0, 10000.0);
        azMs->setDecimals(1);
        azMs->setSuffix(QStringLiteral(" ms/°"));
        azMs->setValue(qMax(0.0, profile.azimuthMsPerDeg));
        QDoubleSpinBox *elMs = new QDoubleSpinBox(settingsGroup);
        elMs->setObjectName(QStringLiteral("rotatorElMsPerDeg_%1").arg(index));
        elMs->setRange(0.0, 10000.0);
        elMs->setDecimals(1);
        elMs->setSuffix(QStringLiteral(" ms/°"));
        elMs->setValue(qMax(0.0, profile.elevationMsPerDeg));
        QSpinBox *startupMs = new QSpinBox(settingsGroup);
        startupMs->setObjectName(QStringLiteral("rotatorStartupDelayMs_%1").arg(index));
        startupMs->setRange(0, 30000);
        startupMs->setSuffix(QStringLiteral(" ms"));
        startupMs->setValue(qBound(0, profile.startupDelayMs, 30000));
        QSpinBox *settleMs = new QSpinBox(settingsGroup);
        settleMs->setObjectName(QStringLiteral("rotatorSettleDelayMs_%1").arg(index));
        settleMs->setRange(0, 30000);
        settleMs->setSuffix(QStringLiteral(" ms"));
        settleMs->setValue(qBound(0, profile.settleDelayMs, 30000));
        QSpinBox *guardMs = new QSpinBox(settingsGroup);
        guardMs->setObjectName(QStringLiteral("rotatorTxGuardMarginMs_%1").arg(index));
        guardMs->setRange(0, 30000);
        guardMs->setSuffix(QStringLiteral(" ms"));
        guardMs->setValue(qBound(0, profile.txGuardMarginMs, 30000));
        QSpinBox *noMoveMs = new QSpinBox(settingsGroup);
        noMoveMs->setObjectName(QStringLiteral("rotatorNoMovementTimeoutMs_%1").arg(index));
        noMoveMs->setRange(500, 30000);
        noMoveMs->setSuffix(QStringLiteral(" ms"));
        noMoveMs->setValue(qBound(500, profile.noMovementTimeoutMs, 30000));
        QDoubleSpinBox *noMoveDeg = new QDoubleSpinBox(settingsGroup);
        noMoveDeg->setObjectName(QStringLiteral("rotatorNoMovementThresholdDeg_%1").arg(index));
        noMoveDeg->setRange(0.1, 30.0);
        noMoveDeg->setDecimals(1);
        noMoveDeg->setSuffix(QStringLiteral("°"));
        noMoveDeg->setValue(qBound(0.1, profile.noMovementThresholdDeg, 30.0));
        QDoubleSpinBox *stopDeg = new QDoubleSpinBox(settingsGroup);
        stopDeg->setObjectName(QStringLiteral("rotatorAzStopDeg_%1").arg(index));
        stopDeg->setRange(-360.0, 540.0);
        stopDeg->setDecimals(1);
        stopDeg->setSuffix(QStringLiteral("°"));
        stopDeg->setValue(qBound(-360.0, profile.azimuthStopDeg, 540.0));

        const QList<QWidget *> compactRotatorEditors = { parkAz, parkEl, tolerance, poll,
                                                         azMin, azMax, elMin, elMax,
                                                         stopDeg, noMoveDeg, azMs, elMs,
                                                         startupMs, settleMs, guardMs, noMoveMs,
                                                         antennaBeam };
        for (QWidget *editor : compactRotatorEditors) {
            if (editor != nullptr) {
                editor->setMinimumWidth(86);
                editor->setMaximumWidth(116);
                editor->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
            }
        }

        settingsGrid->addWidget(new QLabel(L(QStringLiteral("Label")), settingsGroup), 0, 0);
        settingsGrid->addWidget(labelEdit, 0, 1, 1, 3);
        settingsGrid->addWidget(new QLabel(L(QStringLiteral("Azimuth geometry")), settingsGroup), 1, 0);
        settingsGrid->addWidget(geometry, 1, 1, 1, 3);
        settingsGrid->addWidget(new QLabel(L(QStringLiteral("Az Park")), settingsGroup), 2, 0);
        settingsGrid->addWidget(parkAz, 2, 1);
        settingsGrid->addWidget(new QLabel(L(QStringLiteral("El Park")), settingsGroup), 2, 2);
        settingsGrid->addWidget(parkEl, 2, 3);
        settingsGrid->addWidget(overlap, 3, 0, 1, 2);
        settingsGrid->addWidget(useElevation, 3, 2, 1, 2);
        settingsGrid->addWidget(autoReverse, 4, 0, 1, 2);
        settingsGrid->addWidget(new QLabel(L(QStringLiteral("No movement")), settingsGroup), 4, 2);
        settingsGrid->addWidget(noMoveMs, 4, 3);
        settingsGrid->addWidget(new QLabel(L(QStringLiteral("Tracking tolerance")), settingsGroup), 5, 0);
        settingsGrid->addWidget(tolerance, 5, 1);
        settingsGrid->addWidget(new QLabel(L(QStringLiteral("Refresh rate")), settingsGroup), 5, 2);
        settingsGrid->addWidget(poll, 5, 3);
        settingsGrid->addWidget(new QLabel(L(QStringLiteral("Az min / max")), settingsGroup), 6, 0);
        settingsGrid->addWidget(azMin, 6, 1);
        settingsGrid->addWidget(azMax, 6, 2);
        settingsGrid->addWidget(new QLabel(L(QStringLiteral("Stop point")), settingsGroup), 6, 3);
        settingsGrid->addWidget(stopDeg, 6, 4);
        settingsGrid->addWidget(new QLabel(L(QStringLiteral("El min / max")), settingsGroup), 7, 0);
        settingsGrid->addWidget(elMin, 7, 1);
        settingsGrid->addWidget(elMax, 7, 2);
        settingsGrid->addWidget(new QLabel(L(QStringLiteral("Stall threshold")), settingsGroup), 7, 3);
        settingsGrid->addWidget(noMoveDeg, 7, 4);
        settingsGrid->addWidget(new QLabel(L(QStringLiteral("Az speed")), settingsGroup), 8, 0);
        settingsGrid->addWidget(azMs, 8, 1);
        settingsGrid->addWidget(new QLabel(L(QStringLiteral("El speed")), settingsGroup), 8, 2);
        settingsGrid->addWidget(elMs, 8, 3);
        settingsGrid->addWidget(new QLabel(L(QStringLiteral("Start delay")), settingsGroup), 9, 0);
        settingsGrid->addWidget(startupMs, 9, 1);
        settingsGrid->addWidget(new QLabel(L(QStringLiteral("Settle delay")), settingsGroup), 9, 2);
        settingsGrid->addWidget(settleMs, 9, 3);
        settingsGrid->addWidget(new QLabel(L(QStringLiteral("TX guard margin")), settingsGroup), 10, 0);
        settingsGrid->addWidget(guardMs, 10, 1);
        settingsGrid->addWidget(new QLabel(L(QStringLiteral("Antenna beam")), settingsGroup), 10, 2);
        settingsGrid->addWidget(antennaBeam, 10, 3);
        QLabel *calibStamp = new QLabel(profile.calibrationStampUtc.trimmed().isEmpty()
            ? L(QStringLiteral("Calibration: not yet run"))
            : L(QStringLiteral("Calibration: %1")).arg(profile.calibrationStampUtc), settingsGroup);
        calibStamp->setObjectName(QStringLiteral("rotatorCalibrationStamp_%1").arg(index));
        calibStamp->setWordWrap(true);
        QPushButton *autoCalAz = new QPushButton(L(QStringLiteral("Auto-calibrate Az")), settingsGroup);
        autoCalAz->setObjectName(QStringLiteral("rotatorAutoCalAz_%1").arg(index));
        autoCalAz->setToolTip(L(QStringLiteral("Apply the current rotator profile and start azimuth stop-to-stop calibration from the live Rotator module.")));
        QPushButton *autoCalEl = new QPushButton(L(QStringLiteral("Auto-calibrate El")), settingsGroup);
        autoCalEl->setObjectName(QStringLiteral("rotatorAutoCalEl_%1").arg(index));
        autoCalEl->setToolTip(L(QStringLiteral("Apply the current rotator profile and start elevation stop-to-stop calibration from the live Rotator module.")));
        settingsGrid->addWidget(calibStamp, 11, 0, 1, 5);
        settingsGrid->addWidget(autoCalAz, 12, 0, 1, 2);
        settingsGrid->addWidget(autoCalEl, 12, 2, 1, 2);
        settingsGrid->setColumnStretch(0, 0);
        settingsGrid->setColumnStretch(1, 0);
        settingsGrid->setColumnStretch(2, 0);
        settingsGrid->setColumnStretch(3, 0);
        settingsGrid->setColumnStretch(4, 0);
        connect(autoCalAz, &QPushButton::clicked, this, [this, index]() {
            collectSettings();
            emit rotatorCalibrationRequested(index, false);
        });
        connect(autoCalEl, &QPushButton::clicked, this, [this, index]() {
            collectSettings();
            emit rotatorCalibrationRequested(index, true);
        });
        auto applyGeometryPreset = [geometry, overlap, azMin, azMax, stopDeg](int comboIndex) {
            const QString preset = geometry->itemData(comboIndex).toString();
            const bool custom = (preset == QStringLiteral("custom"));
            if (preset == QStringLiteral("north-stop-360")) {
                overlap->setChecked(false);
                azMin->setValue(0.0);
                azMax->setValue(359.9);
                stopDeg->setValue(0.0);
            } else if (preset == QStringLiteral("south-stop-360")) {
                overlap->setChecked(false);
                azMin->setValue(-180.0);
                azMax->setValue(180.0);
                stopDeg->setValue(180.0);
            } else if (preset == QStringLiteral("yaesu-450")) {
                overlap->setChecked(true);
                azMin->setValue(0.0);
                azMax->setValue(450.0);
                stopDeg->setValue(450.0);
            }
            overlap->setEnabled(custom || preset == QStringLiteral("yaesu-450"));
            azMin->setEnabled(custom);
            azMax->setEnabled(custom);
            stopDeg->setEnabled(custom);
        };
        connect(geometry, QOverload<int>::of(&QComboBox::currentIndexChanged), this, applyGeometryPreset);
        applyGeometryPreset(geometry->currentIndex());
        profileTopLayout->addWidget(settingsGroup, 2);

        QGroupBox *algorithmGroup = new QGroupBox(L(QStringLiteral("Peak search algorithm")), tab);
        QVBoxLayout *algorithmLayout = new QVBoxLayout(algorithmGroup);
        QLabel *algorithmHint = new QLabel(L(QStringLiteral("Used by Radio Telescope peak refinement and QSO signal peak tracking. Pattern search is the recommended low-wear choice for mechanical rotators.")), algorithmGroup);
        algorithmHint->setWordWrap(true);
        QListWidget *algorithmList = new QListWidget(algorithmGroup);
        algorithmList->setObjectName(QStringLiteral("rotatorPeakAlgorithm_%1").arg(index));
        algorithmList->setAlternatingRowColors(true);
        algorithmList->setMaximumHeight(142);
        populatePeakAlgorithmList(algorithmList, profile.useElevation, profile.peakSearchAlgorithm);
        algorithmLayout->addWidget(algorithmHint);
        algorithmLayout->addWidget(algorithmList);
        connect(useElevation, &QCheckBox::toggled, this, [algorithmList, profile](bool checked) {
            QString current = profile.peakSearchAlgorithm;
            if (algorithmList->currentItem() != nullptr) {
                current = algorithmList->currentItem()->data(Qt::UserRole).toString();
            }
            populatePeakAlgorithmList(algorithmList, checked, current);
        });
        algorithmGroup->setMaximumWidth(460);
        algorithmGroup->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
        profileTopLayout->addWidget(algorithmGroup, 1);
        v->addLayout(profileTopLayout);

        QLabel *bandNote = new QLabel(L(QStringLiteral("Band assignment is configured once below, in the common Band → Rotator table. This profile page only contains the hardware and search algorithm for Rotator %1.")).arg(index + 1), tab);
        bandNote->setWordWrap(true);
        v->addWidget(bandNote);
        v->addStretch(1);

        connect(path, &QComboBox::currentTextChanged, this, &AppSettingsDialog::updateRotatorEndpointWarning);
        parentTabs->addTab(tab, L(QStringLiteral("Rotator %1")).arg(index + 1));
    };

    for (int i = 0; i < 3; ++i) {
        makeRotatorTab(i, rotTabs);
    }
    rotTabs->setCurrentIndex(qBound(0, m_initialSettings.rotatorActiveProfile, 2));
    outer->addWidget(rotTabs, 1);

    QGroupBox *commonBandGroup = new QGroupBox(L(QStringLiteral("Band → rotator assignment and peak-search span")), page);
    commonBandGroup->setToolTip(L(QStringLiteral("One compact table assigns each operating band to Manual, Rotator 1, Rotator 2 or Rotator 3. The search spans are used by QSO tracking, auto-peak and Radio Telescope peak refinement.")));
    QVBoxLayout *commonBandLayout = new QVBoxLayout(commonBandGroup);
    QTableWidget *bandTable = new QTableWidget(commonBandGroup);
    bandTable->setObjectName(QStringLiteral("rotatorCommonBandTable"));
    bandTable->setColumnCount(5);
    bandTable->setHorizontalHeaderLabels(QStringList()
        << L(QStringLiteral("Band"))
        << L(QStringLiteral("Auto peak"))
        << L(QStringLiteral("Rotator"))
        << L(QStringLiteral("Az ±"))
        << L(QStringLiteral("El ±")));
    bandTable->verticalHeader()->setVisible(false);
    bandTable->setAlternatingRowColors(true);
    bandTable->setSelectionMode(QAbstractItemView::NoSelection);
    bandTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    bandTable->setShowGrid(true);
    const QVector<AppSettings::RotatorBandSettings> commonBandRows = defaultRotatorBandRowsForUi();
    bandTable->setRowCount(commonBandRows.size());
    for (int rowIndex = 0; rowIndex < commonBandRows.size(); ++rowIndex) {
        const AppSettings::RotatorBandSettings baseRow = commonBandRows.at(rowIndex);
        AppSettings::RotatorBandSettings effectiveRow = baseRow;
        int ownerProfile = 0; // 0 = manual/unassigned, 1..3 = rotator profile.
        for (int profileIndex = 0; profileIndex < 3; ++profileIndex) {
            const QVector<AppSettings::RotatorBandSettings> rows = rotatorBandRowsForProfile(m_initialSettings.rotatorProfiles[profileIndex]);
            for (const AppSettings::RotatorBandSettings &candidate : rows) {
                if (rotatorBandObjectKey(candidate.band).compare(rotatorBandObjectKey(baseRow.band), Qt::CaseInsensitive) != 0) {
                    continue;
                }
                if (ownerProfile == 0) {
                    effectiveRow.azimuthSearchSpanDeg = candidate.azimuthSearchSpanDeg;
                    effectiveRow.elevationSearchSpanDeg = candidate.elevationSearchSpanDeg;
                    effectiveRow.autoPeakEnabled = candidate.autoPeakEnabled;
                }
                if (candidate.enabled && ownerProfile == 0) {
                    ownerProfile = profileIndex + 1;
                    effectiveRow = candidate;
                }
                break;
            }
        }

        QTableWidgetItem *bandItem = new QTableWidgetItem(rotatorBandDisplayName(baseRow.band));
        bandItem->setData(Qt::UserRole, baseRow.band);
        bandItem->setFlags(Qt::ItemIsEnabled);
        bandTable->setItem(rowIndex, 0, bandItem);

        QComboBox *owner = new QComboBox(bandTable);
        owner->setObjectName(QStringLiteral("rotatorBandOwner_%1").arg(rowIndex));
        owner->addItem(L(QStringLiteral("Manual")), 0);
        for (int profileIndex = 0; profileIndex < 3; ++profileIndex) {
            QString label = m_initialSettings.rotatorProfiles[profileIndex].label.trimmed();
            if (label.isEmpty()) label = QStringLiteral("Rotator %1").arg(profileIndex + 1);
            owner->addItem(label, profileIndex + 1);
        }
        const int ownerIdx = owner->findData(ownerProfile);
        owner->setCurrentIndex(ownerIdx >= 0 ? ownerIdx : 0);
        owner->setToolTip(L(QStringLiteral("Choose which rotator controls this band. Manual means no automatic band assignment.")));
        // Column order is intentionally compact: Band | Auto peak | Rotator | Az | El.
        bandTable->setCellWidget(rowIndex, 2, owner);

        QDoubleSpinBox *azSpan = new QDoubleSpinBox(bandTable);
        azSpan->setObjectName(QStringLiteral("rotatorCommonBandAzSpan_%1").arg(rowIndex));
        azSpan->setRange(0.0, 180.0);
        azSpan->setDecimals(1);
        azSpan->setSuffix(QStringLiteral("°"));
        azSpan->setKeyboardTracking(false);
        azSpan->setValue(qBound(0.0, effectiveRow.azimuthSearchSpanDeg, 180.0));
        azSpan->setToolTip(L(QStringLiteral("Azimuth search half-span around the theoretical bearing. 30 means ±30 degrees.")));
        bandTable->setCellWidget(rowIndex, 3, azSpan);

        QDoubleSpinBox *elSpan = new QDoubleSpinBox(bandTable);
        elSpan->setObjectName(QStringLiteral("rotatorCommonBandElSpan_%1").arg(rowIndex));
        elSpan->setRange(0.0, 180.0);
        elSpan->setDecimals(1);
        elSpan->setSuffix(QStringLiteral("°"));
        elSpan->setKeyboardTracking(false);
        elSpan->setValue(qBound(0.0, effectiveRow.elevationSearchSpanDeg, 180.0));
        elSpan->setToolTip(L(QStringLiteral("Elevation search half-span. Azimuth-only rotators ignore this value.")));
        bandTable->setCellWidget(rowIndex, 4, elSpan);

        QWidget *autoPeakCell = new QWidget(bandTable);
        QHBoxLayout *autoPeakLayout = new QHBoxLayout(autoPeakCell);
        autoPeakLayout->setContentsMargins(0, 0, 0, 0);
        autoPeakLayout->setAlignment(Qt::AlignCenter);
        QCheckBox *autoPeak = new QCheckBox(autoPeakCell);
        autoPeak->setObjectName(QStringLiteral("rotatorCommonBandAutoPeak_%1").arg(rowIndex));
        autoPeak->setChecked(effectiveRow.autoPeakEnabled);
        autoPeak->setToolTip(L(QStringLiteral("Allow automatic signal peak search/refinement on this band.")));
        autoPeakLayout->addWidget(autoPeak);
        bandTable->setCellWidget(rowIndex, 1, autoPeakCell);
    }
    bandTable->horizontalHeader()->setStretchLastSection(false);
    for (int column = 0; column < bandTable->columnCount(); ++column) {
        bandTable->horizontalHeader()->setSectionResizeMode(column, QHeaderView::Fixed);
    }
    bandTable->setColumnWidth(0, 66);
    bandTable->setColumnWidth(1, 92);
    bandTable->setColumnWidth(2, 210);
    bandTable->setColumnWidth(3, 86);
    bandTable->setColumnWidth(4, 86);
    bandTable->setMinimumWidth(570);
    bandTable->setMaximumWidth(650);
    bandTable->setMinimumHeight(330);
    bandTable->setMaximumHeight(560);
    commonBandLayout->setAlignment(bandTable, Qt::AlignLeft);
    commonBandLayout->addWidget(bandTable, 0, Qt::AlignLeft);
    QLabel *commonBandHint = new QLabel(L(QStringLiteral("One row per band: enable Auto peak, choose Manual/Rotator 1/2/3, then set the local Az/El search span.")), commonBandGroup);
    commonBandHint->setWordWrap(true);
    commonBandLayout->addWidget(commonBandHint);
    outer->addWidget(commonBandGroup);

    m_lblRotatorEndpointWarning = new QLabel(page);
    m_lblRotatorEndpointWarning->setWordWrap(true);
    m_lblRotatorEndpointWarning->setStyleSheet(QStringLiteral("QLabel { font-weight: 500; }"));
    MadModemUi::setSemanticRole(m_lblRotatorEndpointWarning, QStringLiteral("negative"));
    m_lblRotatorEndpointWarning->setVisible(false);
    outer->addWidget(m_lblRotatorEndpointWarning);

    connect(m_chkRotatorEnabled, &QCheckBox::toggled, this, &AppSettingsDialog::updateRotatorEndpointWarning);
    updateRotatorEndpointWarning();

    compactEmbeddedSettingsWidgets(page);
    outer->setSizeConstraint(QLayout::SetMinAndMaxSize);
    scroll->setWidget(page);
    return scroll;
}
void AppSettingsDialog::setInitialPage(InitialPage page)
{
    if (m_tabs == nullptr) {
        return;
    }

    int index = 0;
    switch (page) {
    case InitialPage::UserQthMacros: index = 0; break;
    case InitialPage::AudioPtt: index = 1; break;
    case InitialPage::RadioCat: index = 1; break;
    case InitialPage::Logbook: index = 2; break;
    case InitialPage::Appearance: index = 2; break;
    case InitialPage::QrzAccount: index = 3; break;
    case InitialPage::FtDecoder: index = 4; break;
    case InitialPage::Rotator: index = 5; break;
    case InitialPage::Scheduler: index = 6; break;
    case InitialPage::SoundCardCalibration: index = 7; break;
    case InitialPage::Diagnostics: index = 8; break;
    }
    if (index >= 0 && index < m_tabs->count()) {
        ensureSettingsTabBuilt(index);
        m_tabs->setCurrentIndex(index);
    }
}


void AppSettingsDialog::showEvent(QShowEvent *event)
{
    QDialog::showEvent(event);

    if (m_initialGeometryApplied) return;
    m_initialGeometryApplied = true;
    QScreen *screen = parentWidget() ? parentWidget()->screen() : QGuiApplication::primaryScreen();
    if (!screen) return;
    const QRect available = screen->availableGeometry().adjusted(16, 32, -16, -16);
    setMinimumSize(minimumSize().boundedTo(available.size()));
    resize(size().boundedTo(available.size()));
    const QPoint center = parentWidget() ? parentWidget()->frameGeometry().center() : available.center();
    QPoint topLeft = center - QPoint(width() / 2, height() / 2);
    topLeft.setX(qBound(available.left(), topLeft.x(), available.right() - width() + 1));
    topLeft.setY(qBound(available.top(), topLeft.y(), available.bottom() - height() + 1));
    move(topLeft);

}


QString AppSettingsDialog::L(const QString &source) const
{
    if (m_textTranslator) {
        const QString translated = m_textTranslator(source);
        if (!translated.isEmpty()) {
            return translated;
        }
    }
    return source;
}

QColor AppSettingsDialog::colourFromString(const QString &name, const QColor &fallback) const
{
    QColor colour(name);
    return colour.isValid() ? colour : fallback;
}

void AppSettingsDialog::setColourButton(QPushButton *button, const QColor &colour)
{
    if (button == nullptr) {
        return;
    }
    const QString name = colourName(colour, QStringLiteral("#FFFFFF"));

    QPixmap swatch(34, 18);
    swatch.fill(Qt::transparent);
    {
        QPainter painter(&swatch);
        painter.setRenderHint(QPainter::Antialiasing, true);
        painter.setPen(QPen(QColor(45, 45, 45), 1));
        painter.setBrush(colour.isValid() ? colour : QColor(Qt::gray));
        painter.drawRoundedRect(swatch.rect().adjusted(1, 1, -2, -2), 3, 3);
    }

    button->setText(QStringLiteral("  %1").arg(name));
    button->setIcon(QIcon(swatch));
    button->setIconSize(swatch.size());
    button->setMinimumWidth(128);
    button->setStyleSheet(QStringLiteral(
        "QPushButton { text-align: left; padding-left: 6px; font-family: monospace; }"
        "QPushButton:disabled { color: palette(disabled, text); }"));
    button->setToolTip(name);
    // Native Windows styles include icon, font and frame metrics in sizeHint.
    // A fixed 128 px floor alone can be smaller than the painted content.
    button->ensurePolished();
    button->setMinimumSize(button->sizeHint().expandedTo(button->minimumSizeHint())
                              .expandedTo(QSize(128, 0)));
    button->setSizePolicy(QSizePolicy::MinimumExpanding, QSizePolicy::Fixed);
    button->updateGeometry();
}

void AppSettingsDialog::chooseColour(ColourButton *entry)
{
    if (entry == nullptr || entry->button == nullptr) {
        return;
    }
    const QColor current = colourFromString(entry->value, QColor(Qt::white));
    const QColor chosen = QColorDialog::getColor(current,
                                                  this,
                                                  L(QStringLiteral("Choose colour")) + QStringLiteral(" — ") + L(entry->title));
    if (!chosen.isValid()) {
        return;
    }
    entry->value = colourName(chosen, entry->value);
    setColourButton(entry->button, chosen);
}

void AppSettingsDialog::setExternalCatTestStatus(const QString &message, bool ok)
{
    if (m_rigPage != nullptr) {
        m_rigPage->setExternalTestStatus(message, ok);
    }
}

void AppSettingsDialog::setRotatorCalibrationResult(int profileIndex,
                                                    double azimuthMsPerDeg,
                                                    double elevationMsPerDeg,
                                                    const QString &stampUtc,
                                                    const QString &message)
{
    const int i = qBound(0, profileIndex, 2);
    if (m_rotatorPage == nullptr) {
        return;
    }
    if (QDoubleSpinBox *az = m_rotatorPage->findChild<QDoubleSpinBox *>(QStringLiteral("rotatorAzMsPerDeg_%1").arg(i))) {
        az->setValue(qMax(0.0, azimuthMsPerDeg));
    }
    if (QDoubleSpinBox *el = m_rotatorPage->findChild<QDoubleSpinBox *>(QStringLiteral("rotatorElMsPerDeg_%1").arg(i))) {
        el->setValue(qMax(0.0, elevationMsPerDeg));
    }
    if (QLabel *label = m_rotatorPage->findChild<QLabel *>(QStringLiteral("rotatorCalibrationStamp_%1").arg(i))) {
        const QString cleanMessage = message.trimmed();
        if (!cleanMessage.isEmpty()) {
            label->setText(cleanMessage);
        } else if (!stampUtc.trimmed().isEmpty()) {
            label->setText(L(QStringLiteral("Calibration: %1")).arg(stampUtc.trimmed()));
        } else {
            label->setText(L(QStringLiteral("Calibration: not yet run")));
        }
    }
    collectSettings();
}


void AppSettingsDialog::applyStoredRotatorConnectionStatuses()
{
    for (int i = 0; i < 3; ++i) {
        if (m_rotatorConnectionKnown[i]) {
            setRotatorConnectionStatus(i, m_rotatorConnectionConnected[i], m_rotatorConnectionMessage[i]);
        }
    }
}

void AppSettingsDialog::setRotatorConnectionStatus(int profileIndex, bool connected, const QString &message)
{
    const int i = qBound(0, profileIndex, 2);
    m_rotatorConnectionKnown[i] = true;
    m_rotatorConnectionConnected[i] = connected;
    m_rotatorConnectionMessage[i] = message;
    if (m_rotatorPage == nullptr) {
        return;
    }

    QLabel *led = m_rotatorPage->findChild<QLabel *>(QStringLiteral("rotatorConnectionLed_%1").arg(i));
    QLabel *label = m_rotatorPage->findChild<QLabel *>(QStringLiteral("rotatorConnectionStatus_%1").arg(i));
    QPushButton *button = m_rotatorPage->findChild<QPushButton *>(QStringLiteral("rotatorConnectButton_%1").arg(i));

    const QString cleanMessage = message.trimmed();
    const QString stateText = cleanMessage.isEmpty()
        ? (connected ? L(QStringLiteral("Connected")) : L(QStringLiteral("Disconnected")))
        : cleanMessage;

    if (led != nullptr) {
        led->setText(QString());
        led->setFixedSize(18, 18);
        led->setToolTip(stateText);
        led->setStyleSheet(connected
            ? QStringLiteral("QLabel { background-color: #00c853; border: 1px solid #8dffb2; border-radius: 9px; }")
            : QStringLiteral("QLabel { background-color: #3b0000; border: 1px solid #ff4b5c; border-radius: 9px; }"));
    }
    if (label != nullptr) {
        label->setText(stateText);
        label->setToolTip(stateText);
    }
    if (button != nullptr) {
        button->setProperty("connected", connected);
        button->setText(connected ? L(QStringLiteral("Disconnect")) : L(QStringLiteral("Connect")));
    }
}

void AppSettingsDialog::collectSettings()
{
    AppSettings merged = m_initialSettings;
    if(m_chkSessionDiagnostics)merged.sessionDiagnosticsEnabled=m_chkSessionDiagnostics->isChecked();
    if(m_editDiagnosticsFolder)merged.sessionDiagnosticsFolder=m_editDiagnosticsFolder->text();
    if (m_editQrzUsername) merged.qrzUsername = m_editQrzUsername->text().trimmed();
    if (m_editQrzPassword) merged.qrzPassword = m_editQrzPassword->text();
    if (m_chkFtDriftRx) merged.ftDriftRxEnabled = m_chkFtDriftRx->isChecked();
    if (m_spinFtDriftMax) merged.ftDriftMaxHzPerSec = m_spinFtDriftMax->value();
    if (m_chkFtGpuSync) merged.ftGpuSyncEnabled = m_chkFtGpuSync->isChecked();
    if (m_chkFtGpuDecode) merged.ftGpuDecodeEnabled = m_chkFtGpuDecode->isChecked();

    if (m_audioPage != nullptr) {
        const AppSettings audio = m_audioPage->settings();
        merged.audioInputName = audio.audioInputName;
        merged.audioOutputName = audio.audioOutputName;
        merged.audioSampleRate = audio.audioSampleRate;
        merged.pttPortName = audio.pttPortName;
        merged.pttMethod = audio.pttMethod;
        merged.hamlibPttEnabled = audio.hamlibPttEnabled;
    }

    if (m_calibrationPage != nullptr) {
        const AppSettings cal = m_calibrationPage->settings();
        merged.audioRxClockPpm = cal.audioRxClockPpm;
        merged.audioTxClockPpm = cal.audioTxClockPpm;
    }

    if (m_editMyCallsign != nullptr) {
        merged.textMyCallsign = m_editMyCallsign->text().trimmed().toUpper();
        merged.textMyName = m_editMyName != nullptr ? m_editMyName->text().trimmed() : QString();
        merged.textMyQth = m_editMyQth != nullptr ? m_editMyQth->text().trimmed() : QString();
        merged.textMyLocator = m_editMyLocator != nullptr ? m_editMyLocator->text().trimmed().toUpper() : QString();
        merged.textMyCoordinatesEnabled = (m_chkUsePreciseCoordinates != nullptr && m_chkUsePreciseCoordinates->isChecked());
        merged.textMyLatitudeDeg = m_spinMyLatitude != nullptr ? m_spinMyLatitude->value() : 0.0;
        merged.textMyLongitudeDeg = m_spinMyLongitude != nullptr ? m_spinMyLongitude->value() : 0.0;
        merged.textRig = m_editRig != nullptr ? m_editRig->text().trimmed() : QString();
        merged.textAntenna = m_editAntenna != nullptr ? m_editAntenna->text().trimmed() : QString();
        merged.textPower = m_editPower != nullptr ? m_editPower->text().trimmed() : QString();

        QStringList labels;
        QStringList texts;
        for (int i = 0; i < m_macroLabelEdits.size(); ++i) {
            QString label = m_macroLabelEdits[i] != nullptr
                                ? m_macroLabelEdits[i]->text().trimmed()
                                : QString();
            if (label.isEmpty()) {
                label = L(QStringLiteral("Macro %1")).arg(i + 1);
            }
            labels << label;
            texts << (i < m_macroTextEdits.size() && m_macroTextEdits[i] != nullptr
                          ? m_macroTextEdits[i]->toPlainText()
                          : QString());
        }
        merged.textMacroLabels = labels;
        merged.textMacroTexts = texts;

        for (int i = 0; i < m_contestMacroLabelEdits.size(); ++i) {
            m_contestMacros.labels[i] = m_contestMacroLabelEdits.at(i)->text().trimmed();
            m_contestMacros.texts[i] = m_contestMacroTextEdits.at(i)->toPlainText();
        }

        // Keep the legacy FT identity synchronized.  Other parts of the app
        // still consume these fields for standard FT messages and QSO-map home
        // locator, so the direct Settings page must preserve the old dialog's
        // behaviour exactly.
        merged.ft8MyCallsign = merged.textMyCallsign;
        merged.ft8MyGrid = merged.textMyLocator;
    } else if (m_textMacroPage != nullptr) {
        // Fallback for standalone/reused builds that still embed the old dialog.
        QMetaObject::invokeMethod(m_textMacroPage, "accept", Qt::DirectConnection);
        const AppSettings text = m_textMacroPage->settings();
        merged.textMyCallsign = text.textMyCallsign;
        merged.textMyName = text.textMyName;
        merged.textMyQth = text.textMyQth;
        merged.textMyLocator = text.textMyLocator;
        merged.textMyCoordinatesEnabled = text.textMyCoordinatesEnabled;
        merged.textMyLatitudeDeg = text.textMyLatitudeDeg;
        merged.textMyLongitudeDeg = text.textMyLongitudeDeg;
        merged.textRig = text.textRig;
        merged.textAntenna = text.textAntenna;
        merged.textPower = text.textPower;
        merged.textMacroLabels = text.textMacroLabels;
        merged.textMacroTexts = text.textMacroTexts;
        merged.ft8MyCallsign = text.ft8MyCallsign;
        merged.ft8MyGrid = text.ft8MyGrid;
    }

    if (m_rigPage != nullptr) {
        // RigControlSettingsDialog also commits via its private slot before its own accept().
        QMetaObject::invokeMethod(m_rigPage, "applyToSettings", Qt::DirectConnection);
        const AppSettings rig = m_rigPage->settings();
        merged.hamlibCatEnabled = rig.hamlibCatEnabled;
        merged.hamlibRigModel = rig.hamlibRigModel;
        merged.hamlibRigPath = rig.hamlibRigPath;
        merged.hamlibSerialPath = rig.hamlibSerialPath;
        merged.hamlibTcpAddress = rig.hamlibTcpAddress;
        merged.hamlibBaudRate = rig.hamlibBaudRate;
        merged.hamlibDataBits = rig.hamlibDataBits;
        merged.hamlibStopBits = rig.hamlibStopBits;
        merged.hamlibHandshake = rig.hamlibHandshake;
        merged.hamlibForceDtr = rig.hamlibForceDtr;
        merged.hamlibForceRts = rig.hamlibForceRts;
        merged.hamlibPollIntervalMs = rig.hamlibPollIntervalMs;
        merged.hamlibTxAudioRoute = rig.hamlibTxAudioRoute;
        merged.hamlibSplitOperation = rig.hamlibSplitOperation;
        merged.hamlibTransmitAudioSource = rig.hamlibTransmitAudioSource;
        // Audio / PTT is the single owner of the PTT method and dedicated port.
        // The embedded CAT page mirrors it only for connection/test configuration.
    }

    if (m_logbookPage != nullptr) {
        m_selectedLogbookPath = m_logbookPage->selectedPath().trimmed();
        merged.logbookFilePath = m_selectedLogbookPath;
    }
    if (m_chkLogbookStrikeWorkedCalls != nullptr) {
        merged.logbookStrikeWorkedCalls = m_chkLogbookStrikeWorkedCalls->isChecked();
    }
    if (m_chkLogbookUdpEnabled != nullptr) {
        merged.logbookUdpEnabled = m_chkLogbookUdpEnabled->isChecked();
    }
    if (m_editLogbookUdpServer != nullptr) {
        merged.logbookUdpServer = m_editLogbookUdpServer->text().trimmed();
        if (merged.logbookUdpServer.isEmpty()) merged.logbookUdpServer = QStringLiteral("127.0.0.1");
    }
    if (m_spinLogbookUdpPort != nullptr) {
        merged.logbookUdpPort = m_spinLogbookUdpPort->value();
        if (m_comboLogbookUdpFormat) merged.logbookUdpTextFormat = m_comboLogbookUdpFormat->currentIndex();
    }
    if (m_comboUiTheme != nullptr) {
        merged.uiTheme = m_comboUiTheme->currentData().toString().trimmed().toLower();
    }
    if (m_chkUiUseThemeFont != nullptr) {
        merged.uiUseThemeFont = m_chkUiUseThemeFont->isChecked();
    }
    if (m_comboUiFontFamily != nullptr) {
        merged.uiFontFamily = m_comboUiFontFamily->currentText().trimmed();
    }
    if (m_spinUiFontSize != nullptr) {
        merged.uiFontPointSize = m_spinUiFontSize->value();
    }
    if (m_comboDecodeTablePreset != nullptr) {
        merged.decodeTablePreset = m_comboDecodeTablePreset->currentData().toString().trimmed().toLower();
    }
    if (m_comboDecodeTableFontFamily != nullptr) {
        merged.decodeTableFontFamily = m_comboDecodeTableFontFamily->currentData().toString().trimmed();
    }
    if (m_spinDecodeTableFontSize != nullptr) {
        merged.decodeTableFontPointSize = m_spinDecodeTableFontSize->value();
    }
    if (m_spinDecodeTableRowHeight != nullptr) {
        merged.decodeTableRowHeightPx = m_spinDecodeTableRowHeight->value();
    }

    if (m_schedulerPage != nullptr) {
        m_resultSchedulerEntries = m_schedulerPage->entries();
        merged.schedulerQsyPlanJson = BandSchedulerDialog::serializeEntries(m_resultSchedulerEntries);
    }

    merged.ftHighlightMyCallBackground = m_colourMyCallBg.value;
    merged.ftHighlightMyCallForeground = m_colourMyCallFg.value;
    merged.ftHighlightCqBackground = m_colourCqBg.value;
    merged.ftHighlightCqForeground = m_colourCqFg.value;
    merged.ftHighlightWorkedBackground = m_colourWorkedBg.value;
    merged.ftHighlightWorkedForeground = m_colourWorkedFg.value;
    merged.ftHighlightTxBackground = m_colourTxBg.value;
    merged.ftHighlightTxForeground = m_colourTxFg.value;
    merged.ftHighlightNewCountryEnabled = (m_chkHighlightNewCountry != nullptr) ? m_chkHighlightNewCountry->isChecked() : merged.ftHighlightNewCountryEnabled;
    merged.ftWatchListIconEnabled = (m_chkWatchListIcon != nullptr) ? m_chkWatchListIcon->isChecked() : merged.ftWatchListIconEnabled;
    if (m_editFtBlacklist != nullptr) {
        merged.ftBlacklistCalls = callsFromText(m_editFtBlacklist->toPlainText());
    }
    if (m_editFtWatchList != nullptr) {
        merged.ftWatchListCalls = callsFromText(m_editFtWatchList->toPlainText());
    }
    if (m_cmbAutoQsoDuplicatePolicy != nullptr) {
        merged.ftAutoQsoDuplicatePolicy = m_cmbAutoQsoDuplicatePolicy->currentData().toString();
    }
    if (m_spinAutoQsoRecentHours != nullptr) {
        merged.ftAutoQsoRecentHours = m_spinAutoQsoRecentHours->value();
    }
    if (m_spinCqRepeatCount != nullptr) {
        merged.ft8CqRepeatCount = m_spinCqRepeatCount->value();
    }

    if (m_chkRotatorEnabled != nullptr) merged.rotatorEnabled = m_chkRotatorEnabled->isChecked();
    if (m_chkRotatorAutoConnect != nullptr) merged.rotatorAutoConnect = m_chkRotatorAutoConnect->isChecked();
    merged.rotatorShowWindowOnStart = false;
    if (m_chkRotatorTrackSelectedQso != nullptr) merged.rotatorTrackSelectedQso = m_chkRotatorTrackSelectedQso->isChecked();
    if (m_chkRotatorTrackOnlyQso != nullptr) merged.rotatorTrackOnlyWhenQsoActive = m_chkRotatorTrackOnlyQso->isChecked();
    if (QTabWidget *rotTabs = (m_rotatorPage != nullptr ? m_rotatorPage->findChild<QTabWidget *>(QStringLiteral("rotatorProfileTabs")) : nullptr)) {
        merged.rotatorActiveProfile = qBound(0, rotTabs->currentIndex(), 2);
    } else {
        merged.rotatorActiveProfile = qBound(0, merged.rotatorActiveProfile, 2);
    }

    for (int i = 0; i < 3; ++i) {
        auto findLine = [this, i](const QString &name) { return m_rotatorPage != nullptr ? m_rotatorPage->findChild<QLineEdit *>(QStringLiteral("%1_%2").arg(name).arg(i)) : nullptr; };
        auto findCombo = [this, i](const QString &name) { return m_rotatorPage != nullptr ? m_rotatorPage->findChild<QComboBox *>(QStringLiteral("%1_%2").arg(name).arg(i)) : nullptr; };
        auto findSpin = [this, i](const QString &name) { return m_rotatorPage != nullptr ? m_rotatorPage->findChild<QSpinBox *>(QStringLiteral("%1_%2").arg(name).arg(i)) : nullptr; };
        auto findDSpin = [this, i](const QString &name) { return m_rotatorPage != nullptr ? m_rotatorPage->findChild<QDoubleSpinBox *>(QStringLiteral("%1_%2").arg(name).arg(i)) : nullptr; };
        auto findCheck = [this, i](const QString &name) { return m_rotatorPage != nullptr ? m_rotatorPage->findChild<QCheckBox *>(QStringLiteral("%1_%2").arg(name).arg(i)) : nullptr; };

        AppSettings::RotatorProfileSettings &rp = merged.rotatorProfiles[i];
        if (QLineEdit *w = findLine(QStringLiteral("rotatorLabel"))) rp.label = w->text().trimmed();
        if (rp.label.isEmpty()) rp.label = QStringLiteral("Rotator %1").arg(i + 1);
        if (QListWidget *w = (m_rotatorPage != nullptr ? m_rotatorPage->findChild<QListWidget *>(QStringLiteral("rotatorPeakAlgorithm_%1").arg(i)) : nullptr)) {
            if (w->currentItem() != nullptr && (w->currentItem()->flags() & Qt::ItemIsEnabled)) {
                rp.peakSearchAlgorithm = w->currentItem()->data(Qt::UserRole).toString().trimmed();
            }
        }
        if (QComboBox *w = findCombo(QStringLiteral("rotatorModel"))) rp.hamlibModel = rotatorModelFromCombo(w, rp.hamlibModel);
        if (QComboBox *w = findCombo(QStringLiteral("rotatorGeometryPreset"))) rp.azimuthGeometryPreset = w->currentData().toString().trimmed();
        if (rp.azimuthGeometryPreset.isEmpty()) rp.azimuthGeometryPreset = rp.overlap ? QStringLiteral("yaesu-450") : QStringLiteral("north-stop-360");
        if (QComboBox *w = findCombo(QStringLiteral("rotatorPath"))) rp.path = w->currentText().trimmed();
        if (QComboBox *w = findCombo(QStringLiteral("rotatorBaud"))) rp.baudRate = w->currentData().toInt();
        if (QSpinBox *w = findSpin(QStringLiteral("rotatorPollMs"))) rp.pollIntervalMs = w->value();
        if (QCheckBox *w = findCheck(QStringLiteral("rotatorUseElevation"))) rp.useElevation = w->isChecked();
        if (QCheckBox *w = findCheck(QStringLiteral("rotatorOverlap"))) rp.overlap = w->isChecked();
        if (QCheckBox *w = findCheck(QStringLiteral("rotatorAutoReverseOnStall"))) rp.autoReverseOnStall = w->isChecked();
        if (QDoubleSpinBox *w = findDSpin(QStringLiteral("rotatorAzStopDeg"))) rp.azimuthStopDeg = w->value();
        if (QSpinBox *w = findSpin(QStringLiteral("rotatorNoMovementTimeoutMs"))) rp.noMovementTimeoutMs = w->value();
        if (QDoubleSpinBox *w = findDSpin(QStringLiteral("rotatorNoMovementThresholdDeg"))) rp.noMovementThresholdDeg = w->value();
        if (QDoubleSpinBox *w = findDSpin(QStringLiteral("rotatorParkAz"))) rp.parkAzimuth = w->value();
        if (QDoubleSpinBox *w = findDSpin(QStringLiteral("rotatorParkEl"))) rp.parkElevation = w->value();
        if (QSpinBox *w = findSpin(QStringLiteral("rotatorTolerance"))) rp.targetToleranceDeg = w->value();
        if (QDoubleSpinBox *w = findDSpin(QStringLiteral("rotatorAntennaBeamWidth"))) rp.antennaBeamWidthDeg = w->value();
        if (QDoubleSpinBox *w = findDSpin(QStringLiteral("rotatorAzMin"))) rp.azimuthMinDeg = w->value();
        if (QDoubleSpinBox *w = findDSpin(QStringLiteral("rotatorAzMax"))) rp.azimuthMaxDeg = w->value();
        if (QDoubleSpinBox *w = findDSpin(QStringLiteral("rotatorElMin"))) rp.elevationMinDeg = w->value();
        if (QDoubleSpinBox *w = findDSpin(QStringLiteral("rotatorElMax"))) rp.elevationMaxDeg = w->value();
        if (QDoubleSpinBox *w = findDSpin(QStringLiteral("rotatorAzMsPerDeg"))) rp.azimuthMsPerDeg = w->value();
        if (QDoubleSpinBox *w = findDSpin(QStringLiteral("rotatorElMsPerDeg"))) rp.elevationMsPerDeg = w->value();
        if (QSpinBox *w = findSpin(QStringLiteral("rotatorStartupDelayMs"))) rp.startupDelayMs = w->value();
        if (QSpinBox *w = findSpin(QStringLiteral("rotatorSettleDelayMs"))) rp.settleDelayMs = w->value();
        if (QSpinBox *w = findSpin(QStringLiteral("rotatorTxGuardMarginMs"))) rp.txGuardMarginMs = w->value();

        QVector<AppSettings::RotatorBandSettings> rows = rotatorBandRowsForProfile(rp);
        QStringList enabledBands;
        for (int rowIndex = 0; rowIndex < rows.size(); ++rowIndex) {
            AppSettings::RotatorBandSettings &row = rows[rowIndex];
            if (QCheckBox *w = (m_rotatorPage != nullptr ? m_rotatorPage->findChild<QCheckBox *>(QStringLiteral("rotatorBandUse_%1_%2").arg(i).arg(rowIndex)) : nullptr)) {
                row.enabled = w->isChecked();
            }
            if (QDoubleSpinBox *w = (m_rotatorPage != nullptr ? m_rotatorPage->findChild<QDoubleSpinBox *>(QStringLiteral("rotatorBandAzSpan_%1_%2").arg(i).arg(rowIndex)) : nullptr)) {
                row.azimuthSearchSpanDeg = w->value();
            }
            if (QDoubleSpinBox *w = (m_rotatorPage != nullptr ? m_rotatorPage->findChild<QDoubleSpinBox *>(QStringLiteral("rotatorBandElSpan_%1_%2").arg(i).arg(rowIndex)) : nullptr)) {
                row.elevationSearchSpanDeg = w->value();
            }
            if (QCheckBox *w = (m_rotatorPage != nullptr ? m_rotatorPage->findChild<QCheckBox *>(QStringLiteral("rotatorBandAutoPeak_%1_%2").arg(i).arg(rowIndex)) : nullptr)) {
                row.autoPeakEnabled = w->isChecked();
            }
            if (row.enabled) {
                enabledBands << row.band;
            }
        }
        rp.bandSettings = rows;
        rp.bandsCsv = enabledBands.join(QStringLiteral(","));
        const auto axisMode = rp.useElevation ? mm::RotatorPeakSearch::AxisMode::AzimuthElevation
                                              : mm::RotatorPeakSearch::AxisMode::AzimuthOnly;
        if (!mm::RotatorPeakSearch::isCompatible(rp.peakSearchAlgorithm, axisMode)) {
            rp.peakSearchAlgorithm = mm::RotatorPeakSearch::defaultAlgorithm(axisMode);
        }
    }

    if (QTableWidget *bandTable = (m_rotatorPage != nullptr ? m_rotatorPage->findChild<QTableWidget *>(QStringLiteral("rotatorCommonBandTable")) : nullptr)) {
        QVector<AppSettings::RotatorBandSettings> perProfileRows[3];
        for (int profileIndex = 0; profileIndex < 3; ++profileIndex) {
            perProfileRows[profileIndex] = defaultRotatorBandRowsForUi();
            for (AppSettings::RotatorBandSettings &row : perProfileRows[profileIndex]) {
                row.enabled = false;
                row.autoPeakEnabled = false;
            }
        }
        QStringList enabledBands[3];
        const QVector<AppSettings::RotatorBandSettings> baseRows = defaultRotatorBandRowsForUi();
        const int rowCount = qMin(bandTable->rowCount(), baseRows.size());
        for (int rowIndex = 0; rowIndex < rowCount; ++rowIndex) {
            int ownerProfile = 0;
            if (QComboBox *owner = bandTable->findChild<QComboBox *>(QStringLiteral("rotatorBandOwner_%1").arg(rowIndex))) {
                ownerProfile = owner->currentData().toInt();
            }
            double azSpan = baseRows.at(rowIndex).azimuthSearchSpanDeg;
            double elSpan = baseRows.at(rowIndex).elevationSearchSpanDeg;
            bool autoPeak = false;
            if (QDoubleSpinBox *w = bandTable->findChild<QDoubleSpinBox *>(QStringLiteral("rotatorCommonBandAzSpan_%1").arg(rowIndex))) {
                azSpan = w->value();
            }
            if (QDoubleSpinBox *w = bandTable->findChild<QDoubleSpinBox *>(QStringLiteral("rotatorCommonBandElSpan_%1").arg(rowIndex))) {
                elSpan = w->value();
            }
            if (QCheckBox *w = bandTable->findChild<QCheckBox *>(QStringLiteral("rotatorCommonBandAutoPeak_%1").arg(rowIndex))) {
                autoPeak = w->isChecked();
            }
            for (int profileIndex = 0; profileIndex < 3; ++profileIndex) {
                if (rowIndex >= perProfileRows[profileIndex].size()) continue;
                AppSettings::RotatorBandSettings &row = perProfileRows[profileIndex][rowIndex];
                row.band = baseRows.at(rowIndex).band;
                row.azimuthSearchSpanDeg = qBound(0.0, azSpan, 180.0);
                row.elevationSearchSpanDeg = qBound(0.0, elSpan, 180.0);
                row.enabled = (ownerProfile == profileIndex + 1);
                row.autoPeakEnabled = row.enabled && autoPeak;
                if (row.enabled) {
                    enabledBands[profileIndex] << row.band;
                }
            }
        }
        for (int profileIndex = 0; profileIndex < 3; ++profileIndex) {
            merged.rotatorProfiles[profileIndex].bandSettings = perProfileRows[profileIndex];
            merged.rotatorProfiles[profileIndex].bandsCsv = enabledBands[profileIndex].join(QStringLiteral(","));
        }
    }

    // Keep legacy aliases synchronized with profile 1.
    merged.rotatorHamlibModel = merged.rotatorProfiles[0].hamlibModel;
    merged.rotatorPath = merged.rotatorProfiles[0].path;
    merged.rotatorBaudRate = merged.rotatorProfiles[0].baudRate;
    merged.rotatorPollIntervalMs = merged.rotatorProfiles[0].pollIntervalMs;
    merged.rotatorUseElevation = merged.rotatorProfiles[0].useElevation;
    merged.rotatorParkAzimuth = merged.rotatorProfiles[0].parkAzimuth;
    merged.rotatorParkElevation = merged.rotatorProfiles[0].parkElevation;
    merged.rotatorTargetToleranceDeg = merged.rotatorProfiles[0].targetToleranceDeg;

    // FT live decode depth is controlled from the FT decode tab; the general
    // settings dialog must preserve it instead of forcing single-pass.
    merged.ft8LiveDecodeDepth = m_initialSettings.ft8LiveDecodeDepth;
    if (merged.ft8LiveDecodeDepth == "deep") {
        merged.ft8LiveDecodeDepth = "adaptive";
    }
    merged.ft8DeepDecode = (merged.ft8LiveDecodeDepth == "adaptive");
    merged.ft8DspPlusDecode = false;

    m_resultSettings = merged;
}

void AppSettingsDialog::updateRotatorEndpointWarning()
{
    if (m_lblRotatorEndpointWarning == nullptr) {
        return;
    }

    // Build the warning from the current dialog state, not only from the
    // initial settings snapshot.  This prevents false rotator/PTT warnings
    // after the user changes PTT from serial RTS/DTR to CAT/Hamlib inside the
    // same Settings dialog.
    collectSettings();
    AppSettings probe = m_resultSettings;

    const QString conflict = rotatorEndpointConflictText(probe);
    if (conflict.isEmpty()) {
        m_lblRotatorEndpointWarning->setVisible(false);
        m_lblRotatorEndpointWarning->clear();
        return;
    }

    m_lblRotatorEndpointWarning->setText(L(QStringLiteral("Warning")) + QStringLiteral(": ") + L(conflict));
    m_lblRotatorEndpointWarning->setVisible(true);
}

bool AppSettingsDialog::rotatorEndpointConflictRequiresConfirmation() const
{
    return !rotatorEndpointConflictText(m_resultSettings).isEmpty();
}

void AppSettingsDialog::accept()
{
    collectSettings();
    const QString conflict = rotatorEndpointConflictText(m_resultSettings);
    if (!conflict.isEmpty()) {
        const QMessageBox::StandardButton answer = QMessageBox::warning(
            this,
            L(QStringLiteral("Rotator endpoint conflict")),
            L(conflict) + QStringLiteral("\n\n") +
                L(QStringLiteral("Recommended action: assign CatRotator a dedicated serial port or a dedicated rotctld TCP endpoint before enabling auto-connect.")),
            QMessageBox::Cancel | QMessageBox::Ok,
            QMessageBox::Cancel);
        if (answer != QMessageBox::Ok) {
            updateRotatorEndpointWarning();
            return;
        }
    }
    QDialog::accept();
}
