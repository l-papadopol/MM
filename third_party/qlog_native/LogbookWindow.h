// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QMainWindow>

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
    bool hasDraft() const;

signals:
    void stationChanged();

protected:
    void closeEvent(QCloseEvent *event) override;

private:
    void openOnlineAccounts(bool on4kst = false);
    void downloadLotwCredits();
    void manageStations();
    void addContact();
    QWidget *buildContactEditor();
    QSplitter *m_workspace = nullptr;
    QLineEdit *m_entryCall = nullptr;
    LogbookWidget *m_logbook;
    StatisticsWidget *m_statistics = nullptr;
};
