// SPDX-License-Identifier: GPL-3.0-only
#include "LogbookWindow.h"
#include "ContactStore.h"
#include "utils/CockpitTheme.h"
#include "core/LogParam.h"
#include "core/MembershipQE.h"
#include "data/Data.h"
#include "data/BandPlan.h"
#include <QTimer>
#include <QSignalBlocker>
#include <cmath>
#include "data/StationProfile.h"
#include "service/clublog/ClubLog.h"
#include "service/cloudlog/Cloudlog.h"
#include "service/eqsl/Eqsl.h"
#include "service/hamqth/HamQTH.h"
#include "service/hrdlog/HRDLog.h"
#include "service/kstchat/KSTChat.h"
#include "service/lotw/Lotw.h"
#include "service/qrzcom/QRZ.h"
#include "ui/AwardsDialog.h"
#include "ui/CabrilloExportDialog.h"
#include "ui/CabrilloTemplateDialog.h"
#include "ui/ChatWidget.h"
#include "ui/DXCCSubmissionDialog.h"
#include "ui/DownloadQSLDialog.h"
#include "ui/ExportDialog.h"
#include "ui/ImportDialog.h"
#include "ui/LogbookWidget.h"
#include "ui/QSLGalleryDialog.h"
#include "ui/QSLImportStatDialog.h"
#include "ui/QSLPrintLabelDialog.h"
#include "ui/QSOFilterDialog.h"
#include "ui/StatisticsWidget.h"
#include "ui/UploadQSODialog.h"

#include <QApplication>
#include <QDesktopServices>
#include <QGridLayout>
#include <QLabel>
#include <QFrame>
#include <QPushButton>
#include <QSplitter>
#include <QVBoxLayout>
#include <QPixmap>
#include <QUrl>
#include <QCloseEvent>
#include <QComboBox>
#include <QDateTimeEdit>
#include <QDialogButtonBox>
#include <QDockWidget>
#include <QFormLayout>
#include <QInputDialog>
#include <QKeySequence>
#include <QLineEdit>
#include <QMenuBar>
#include <QProgressDialog>
#include <QSqlError>
#include <QMessageBox>
#include <QSettings>
#include <QSpinBox>
#include <QSqlQuery>
#include <QStatusBar>
#include <QTabWidget>
#include <QUuid>
#include <functional>
#include <vector>
#include <QCheckBox>
#include <QScrollArea>

namespace {

QLineEdit *line(QFormLayout *form, const QString &label, const QString &value = {}, bool secret = false)
{
    auto *editor = new QLineEdit(value);
    if (secret)
        editor->setEchoMode(QLineEdit::Password);
    form->addRow(label, editor);
    return editor;
}

void addButtons(QVBoxLayout *layout, QDialog &dialog)
{
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel);
    layout->addWidget(buttons);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
}

template<typename Dialog>
void addDialog(QMenu *menu, const QString &label, QWidget *parent,
               std::function<void()> after = {})
{
    menu->addAction(label, parent, [parent, after] {
        Dialog dialog(parent);
        dialog.exec();
        if (after)
            after();
    });
}

} // namespace

