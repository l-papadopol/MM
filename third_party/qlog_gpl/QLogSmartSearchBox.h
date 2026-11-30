// SPDX-License-Identifier: GPL-3.0-or-later
// QLog copyright (C) 2020 Thomas Gatzweiler and (C) 2021–2026 Ladislav Foldyna.
// Adapted from QLog's ui/component/SmartSearchBox.h for MadModem's ADIF facets.
#pragma once

#include <QStringList>
#include <QWidget>

class QDialog;
class QLineEdit;
class QListView;
class QModelIndex;
class QPushButton;
class QSortFilterProxyModel;
class QStringListModel;

class QLogSmartSearchBox : public QWidget
{
    Q_OBJECT

public:
    explicit QLogSmartSearchBox(QWidget *parent = nullptr);
    void setChoices(QStringList choices, const QString &allLabel, const QString &searchLabel);
    QString currentValue() const;
    void setCurrentValue(const QString &value);

signals:
    void currentValueChanged();

protected:
    bool eventFilter(QObject *object, QEvent *event) override;

private:
    void openPopup();
    void choose(const QModelIndex &index);
    QPushButton *m_button;
    QDialog *m_popup;
    QLineEdit *m_search;
    QListView *m_list;
    QStringListModel *m_choices;
    QSortFilterProxyModel *m_filter;
    QString m_value;
    QString m_allLabel;
};
