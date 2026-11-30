// SPDX-License-Identifier: GPL-3.0-only
#include "LogbookWindow.h"
#include "ContactStore.h"
#include "core/LogParam.h"
#include "core/MembershipQE.h"
#include "data/Data.h"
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
    setCentralWidget(m_logbook);

    auto *log = menuBar()->addMenu(tr("&Logbook"));
    log->addAction(tr("&Add QSO…"), this, &LogbookWindow::addContact)->setShortcut(QKeySequence::New);
    log->addSeparator();
    addDialog<ImportDialog>(log, tr("&Import ADIF…"), this, [this] { contactsChanged(); });
    addDialog<ExportDialog>(log, tr("&Export ADIF…"), this, [this] { contactsChanged(); });
    log->addSeparator();
    log->addAction(tr("&Station profiles…"), this, &LogbookWindow::manageStations);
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
    log->addAction(tr("&Close"), this, &QWidget::close)->setShortcut(QKeySequence::Close);

    auto *contest = menuBar()->addMenu(tr("&Contest"));
    contest->addAction(tr("Log contest &QSO…"), this, &LogbookWindow::addContact);
    addDialog<CabrilloExportDialog>(contest, tr("Export &Cabrillo…"), this);
    addDialog<CabrilloTemplateDialog>(contest, tr("Cabrillo &templates…"), this);

    auto *awards = menuBar()->addMenu(tr("&Awards"));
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
    online->addAction(tr("&Accounts…"), this, &LogbookWindow::openOnlineAccounts);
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
    view->addSeparator();
    view->addAction(tr("Logbook &columns…"), m_logbook, &LogbookWidget::displayedColumns);

    QSettings layout;
    restoreGeometry(layout.value(QStringLiteral("IntegratedLogbook/geometry")).toByteArray());
    restoreState(layout.value(QStringLiteral("IntegratedLogbook/layout")).toByteArray());
}

void LogbookWindow::closeEvent(QCloseEvent *event)
{
    QSettings settings;
    settings.setValue(QStringLiteral("IntegratedLogbook/geometry"), saveGeometry());
    settings.setValue(QStringLiteral("IntegratedLogbook/layout"), saveState());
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

void LogbookWindow::openOnlineAccounts()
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
    credential(callbooks, tr("QRZ.com username"), QRZBase::getUsername(), tr("QRZ.com password"), QRZBase::saveUsernamePassword);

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
    addButtons(layout, dialog);
    if (dialog.exec() == QDialog::Accepted) {
        for (const auto &write : save)
            write();
        m_logbook->reloadSetting();
        emit stationChanged();
    }
}

void LogbookWindow::manageStations()
{
    auto *profiles = StationProfilesManager::instance();
    QDialog dialog(this);
    dialog.setWindowTitle(tr("Station profiles"));
    auto *layout = new QVBoxLayout(&dialog);
    auto *form = new QFormLayout;
    layout->addLayout(form);
    auto *selector = new QComboBox;
    selector->addItem(tr("New station profile"), QString());
    for (const auto &name : profiles->profileNameList())
        selector->addItem(name, name);
    form->addRow(tr("Profile"), selector);
    const QList<QPair<QString, QString StationProfile::*>> strings{
        {tr("Name"), &StationProfile::profileName}, {tr("Callsign"), &StationProfile::callsign},
        {tr("Locator"), &StationProfile::locator}, {tr("Location"), &StationProfile::qthName},
        {tr("Operator"), &StationProfile::operatorCallsign}, {tr("Operator name"), &StationProfile::operatorName},
        {tr("Country"), &StationProfile::country}, {tr("County"), &StationProfile::county},
        {QStringLiteral("IOTA"), &StationProfile::iota}, {QStringLiteral("POTA"), &StationProfile::pota},
        {QStringLiteral("SOTA"), &StationProfile::sota}, {QStringLiteral("WWFF"), &StationProfile::wwff},
        {QStringLiteral("SIG"), &StationProfile::sig}, {QStringLiteral("SIG Info"), &StationProfile::sigInfo},
        {QStringLiteral("VUCC"), &StationProfile::vucc}, {QStringLiteral("DARC DOK"), &StationProfile::darcDOK}
    };
    QList<QLineEdit *> editors;
    for (const auto &field : strings)
        editors.append(line(form, field.first));
    auto *dxcc = line(form, QStringLiteral("DXCC"));
    auto *cq = line(form, tr("CQ zone"));
    auto *itu = line(form, tr("ITU zone"));
    const auto load = [&] {
        const auto station = profiles->getProfile(selector->currentData().toString());
        for (int index = 0; index < strings.size(); ++index)
            editors.at(index)->setText(station.*strings.at(index).second);
        dxcc->setText(station.dxcc ? QString::number(station.dxcc) : QString());
        cq->setText(station.cqz ? QString::number(station.cqz) : QString());
        itu->setText(station.ituz ? QString::number(station.ituz) : QString());
    };
    connect(selector, qOverload<int>(&QComboBox::currentIndexChanged), &dialog, load);
    selector->setCurrentIndex(qMax(0, selector->findData(profiles->getCurProfile1().profileName)));
    load();
    addButtons(layout, dialog);
    while (dialog.exec() == QDialog::Accepted) {
        StationProfile station;
        for (int index = 0; index < strings.size(); ++index)
            station.*strings.at(index).second = editors.at(index)->text().trimmed();
        station.callsign = station.callsign.toUpper();
        station.operatorCallsign = station.operatorCallsign.toUpper();
        station.locator = station.locator.toUpper();
        station.dxcc = dxcc->text().toInt();
        station.cqz = cq->text().toInt();
        station.ituz = itu->text().toInt();
        if (station.profileName.isEmpty() || station.callsign.isEmpty()) {
            QMessageBox::warning(this, tr("Station profile"), tr("Enter a profile name and callsign."));
            continue;
        }
        profiles->addProfile(station.profileName, station);
        profiles->save();
        profiles->setCurProfile1(station.profileName);
        emit stationChanged();
        return;
    }
}