LogbookWindow::LogbookWindow() : m_logbook(new LogbookWidget(this))
{
    setWindowTitle(tr("QLog — MadModem"));
    resize(1150, 720);
    setDockOptions(AllowNestedDocks | AllowTabbedDocks | GroupedDragging);
    auto *splitter = new QSplitter(Qt::Vertical, this);
    splitter->setObjectName(QStringLiteral("qlogWorkspace"));
    splitter->addWidget(m_logbook);
    splitter->addWidget(buildContactEditor());
    splitter->setCollapsible(0, false);
    splitter->setCollapsible(1, false);
    splitter->setStretchFactor(0, 1);
    splitter->setSizes({480, 240});
    m_workspace = splitter;
    setCentralWidget(splitter);

    auto *file = menuBar()->addMenu(tr("&File"));
    addDialog<ImportDialog>(file, tr("&Import ADIF…"), this, [this] { contactsChanged(); });
    addDialog<ExportDialog>(file, tr("&Export ADIF…"), this, [this] { contactsChanged(); });
    file->addSeparator();
    file->addAction(tr("&Close"), this, &QWidget::close)->setShortcut(QKeySequence::Close);

    auto *log = menuBar()->addMenu(tr("&Logbook"));
    log->addAction(tr("&Add QSO…"), this, &LogbookWindow::addContact)->setShortcut(QKeySequence::New);
    log->addSeparator();
    log->addAction(tr("MadModem station settings…"), this, [this] { emit settingsRequested("station"); });
    log->addAction(tr("Station award references…"), this, &LogbookWindow::editStationReferences);
    addDialog<QSOFilterDialog>(log, tr("Manage &filters…"), this, [this] { m_logbook->refreshUserFilter(); });
    log->addAction(tr("Club &member lookup…"), this, [this] {
        const auto call = QInputDialog::getText(this, tr("Club member lookup"), tr("Callsign"));
        if (call.trimmed().isEmpty())
            return;
        QStringList matches;
        for (const auto &member : MembershipQE::instance()->query(call.trimmed().toUpper()))
            matches << QStringLiteral("%1 — %2").arg(member.getClubInfo(), member.getID());
        QMessageBox::information(this, tr("Club member lookup"),
                                 matches.isEmpty() ? tr("No membership found in the enabled lists.") : matches.join(QLatin1Char('\n')));
    });
    log->addAction(tr("Manage &club lists…"), this, [this] {
        const auto current = MembershipQE::getEnabledClubLists();
        QDialog dialog(this);
        dialog.setWindowTitle(tr("Club lists"));
        auto *layout = new QVBoxLayout(&dialog);
        auto *scroll = new QScrollArea;
        scroll->setWidgetResizable(true);
        auto *contents = new QWidget;
        auto *list = new QVBoxLayout(contents);
        scroll->setWidget(contents);
        layout->addWidget(scroll);
        QList<QCheckBox *> boxes;
        QSqlQuery query(QStringLiteral("SELECT DISTINCT short_desc FROM membership_directory ORDER BY short_desc"));
        while (query.next()) {
            auto *box = new QCheckBox(query.value(0).toString());
            box->setChecked(current.contains(box->text()));
            list->addWidget(box);
            boxes << box;
        }
        if (boxes.isEmpty()) {
            QMessageBox::information(this, tr("Club lists"), tr("The reference list will be available after it downloads and QLog restarts."));
            return;
        }
        addButtons(layout, dialog);
        if (dialog.exec() != QDialog::Accepted)
            return;
        QStringList clubs;
        for (const auto *box : boxes)
            if (box->isChecked())
                clubs << box->text();
        MembershipQE::saveEnabledClubLists(clubs);
        MembershipQE::instance()->updateLists();
        m_logbook->refreshClubFilter();
    });
    log->addSeparator();

    auto *contest = menuBar()->addMenu(tr("&Contest"));
    contest->addAction(tr("Log contest &QSO…"), this, [this] {
        m_details->setCurrentWidget(m_contest);
        addContact();
    });
    addDialog<CabrilloExportDialog>(contest, tr("Export &Cabrillo…"), this);
    addDialog<CabrilloTemplateDialog>(contest, tr("Cabrillo &templates…"), this);

    auto *awards = log->addMenu(tr("&Awards"));
    awards->addAction(tr("&Worked and confirmed…"), this, [this] {
        auto *dialog = new AwardsDialog(this);
        dialog->setAttribute(Qt::WA_DeleteOnClose);
        connect(dialog, &AwardsDialog::awardConditionSelected, m_logbook, &LogbookWidget::filterCountryBand);
        connect(dialog, &QDialog::finished, m_logbook, &LogbookWidget::restoreFilters);
        dialog->show();
    });
    addDialog<DXCCSubmissionDialog>(awards, tr("&DXCC submission…"), this);
    awards->addAction(tr("Download LoTW DXCC &credits…"), this, &LogbookWindow::downloadLotwCredits);

    auto *online = menuBar()->addMenu(tr("&Online and QSL"));
    online->addAction(tr("&Accounts…"), this, [this] { openOnlineAccounts(); });
    addDialog<UploadQSODialog>(online, tr("&Upload QSOs…"), this, [this] { contactsChanged(); });
    addDialog<DownloadQSLDialog>(online, tr("&Download confirmations…"), this, [this] { contactsChanged(); });
    online->addSeparator();
    addDialog<QSLGalleryDialog>(online, tr("QSL &gallery…"), this);
    addDialog<QSLPrintLabelDialog>(online, tr("&Print QSL cards and labels…"), this, [this] { contactsChanged(); });

    auto *view = menuBar()->addMenu(tr("&View"));
    const auto dock = [this, view](const QString &title, const QString &name, QWidget *panel, Qt::DockWidgetArea area) {
        auto *dock = new QDockWidget(title, this);
        dock->setObjectName(name);
        dock->setWidget(panel);
        addDockWidget(area, dock);
        dock->hide();
        view->addAction(dock->toggleViewAction());
    };
    m_statistics = new StatisticsWidget(this);
    dock(tr("Station statistics"), QStringLiteral("stationStatistics"), m_statistics, Qt::BottomDockWidgetArea);
    auto *chat = new ChatWidget(this);
    dock(tr("ON4KST chat"), QStringLiteral("kstChat"), chat, Qt::RightDockWidgetArea);
    connect(m_logbook, &LogbookWidget::logbookUpdated, m_statistics, &StatisticsWidget::refreshWidget);
    connect(m_logbook, &LogbookWidget::contactDeleted, chat, &ChatWidget::updateSpotsDupeWhenQSODeleted);
    connect(m_logbook, &LogbookWidget::deletedEntities, chat, &ChatWidget::updateSpotsDxccStatus);
    connect(this, &LogbookWindow::stationChanged, chat, &ChatWidget::reloadStationProfile);
    connect(StationProfilesManager::instance(), &ProfileSignalSlot::profileChanged, this, &LogbookWindow::stationChanged);
    connect(chat, &ChatWidget::configurationRequested, this, [this] { openOnlineAccounts(true); });
    view->addSeparator();
    view->addAction(tr("Logbook &columns…"), m_logbook, &LogbookWidget::displayedColumns);

    MadModemUi::installCockpitMainWindowChrome(this);
    QSettings layout;
    restoreGeometry(layout.value(QStringLiteral("IntegratedLogbook/geometry")).toByteArray());
    restoreState(layout.value(QStringLiteral("IntegratedLogbook/layout2")).toByteArray());
    splitter->restoreState(layout.value(QStringLiteral("IntegratedLogbook/workspace")).toByteArray());
    refreshAppearance();
}

