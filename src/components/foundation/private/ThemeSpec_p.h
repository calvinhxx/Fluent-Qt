#ifndef FLUENT_THEME_SPEC_P_H
#define FLUENT_THEME_SPEC_P_H

#include "compatibility/private/TestExport_p.h"
#include <QJsonObject>
#include "components/foundation/ThemeRegistry.h"

namespace fluent::detail {
QColor themeCanvas(const FluentElement::Colors& colors);
QColor themeLayer(const FluentElement::Colors& colors);
QJsonObject brandOverrides(const QColor& seed, const ThemeRegistry::Snapshot& base);
FLUENT_QT_TEST_EXPORT bool validateThemeSpec(const QJsonObject& spec);
FLUENT_QT_TEST_EXPORT void applyThemeSpec(ThemeRegistry::ExtendedSnapshot& snapshot, const QJsonObject& spec);
} // namespace fluent::detail

#endif
