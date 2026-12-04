// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QMainWindow>
#include "data/StationProfile.h"
class QComboBox;
class QTabWidget;

class LogbookWidget;
class StatisticsWidget;
class QLineEdit;
class QSplitter;

class LogbookWindow final : public QMainWindow
{
    Q_OBJECT

public:
    explicit LogbookWindow();
    void contactsChanged();
    void refreshAppearance();
    void applyOperatingDefaults();
    bool hasDraft() const;

signals:
    void stationChanged();
    void settingsRequested(const QString &page);

protected:
    void closeEvent(QCloseEvent *event) override;

private:
    void openOnlineAccounts(bool on4kst = false);
    void downloadLotwCredits();
    void editStationReferences();
    void beginDraft();
    QComboBox *m_mode = nullptr;
    QLineEdit *m_frequency = nullptr;
    QTabWidget *m_details = nullptr;
    QWidget *m_contest = nullptr;
    bool m_draft = false;
    StationProfile m_draftStation;
    QString m_draftRig, m_draftAntenna;
    void addContact();
    QWidget *buildContactEditor();
    QSplitter *m_workspace = nullptr;
    QLineEdit *m_entryCall = nullptr;
    LogbookWidget *m_logbook;
    StatisticsWidget *m_statistics = nullptr;
};