void LogbookWindow::closeEvent(QCloseEvent *event)
{
    if (hasDraft() && QMessageBox::question(this, tr("Close logbook"), tr("Discard the unsaved QSO?"),
            QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Cancel) != QMessageBox::Discard) {
        event->ignore();
        return;
    }
    QSettings settings;
    settings.setValue(QStringLiteral("IntegratedLogbook/geometry"), saveGeometry());
    settings.setValue(QStringLiteral("IntegratedLogbook/layout2"), saveState());
    settings.setValue(QStringLiteral("IntegratedLogbook/workspace"), m_workspace->saveState());
    m_logbook->finalizeBeforeAppExit();
    QMainWindow::closeEvent(event);
}

void LogbookWindow::contactsChanged()
{
    Data::instance()->clearDXCCStatusCache();
    m_logbook->updateTable();
    m_statistics->refreshWidget();
}

void LogbookWindow::downloadLotwCredits()
{
    if ( LotwBase::getUsername().isEmpty() )
    {
        QMessageBox::warning(this,
                             tr("QLog Warning"),
                             tr("LoTW is not configured properly.<p>Please, use <b>Settings</b> dialog to configure it.</p>"));
        return;
    }

    QSqlQuery entityQuery;
    if ( !entityQuery.exec("SELECT my_dxcc, "
                           "       MAX(NULLIF(TRIM(my_country_intl), '')) AS my_country, "
                           "       CASE WHEN LENGTH(GROUP_CONCAT(station_callsign, ', ')) > 50 "
                           "            THEN SUBSTR(GROUP_CONCAT(station_callsign, ', '), 1, 50) || '...' "
                           "            ELSE GROUP_CONCAT(station_callsign, ', ') END AS station_callsigns "
                           "FROM ("
                           "    SELECT DISTINCT my_dxcc, "
                           "           my_country_intl, "
                           "           UPPER(NULLIF(TRIM(station_callsign), '')) AS station_callsign "
                           "    FROM contacts "
                           "    WHERE my_dxcc IS NOT NULL AND my_dxcc > 0"
                           ") "
                           "GROUP BY my_dxcc "
                           "ORDER BY my_dxcc") )
    {
        QMessageBox::critical(this,
                              tr("QLog Error"),
                              tr("Cannot load local DXCC entities from the logbook: ") + entityQuery.lastError().text());
        return;
    }

    QStringList items;
    QMap<QString, QString> itemToEntity;

    while ( entityQuery.next() )
    {
        const QString entity = entityQuery.value(0).toString();
        const QString country = entityQuery.value(1).toString();
        const QString callsigns = entityQuery.value(2).toString();

        QString item = QString("%1 - %2").arg(entity,
                                              country.isEmpty() ? tr("Unknown DXCC Entity") : country);
        if ( !callsigns.isEmpty() )
            item += QString(" (%1)").arg(callsigns);

        items << item;
        itemToEntity.insert(item, entity);
    }

    if ( items.isEmpty() )
    {
        QMessageBox::warning(this,
                             tr("QLog Warning"),
                             tr("Cannot determine a local DXCC entity from logbook contacts."));
        return;
    }

    bool ok = false;
    const QString selectedItem = QInputDialog::getItem(this,
                                                       tr("LoTW DXCC Credits"),
                                                       tr("Select the local DXCC entity for which LoTW DXCC credits will be downloaded:"),
                                                       items,
                                                       0,
                                                       false,
                                                       &ok);
    if ( !ok )
        return;

    const QString selectedEntity = itemToEntity.value(selectedItem);

    LotwDXCCCreditDownloader *downloader = new LotwDXCCCreditDownloader(this);
    QProgressDialog *progressDialog = new QProgressDialog("", tr("Cancel"), 0, 0, this);
    progressDialog->setWindowTitle(tr("LoTW DXCC Credit Download"));
    progressDialog->setWindowModality(Qt::WindowModal);
    progressDialog->setRange(0, 0);
    progressDialog->setAttribute(Qt::WA_DeleteOnClose, true);
    progressDialog->setLabelText(tr("Downloading LoTW DXCC credits"));
    progressDialog->show();

    connect(downloader, &LotwDXCCCreditDownloader::downloadProgress,
            progressDialog, &QProgressDialog::setValue);

    connect(downloader, &LotwDXCCCreditDownloader::downloadStarted, this, [progressDialog]
    {
        progressDialog->setLabelText(tr("Processing LoTW DXCC credits"));
        progressDialog->setRange(0, 100);
    });

    connect(downloader, &LotwDXCCCreditDownloader::downloadComplete, this,
            [this, downloader, progressDialog](const QSLMergeStat &stats)
    {
        progressDialog->done(QDialog::Accepted);
        downloader->deleteLater();
        contactsChanged();

        QSLImportStatDialog statDialog(stats, this);
        statDialog.setWindowTitle(tr("LoTW DXCC Credit Import Summary"));
        statDialog.exec();
    });

    connect(downloader, &LotwDXCCCreditDownloader::downloadFailed, this,
            [this, downloader, progressDialog](const QString &error)
    {
        progressDialog->done(QDialog::Accepted);
        QMessageBox::critical(this, tr("QLog Error"), tr("LoTW DXCC credit import failed: ") + error);
        downloader->deleteLater();
    });

    connect(progressDialog, &QProgressDialog::canceled, this, [downloader]()
    {
        downloader->abortDownload();
        downloader->deleteLater();
    });

    downloader->downloadCredits(selectedEntity);
}

