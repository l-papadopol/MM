#pragma once
// IC8TEM edition, idea from VU2CPL (macOS port of MSHV): in the option windows
// the mouse wheel changes a number box or a drop-down list only after a click
// on it, so scrolling a page never changes a value by mistake. The main window
// and the working windows (Power and SWR, SSTV image editor) keep the wheel as
// it was.
#include <QAbstractScrollArea>
#include <QCoreApplication>
#include <QFocusEvent>
#include <QVariant>
#include <QAbstractSpinBox>
#include <QComboBox>
#include <QEvent>
#include <QObject>
#include <QWidget>

class DialogWheelGuard final : public QObject
{
public:
    using QObject::QObject;

protected:
    bool eventFilter(QObject *watched, QEvent *event) override
    {
        const QEvent::Type type = event->type();
        if (type != QEvent::Wheel && type != QEvent::Show && type != QEvent::FocusIn &&
            type != QEvent::FocusOut && type != QEvent::MouseButtonPress) {
            return false;
        }
        QWidget *widget = qobject_cast<QWidget *>(watched);
        if (widget == nullptr ||
            (qobject_cast<QAbstractSpinBox *>(widget) == nullptr && qobject_cast<QComboBox *>(widget) == nullptr)) {
            return false;
        }
        const QWidget *window = widget->window();
        if (window == nullptr || !window->inherits("QDialog") ||
            window->inherits("PowerSwrWindow") || window->inherits("SstvImageEditorDialog")) {
            return false;
        }
        if (type == QEvent::Show) {
            // Without Qt::WheelFocus a passing wheel does not take the focus.
            if (widget->focusPolicy() == Qt::WheelFocus) {
                widget->setFocusPolicy(Qt::StrongFocus);
            }
            return false;
        }
        if (type == QEvent::FocusIn || type == QEvent::FocusOut || type == QEvent::MouseButtonPress) {
            bool armed = type == QEvent::MouseButtonPress;
            if (type == QEvent::FocusIn) {
                const auto reason = static_cast<QFocusEvent *>(event)->reason();
                armed = reason == Qt::TabFocusReason || reason == Qt::BacktabFocusReason || reason == Qt::MouseFocusReason;
            }
            widget->setProperty("mmWheelArmed", armed);
            return false;
        }
        if (widget->hasFocus() && widget->property("mmWheelArmed").toBool()) {
            return false;
        }
        for (QWidget *parent = widget->parentWidget(); parent; parent = parent->parentWidget()) {
            if (auto *area = qobject_cast<QAbstractScrollArea *>(parent)) {
                QCoreApplication::sendEvent(area->viewport(), event);
                return true;
            }
        }
        event->ignore(); // the page under the box scrolls, the value stays
        return true;
    }
};