void LogbookWindow::addContact()
{
    auto *profiles = StationProfilesManager::instance();
    const auto active = profiles->getCurProfile1();
    QDialog dialog(this);
    dialog.setWindowTitle(tr("Add QSO"));
    auto *layout = new QVBoxLayout(&dialog);
    auto *form = new QFormLayout;
    layout->addLayout(form);
    auto *call = line(form, tr("Callsign"));
    auto *time = new QDateTimeEdit(QDateTime::currentDateTimeUtc());
    time->setDisplayFormat(QStringLiteral("yyyy-MM-dd HH:mm:ss"));
    time->setCalendarPopup(true);
    form->addRow(tr("Time (UTC)"), time);
    auto *band = line(form, tr("Band"), QStringLiteral("20m"));
    auto *mode = line(form, tr("Mode"), QStringLiteral("FT8"));
    auto *freq = line(form, tr("Frequency (MHz)"));
    auto *grid = line(form, tr("Locator"));
    auto *sent = line(form, tr("Report sent"));
    auto *received = line(form, tr("Report received"));
    auto *contest = line(form, tr("Contest ID"));
    auto *sentExchange = line(form, tr("Exchange sent"));
    auto *receivedExchange = line(form, tr("Exchange received"));
    auto *serialSent = new QSpinBox;
    auto *serialReceived = new QSpinBox;
    for (auto *serial : {serialSent, serialReceived}) {
        serial->setRange(0, 999999);
        serial->setSpecialValueText(tr("None"));
    }
    form->addRow(tr("Serial sent"), serialSent);
    form->addRow(tr("Serial received"), serialReceived);
    connect(contest, &QLineEdit::editingFinished, &dialog, [contest, serialSent] {
        const auto id = contest->text().trimmed().toUpper();
        if (id.isEmpty() || serialSent->value() > 0)
            return;
        QSqlQuery query;
        query.prepare(QStringLiteral("SELECT coalesce(max(stx), 0) FROM contacts WHERE contest_id=? AND start_time >= datetime('now','-2 days')"));
        query.addBindValue(id);
        if (query.exec() && query.next())
            serialSent->setValue(query.value(0).toInt() + 1);
    });
    auto *location = new QComboBox;
    location->addItem(tr("No station profile"), QString());
    for (const auto &name : profiles->profileNameList())
        location->addItem(name, name);
    location->setCurrentIndex(qMax(0, location->findData(active.profileName)));
    form->addRow(tr("Station profile"), location);
    auto *stationCall = line(form, tr("Station callsign"), active.callsign);
    connect(location, qOverload<int>(&QComboBox::currentIndexChanged), &dialog, [profiles, location, stationCall] {
        stationCall->setText(profiles->getProfile(location->currentData().toString()).callsign);
    });
    addButtons(layout, dialog);
    const auto transaction = QUuid::createUuid().toString(QUuid::WithoutBraces);
    while (dialog.exec() == QDialog::Accepted) {
        LogbookEntry entry;
        entry.utc = QDateTime(time->date(), time->time(), Qt::UTC);
        entry.callsign = call->text().trimmed().toUpper();
        entry.band = band->text().trimmed().toLower();
        entry.mode = mode->text().trimmed().toUpper();
        entry.freq = freq->text().trimmed();
        entry.grid = grid->text().trimmed().toUpper();
        entry.rstSent = sent->text().trimmed();
        entry.rstReceived = received->text().trimmed();
        const auto station = profiles->getProfile(location->currentData().toString());
        entry.stationCallsign = stationCall->text().trimmed().toUpper();
        entry.operatorCall = station.operatorCallsign;
        entry.adifFields.insert(QStringLiteral("MY_GRIDSQUARE"), station.locator);
        entry.adifFields.insert(QStringLiteral("CONTEST_ID"), contest->text().trimmed().toUpper());
        entry.adifFields.insert(QStringLiteral("STX_STRING"), sentExchange->text().trimmed());
        entry.adifFields.insert(QStringLiteral("SRX_STRING"), receivedExchange->text().trimmed());
        if (serialSent->value())
            entry.adifFields.insert(QStringLiteral("STX"), QString::number(serialSent->value()));
        if (serialReceived->value())
            entry.adifFields.insert(QStringLiteral("SRX"), QString::number(serialReceived->value()));
        entry.adifFields.insert(QStringLiteral("APP_MADMODEM_QSO_ID"), transaction);
        if (!contest->text().trimmed().isEmpty()) {
            QSqlQuery duplicate;
            duplicate.prepare(QStringLiteral("SELECT 1 FROM contacts WHERE callsign=? AND band=? AND "
                                             "(mode=? OR submode=?) AND contest_id=? AND start_time>=datetime(?, '-2 days') LIMIT 1"));
            for (const auto &field : {entry.callsign, entry.band, entry.mode, entry.mode,
                                      entry.adifFields.value(QStringLiteral("CONTEST_ID")), entry.utc.toString(Qt::ISODate)})
                duplicate.addBindValue(field);
            if (duplicate.exec() && duplicate.next() &&
                QMessageBox::question(this, tr("Possible duplicate"), tr("This callsign is already in the contest log. Add the QSO?")) != QMessageBox::Yes)
                continue;
        }
        QString error;
        if (QLogStore::append(entry, error) >= 0) {
            contactsChanged();
            statusBar()->showMessage(tr("QSO saved"), 3000);
            return;
        }
        QMessageBox::warning(this, tr("QSO not saved"), error);
    }
}