void LogbookWindow::openOnlineAccounts(bool on4kst)
{
    QDialog dialog(this);
    dialog.setWindowTitle(tr("QLog online accounts"));
    auto *layout = new QVBoxLayout(&dialog);
    auto *tabs = new QTabWidget;
    layout->addWidget(tabs);
    std::vector<std::function<void()>> save;
    const auto tab = [tabs](const QString &name) {
        auto *page = new QWidget;
        tabs->addTab(page, name);
        return new QFormLayout(page);
    };
    const auto credential = [&save, this](QFormLayout *form, const QString &nameLabel, const QString &name,
                                           const QString &secretLabel,
                                           const std::function<void(const QString &, const QString &)> &write) {
        auto *user = line(form, nameLabel, name);
        auto *secret = line(form, secretLabel, {}, true);
        secret->setPlaceholderText(tr("Enter a new value to update it"));
        save.emplace_back([name, user, secret, write] {
            if (user->text().trimmed() != name || !secret->text().isEmpty())
                write(user->text().trimmed(), secret->text());
        });
    };
    const auto value = [&save](QFormLayout *form, const QString &label, const QString &initial,
                               const std::function<void(const QString &)> &write) {
        auto *editor = line(form, label, initial);
        save.emplace_back([editor, write] { write(editor->text().trimmed()); });
    };
    auto *callbooks = tab(tr("Callbooks"));
    auto *primary = new QComboBox;
    auto *secondary = new QComboBox;
    for (auto *box : {primary, secondary}) {
        box->addItem(tr("None"), GenericCallbook::CALLBOOK_NAME);
        box->addItem(QStringLiteral("HamQTH"), HamQTHCallbook::CALLBOOK_NAME);
        box->addItem(QStringLiteral("QRZ.com"), QRZCallbook::CALLBOOK_NAME);
    }
    primary->setCurrentIndex(qMax(0, primary->findData(LogParam::getPrimaryCallbook(GenericCallbook::CALLBOOK_NAME))));
    secondary->setCurrentIndex(qMax(0, secondary->findData(LogParam::getSecondaryCallbook(GenericCallbook::CALLBOOK_NAME))));
    callbooks->addRow(tr("Primary"), primary);
    callbooks->addRow(tr("Secondary"), secondary);
    save.emplace_back([primary, secondary] {
        LogParam::setPrimaryCallbook(primary->currentData().toString());
        LogParam::setSecondaryCallbook(secondary->currentData().toString());
    });
    credential(callbooks, tr("HamQTH username"), HamQTHBase::getUsername(), tr("HamQTH password"), HamQTHBase::saveUsernamePassword);
    if (qApp->property("settingsFile").toString().isEmpty()) {
        credential(callbooks, tr("QRZ.com username"), QRZBase::getUsername(), tr("QRZ.com password"), QRZBase::saveUsernamePassword);
    } else {
        const auto user = QRZBase::madModemUsername();
        line(callbooks, tr("QRZ.com username"), user.isEmpty() ? QRZBase::getUsername() : user)->setReadOnly(true);
        auto *settings = new QPushButton(tr("Open MadModem settings…"));
        callbooks->addRow(settings);
        connect(settings, &QPushButton::clicked, this, [this] { emit settingsRequested("qrz"); });
    }

    auto *lotw = tab(QStringLiteral("LoTW"));
    credential(lotw, tr("Username"), LotwBase::getUsername(), tr("Password"), LotwBase::saveUsernamePassword);
    value(lotw, tr("Trusted QSL executable"), LotwBase::getTQSLPath(LotwBase::findTQSLPath()), LotwBase::saveTQSLPath);
    credential(tab(QStringLiteral("eQSL")), tr("Username"), EQSLBase::getUsername(), tr("Password"), EQSLBase::saveUsernamePassword);

    auto *qrz = tab(QStringLiteral("QRZ Logbook"));
    auto *qrzKey = line(qrz, tr("API key"), {}, true);
    save.emplace_back([qrzKey] {
        if (!qrzKey->text().isEmpty())
            QRZBase::saveLogbookAPIKey(qrzKey->text(), QRZBase::getInternalAPIUsername());
    });
    credential(tab(QStringLiteral("Club Log")), tr("Email"), ClubLogBase::getEmail(), tr("Password"), ClubLogBase::saveUsernamePassword);
    credential(tab(QStringLiteral("HRDLog.net")), tr("Callsign"), HRDLogBase::getRegisteredCallsign(), tr("Upload code"), HRDLogBase::saveUploadCode);

    auto *cloud = tab(QStringLiteral("Cloudlog / Wavelog"));
    value(cloud, tr("API endpoint"), CloudlogBase::getAPIEndpoint(), CloudlogBase::setAPIEndpoint);
    auto *cloudKey = line(cloud, tr("API key"), {}, true);
    auto *stationId = new QSpinBox;
    stationId->setRange(0, 10000000);
    stationId->setValue(int(LogParam::getCloudlogStationID()));
    cloud->addRow(tr("Station ID"), stationId);
    save.emplace_back([cloudKey, stationId] {
        if (!cloudKey->text().isEmpty())
            CloudlogBase::saveLogbookAPIKey(cloudKey->text());
        LogParam::setCloudlogStationID(uint(stationId->value()));
    });
    credential(tab(QStringLiteral("ON4KST")), tr("Username"), KSTChat::getUsername(), tr("Password"), KSTChat::saveUsernamePassword);
    if (on4kst)
        tabs->setCurrentIndex(tabs->count() - 1);
    addButtons(layout, dialog);
    if (dialog.exec() == QDialog::Accepted) {
        for (const auto &write : save)
            write();
        m_logbook->reloadSetting();
        emit stationChanged();
    }
}

