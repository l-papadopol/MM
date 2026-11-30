// SPDX-License-Identifier: GPL-3.0-or-later
// QLog copyright (C) 2020 Thomas Gatzweiler and (C) 2021–2026 Ladislav Foldyna.
// Adapted from QLog's ui/component/SmartSearchBox.cpp for MadModem's ADIF facets.
#include "QLogSmartSearchBox.h"

#include <QDialog>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QLineEdit>
#include <QListView>
#include <QPushButton>
#include <QRegularExpression>
#include <QScreen>
#include <QSortFilterProxyModel>
#include <QStringListModel>
#include <QVBoxLayout>

QLogSmartSearchBox::QLogSmartSearchBox(QWidget *parent)
    : QWidget(parent), m_button(new QPushButton(this)), m_popup(new QDialog(this, Qt::Popup)),
      m_search(new QLineEdit(m_popup)), m_list(new QListView(m_popup)),
      m_choices(new QStringListModel(this)), m_filter(new QSortFilterProxyModel(this))
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    m_button->setMinimumWidth(90);
    m_button->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    layout->addWidget(m_button);
    setFocusProxy(m_button);

    m_filter->setSourceModel(m_choices);
    m_filter->setFilterCaseSensitivity(Qt::CaseInsensitive);
    m_list->setModel(m_filter);
    m_list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_list->setUniformItemSizes(true);
    m_search->setClearButtonEnabled(true);
    auto *popupLayout = new QVBoxLayout(m_popup);
    popupLayout->setContentsMargins(5, 5, 5, 5);
    popupLayout->addWidget(m_search);
    popupLayout->addWidget(m_list);
    m_search->installEventFilter(this);
    m_list->installEventFilter(this);
    connect(m_button, &QPushButton::clicked, this, &QLogSmartSearchBox::openPopup);
    connect(m_list, &QListView::clicked, this, &QLogSmartSearchBox::choose);
    connect(m_search, &QLineEdit::textChanged, this, [this](const QString &text) {
        m_filter->setFilterRegularExpression(QRegularExpression::escape(text));
        m_list->setCurrentIndex(m_filter->index(0, 0));
    });
}

void QLogSmartSearchBox::setChoices(QStringList choices, const QString &allLabel, const QString &searchLabel)
{
    if (!m_value.isEmpty() && !choices.contains(m_value)) choices.append(m_value);
    choices.sort(Qt::CaseInsensitive);
    choices.prepend(allLabel);
    m_allLabel = allLabel;
    m_choices->setStringList(choices);
    m_search->setPlaceholderText(searchLabel);
    m_search->setAccessibleName(searchLabel);
    setCurrentValue(m_value);
}

QString QLogSmartSearchBox::currentValue() const
{
    return m_value;
}

void QLogSmartSearchBox::setCurrentValue(const QString &value)
{
    const bool changed = m_value != value;
    m_value = value;
    const QString label = value.isEmpty() ? m_allLabel : value;
    m_button->setText(label);
    m_button->setToolTip(label);
    if (changed) emit currentValueChanged();
}

void QLogSmartSearchBox::openPopup()
{
    m_search->clear();
    const QString selected = m_value.isEmpty() ? m_allLabel : m_value;
    const int row = m_choices->stringList().indexOf(selected);
    m_list->setCurrentIndex(m_filter->mapFromSource(m_choices->index(row, 0)));
    m_list->scrollTo(m_list->currentIndex());

    const int count = qBound(2, m_filter->rowCount(), 10);
    const int rowHeight = qMax(fontMetrics().height() + 3, m_list->sizeHintForRow(0));
    const int popupWidth = qMax(width(), qMin(420, m_list->sizeHintForColumn(0) + 32));
    m_popup->resize(popupWidth, m_search->sizeHint().height() + count * rowHeight + 18);
    QPoint position = mapToGlobal(QPoint(0, height()));
    if (const auto *screen = QGuiApplication::screenAt(position)) {
        const QRect available = screen->availableGeometry();
        position.setX(qBound(available.left(), position.x(),
                             qMax(available.left(), available.right() - m_popup->width() + 1)));
        if (position.y() + m_popup->height() > available.bottom()) {
            position.setY(qMax(available.top(), position.y() - height() - m_popup->height()));
        }
    }
    m_popup->move(position);
    m_popup->show();
    m_search->setFocus(Qt::PopupFocusReason);
}

void QLogSmartSearchBox::choose(const QModelIndex &index)
{
    const auto source = m_filter->mapToSource(index);
    if (!source.isValid()) return;
    setCurrentValue(source.row() == 0 ? QString() : source.data().toString());
    m_popup->hide();
}

bool QLogSmartSearchBox::eventFilter(QObject *object, QEvent *event)
{
    if (event->type() != QEvent::KeyPress) return QWidget::eventFilter(object, event);
    const auto *keyEvent = static_cast<QKeyEvent *>(event);
    const int key = keyEvent->key();
    if (key == Qt::Key_Return || key == Qt::Key_Enter) {
        choose(m_list->currentIndex());
        return true;
    }
    if (key == Qt::Key_Escape) {
        m_popup->hide();
        return true;
    }
    if (object == m_search && key == Qt::Key_Down && m_filter->rowCount() > 0) {
        m_list->setFocus();
        return true;
    }
    if (object == m_list && key == Qt::Key_Up && m_list->currentIndex().row() == 0) {
        m_search->setFocus();
        return true;
    }
    return QWidget::eventFilter(object, event);
}
