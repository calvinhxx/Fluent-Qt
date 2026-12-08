#pragma once

#include <QWidget>

#include "compatibility/AccessibilityCompat.h"

namespace fluent::layout::detail {

inline void syncManagedAccessibleProperty(QWidget* target,
    const QString& value,
    bool& managed,
    QString& originalValue,
    QString& managedValue,
    bool isDescription)
{
    if (!target || !managed)
        return;
    const QString current = isDescription ? target->accessibleDescription() : target->accessibleName();
    if (current != managedValue) {
        managed = false;
        originalValue.clear();
        managedValue.clear();
        return;
    }
    if (current == value)
        return;
    if (isDescription) {
        target->setAccessibleDescription(value);
        fluentNotifyAccessibleDescriptionChanged(target);
    } else {
        target->setAccessibleName(value);
        fluentNotifyAccessibleNameChanged(target);
    }
    managedValue = value;
}

} // namespace fluent::layout::detail