void LogbookWindow::editStationReferences()
{
    auto *profiles = StationProfilesManager::instance();
    auto station = profiles->getCurProfile1();
    if (station.callsign.isEmpty()) {
        emit settingsRequested("station");
        return;
    }
    QDialog dialog(this);
    dialog.setWindowTitle(tr("Station award references…"));
    auto *layout = new QVBoxLayout(&dialog);
    auto *form = new QFormLayout;
    layout->addLayout(form);
    auto *identity = new QLabel(station.profileName);
    identity->setTextFormat(Qt::PlainText);
    form->addRow(tr("My station"), identity);
    const QList<QPair<QString, QString StationProfile::*>> fields{
        {tr("Country"), &StationProfile::country}, {tr("County"), &StationProfile::county},
        {"IOTA", &StationProfile::iota}, {"POTA", &StationProfile::pota}, {"SOTA", &StationProfile::sota},
        {"WWFF", &StationProfile::wwff}, {"SIG", &StationProfile::sig}, {"SIG Info", &StationProfile::sigInfo},
        {"VUCC", &StationProfile::vucc}, {"DARC DOK", &StationProfile::darcDOK}
    };
    QList<QLineEdit *> editors;
    for (const auto &field : fields)
        editors << line(form, field.first, station.*field.second);
    const auto number = [form](const QString &label, int value, int maximum) {
        auto *box = new QSpinBox;
        box->setRange(0, maximum);
        box->setSpecialValueText(tr("None"));
        box->setValue(value);
        form->addRow(label, box);
        return box;
    };
    auto *dxcc = number(QStringLiteral("DXCC"), station.dxcc, 999);
    auto *cq = number(tr("CQ zone"), station.cqz, 40);
    auto *itu = number(tr("ITU zone"), station.ituz, 90);
    addButtons(layout, dialog);
    if (dialog.exec() != QDialog::Accepted) return;
    const auto active = profiles->getCurProfile1();
    if (active.profileName != station.profileName) {
        QMessageBox::information(this, tr("My station"), tr("The active station changed. Reopen its references."));
        return;
    }
    station = active;
    station.dxcc = dxcc->value();
    station.cqz = cq->value();
    station.ituz = itu->value();
    for (int i = 0; i < fields.size(); ++i)
        station.*fields.at(i).second = editors.at(i)->text().trimmed();
    QString error;
    if (!profiles->storeSelected(station, error))
        QMessageBox::warning(this, tr("My station"), error);
}

