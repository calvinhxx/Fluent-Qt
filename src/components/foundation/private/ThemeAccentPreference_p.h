#pragma once

#include <QColor>
#include <QJsonObject>

namespace fluent::detail {
struct AccentPreference {
    QColor seed;
    bool adaptive = true;
    QJsonObject toJson() const;
    static AccentPreference fromJson(const QJsonObject& object);
};
AccentPreference applyStoredTheme();
bool saveAccentPreference(const AccentPreference& preference, bool editColors);
} // namespace fluent::detail
