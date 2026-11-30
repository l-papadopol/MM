// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QMainWindow>

class LogbookWidget;
class StatisticsWidget;

class LogbookWindow final : public QMainWindow
{
    Q_OBJECT

public:
    explicit LogbookWindow();
    void contactsChanged();

signals:
    void stationChanged();

protected:
    void closeEvent(QCloseEvent *event) override;

private:
    void openOnlineAccounts();
    void downloadLotwCredits();
    void manageStations();
    void addContact();
    LogbookWidget *m_logbook;
    StatisticsWidget *m_statistics = nullptr;
};