void LogbookWindow::applyOperatingDefaults()
{
    if (hasDraft()) return;
    const auto mode = qApp->property("mode").toString();
    if (!mode.isEmpty()) m_mode->setCurrentText(mode);
    m_frequency->setText(qApp->property("frequency").toString());
}

void LogbookWindow::beginDraft()
{
    if (m_draft) return;
    m_draftStation = StationProfilesManager::instance()->getCurProfile1();
    m_draftRig = qApp->property("rig").toString();
    m_draftAntenna = qApp->property("antenna").toString();
    m_draft = true;
}

void LogbookWindow::refreshAppearance()
{
    MadModemUi::polishCockpitWidgetTree(this);
    m_statistics->refreshWidget();
}

bool LogbookWindow::hasDraft() const
{
    return m_draft;
}

void LogbookWindow::addContact()
{
    m_entryCall->setFocus();
    m_entryCall->selectAll();
}

QWidget *LogbookWindow::buildContactEditor()
{
    auto *profiles = StationProfilesManager::instance();
    auto *editor = new QWidget(this);
    editor->setObjectName(QStringLiteral("newContactWidget"));
    auto *layout = new QVBoxLayout(editor);
    layout->setContentsMargins(7, 4, 7, 4);
    auto *main = new QGridLayout;
    layout->addLayout(main);

    const auto edit = [main](const QString &label, int row, int column, int span = 1) {
        auto *field = new QLineEdit;
        auto *caption = new QLabel(label);
        caption->setBuddy(field);
        main->addWidget(caption, row, column, 1, span);
        main->addWidget(field, row + 1, column, 1, span);
        return field;
    };
    auto *call = edit(tr("Callsign"), 0, 0, 2);
    call->setObjectName(QStringLiteral("newQsoCallsign"));
    m_entryCall = call;
    auto *sent = edit(tr("Report sent"), 0, 2);
    auto *received = edit(tr("Report received"), 0, 3);
    sent->setMaximumWidth(92);
    received->setMaximumWidth(92);
    auto *mode = new QComboBox;
    m_mode = mode;
    mode->setEditable(true);
    mode->addItems({QStringLiteral("FT8"), QStringLiteral("FT4"), QStringLiteral("CW"),
                    QStringLiteral("SSB"), QStringLiteral("RTTY"), QStringLiteral("PSK31")});
    auto *modeLabel = new QLabel(tr("Mode"));
    modeLabel->setBuddy(mode);
    main->addWidget(modeLabel, 0, 4);
    main->addWidget(mode, 1, 4);
    auto *freq = edit(tr("Frequency (MHz)"), 0, 5);
    m_frequency = freq;
    auto *name = edit(tr("Name"), 2, 0, 2);
    auto *qth = edit(tr("Location"), 2, 2, 2);
    auto *grid = edit(tr("Locator"), 2, 4);
    auto *comment = edit(tr("Comment"), 2, 5);

    auto *info = new QLabel;
    info->setAlignment(Qt::AlignCenter);
    info->setMinimumWidth(112);
    info->setFrameShape(QFrame::StyledPanel);
    main->addWidget(info, 0, 6, 4, 1);
    main->setColumnStretch(5, 2);
    connect(call, &QLineEdit::textChanged, editor, [info](const QString &text) {
        const auto call = text.trimmed().toUpper();
        const auto entity = call.size() > 2 ? Data::instance()->lookupDxcc(call) : DxccEntity{};
        if (entity.dxcc) {
            info->setText(QStringLiteral("<b>%1</b><br><img src=':/flags/64/%2.png'>")
                          .arg(entity.country.toHtmlEscaped(), entity.flag.toHtmlEscaped()));
        } else {
            info->setText(tr("DXCC"));
        }
    });

    auto *actions = new QHBoxLayout;
    layout->addLayout(actions);
    auto *time = new QDateTimeEdit;
    time->setTimeSpec(Qt::UTC);
    time->setDateTime(QDateTime::currentDateTimeUtc());
    time->setDisplayFormat(QStringLiteral("yyyy-MM-dd HH:mm:ss"));
    time->setCalendarPopup(true);
    auto *timeLabel = new QLabel(tr("Time (UTC)"));
    timeLabel->setBuddy(time);
    actions->addWidget(timeLabel);
    actions->addWidget(time);
    actions->addStretch();
    auto *save = new QPushButton(tr("&Save"));
    auto *reset = new QPushButton(tr("&Reset"));
    auto *web = new QPushButton(tr("&Web"));
    for (auto *button : {save, reset, web})
        actions->addWidget(button);
    web->setEnabled(false);
    connect(call, &QLineEdit::textChanged, web, [web](const QString &value) { web->setEnabled(!value.trimmed().isEmpty()); });
    connect(web, &QPushButton::clicked, editor, [call] {
        if (!call->text().trimmed().isEmpty()) {
            const QString query = QString::fromLatin1(QUrl::toPercentEncoding(call->text().trimmed().toUpper()));
            QDesktopServices::openUrl(QUrl(QStringLiteral("https://www.qrz.com/db/") + query));
        }
    });

    auto *tabs = new QTabWidget;
    tabs->setObjectName(QStringLiteral("newQsoDetails"));
    layout->addWidget(tabs);
    auto *details = new QWidget;
    tabs->addTab(details, tr("Details"));
    auto *detailFields = new QFormLayout(details);
    auto *band = line(detailFields, tr("Band"));
    auto *propagation = line(detailFields, tr("Propagation mode"));
    auto *summary = new QLabel;
    summary->setTextFormat(Qt::PlainText);
    summary->setTextInteractionFlags(Qt::TextSelectableByMouse);
    detailFields->addRow(tr("My station"), summary);
    const auto stationForEntry = [this, profiles] {
        return hasDraft() && !m_draftStation.callsign.isEmpty() ? m_draftStation : profiles->getCurProfile1();
    };
    const auto showStation = [summary, stationForEntry] {
        const auto station = stationForEntry();
        QStringList values;
        for (const auto &v : {station.callsign, station.locator, station.operatorName, station.qthName})
            if (!v.isEmpty()) values << v;
        summary->setText(station.callsign.isEmpty() ? tr("Set your callsign in MadModem settings.")
                                                    : values.join(QStringLiteral(" · ")));
    };
    connect(this, &LogbookWindow::stationChanged, editor, showStation);
    showStation();

    auto *contestTab = new QWidget;
    tabs->addTab(contestTab, tr("Contest"));
    m_details = tabs;
    m_contest = contestTab;
    auto *contestFields = new QFormLayout(contestTab);
    auto *contest = line(contestFields, tr("Contest ID"));
    auto *sentExchange = line(contestFields, tr("Exchange sent"));
    auto *receivedExchange = line(contestFields, tr("Exchange received"));
    auto *serialSent = new QSpinBox;
    auto *serialReceived = new QSpinBox;
    for (auto *serial : {serialSent, serialReceived}) {
        serial->setRange(0, 999999);
        serial->setSpecialValueText(tr("None"));
    }
    contestFields->addRow(tr("Serial sent"), serialSent);
    contestFields->addRow(tr("Serial received"), serialReceived);
    const auto nextSerial = [=] {
        const auto id = contest->text().trimmed().toUpper();
        const QSignalBlocker block(serialSent);
        if (id.isEmpty()) {
            serialSent->setValue(0);
            return;
        }
        QSqlQuery query;
        query.prepare(QStringLiteral("SELECT coalesce(max(stx), 0) FROM contacts WHERE contest_id=? AND station_callsign=? "
                                     "AND datetime(start_time) BETWEEN datetime(?, '-2 days') AND datetime(?)"));
        query.addBindValue(id);
        query.addBindValue(stationForEntry().callsign);
        const auto timestamp = time->dateTime().toUTC().toString(Qt::ISODate);
        query.addBindValue(timestamp);
        query.addBindValue(timestamp);
        if (query.exec() && query.next()) serialSent->setValue(query.value(0).toInt() + 1);
    };
    connect(contest, &QLineEdit::textEdited, editor, [serialSent] { serialSent->setValue(0); });
    connect(contest, &QLineEdit::editingFinished, editor, [=] { if (!serialSent->value()) nextSerial(); });
    connect(this, &LogbookWindow::stationChanged, editor, [=] { if (!hasDraft()) nextSerial(); });
    for (auto *field : {call, sent, received, freq, name, qth, grid, comment, band, propagation,
                        contest, sentExchange, receivedExchange, mode->lineEdit()})
        connect(field, &QLineEdit::textEdited, this, &LogbookWindow::beginDraft);
    connect(mode, qOverload<int>(&QComboBox::activated), this, &LogbookWindow::beginDraft);
    connect(time, &QDateTimeEdit::dateTimeChanged, this, &LogbookWindow::beginDraft);
    for (auto *serial : {serialSent, serialReceived})
        connect(serial, qOverload<int>(&QSpinBox::valueChanged), this, &LogbookWindow::beginDraft);
    auto *clock = new QTimer(editor);
    connect(clock, &QTimer::timeout, editor, [this, time] {
        if (!hasDraft() && !time->hasFocus()) {
            const QSignalBlocker block(time);
            time->setDateTime(QDateTime::currentDateTimeUtc());
        }
    });
    clock->start(1000);
    const auto clearQso = [=] {
        for (auto *field : {call, sent, received, name, qth, grid, comment, receivedExchange})
            field->clear();
        serialReceived->setValue(0);
        time->setDateTime(QDateTime::currentDateTimeUtc());
        m_draft = false;
        showStation();
        nextSerial();
        call->setFocus();
    };
    connect(reset, &QPushButton::clicked, editor, [=] {
        if (!hasDraft() || QMessageBox::question(this, tr("Reset"), tr("Discard the unsaved QSO?"),
                QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Cancel) == QMessageBox::Discard)
            clearQso();
    });
    connect(save, &QPushButton::clicked, editor, [=] {
        LogbookEntry entry;
        entry.utc = QDateTime(time->date(), time->time(), Qt::UTC);
        entry.callsign = call->text().trimmed().toUpper();
        entry.band = band->text().trimmed().toLower();
        entry.mode = mode->currentText().trimmed().toUpper();
        entry.freq = freq->text().trimmed().replace(QLatin1Char(','), QLatin1Char('.'));
        entry.grid = grid->text().trimmed().toUpper();
        entry.rstSent = sent->text().trimmed();
        entry.rstReceived = received->text().trimmed();
        entry.name = name->text().trimmed();
        entry.qth = qth->text().trimmed();
        entry.comment = comment->text();
        const auto station = stationForEntry();
        entry.stationCallsign = station.callsign;
        if (station.callsign.isEmpty()) {
            QMessageBox::warning(this, tr("QSO not saved"), tr("Set your callsign in MadModem settings."));
            return;
        }
        if (entry.callsign.isEmpty() || (entry.band.isEmpty() && entry.freq.isEmpty()) || entry.mode.isEmpty()) {
            QMessageBox::warning(this, tr("QSO not saved"), tr("Enter the callsign, mode and frequency or band."));
            return;
        }
        if (!entry.freq.isEmpty()) {
            bool ok = false;
            const double mhz = entry.freq.toDouble(&ok);
            const auto derived = ok && std::isfinite(mhz) && mhz > 0 && mhz < 1e9
                                     ? BandPlan::freq2Band(mhz).name : QString();
            if (derived.isEmpty() || (!entry.band.isEmpty() && entry.band.compare(derived, Qt::CaseInsensitive) != 0)) {
                QMessageBox::warning(this, tr("QSO not saved"), tr("Check the frequency in MHz and its band."));
                freq->setFocus();
                return;
            }
            entry.band = derived;
        }
        entry.operatorCall = station.operatorCallsign;
        const auto id = contest->text().trimmed().toUpper();
        entry.adifFields.insert(QStringLiteral("MY_GRIDSQUARE"), station.locator);
        entry.adifFields.insert(QStringLiteral("MY_RIG_INTL"), hasDraft() ? m_draftRig : qApp->property("rig").toString());
        entry.adifFields.insert(QStringLiteral("MY_ANTENNA_INTL"), hasDraft() ? m_draftAntenna : qApp->property("antenna").toString());
        entry.adifFields.insert(QStringLiteral("CONTEST_ID"), id);
        entry.adifFields.insert(QStringLiteral("PROP_MODE"), propagation->text().trimmed().toUpper());
        entry.adifFields.insert(QStringLiteral("STX_STRING"), sentExchange->text().trimmed());
        entry.adifFields.insert(QStringLiteral("SRX_STRING"), receivedExchange->text().trimmed());
        if (serialSent->value())
            entry.adifFields.insert(QStringLiteral("STX"), QString::number(serialSent->value()));
        if (serialReceived->value())
            entry.adifFields.insert(QStringLiteral("SRX"), QString::number(serialReceived->value()));
        entry.adifFields.insert(QStringLiteral("APP_MADMODEM_QSO_ID"), QUuid::createUuid().toString(QUuid::WithoutBraces));
        if (!id.isEmpty()) {
            QSqlQuery duplicate;
            duplicate.prepare(QStringLiteral("SELECT 1 FROM contacts WHERE callsign=? AND "
                                             "station_callsign=? AND lower(band)=lower(?) AND (mode=? OR submode=?) "
                                             "AND contest_id=? AND datetime(start_time) BETWEEN datetime(?, '-2 days') AND datetime(?) LIMIT 1"));
            for (const auto &field : {entry.callsign, entry.stationCallsign, entry.band, entry.mode, entry.mode, id, entry.utc.toString(Qt::ISODate), entry.utc.toString(Qt::ISODate)})
                duplicate.addBindValue(field);
            const bool found = duplicate.exec() && duplicate.next();
            duplicate.finish();
            if (found &&
                QMessageBox::question(this, tr("Possible duplicate"), tr("This callsign is already in the contest log. Add the QSO?")) != QMessageBox::Yes)
                return;
        }
        QString error;
        if (QLogStore::append(entry, error, nullptr, &station) < 0) {
            QMessageBox::warning(this, tr("QSO not saved"), error);
            return;
        }
        contactsChanged();
        statusBar()->showMessage(tr("QSO saved"), 3000);
        clearQso();
    });

    info->setText(tr("DXCC"));
    return editor;
}
