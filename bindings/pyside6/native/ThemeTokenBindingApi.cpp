#include "BindingApi.h"

#include "components/foundation/UserTheme.h"
#include "design/Oklch.h"

QVariantMap deriveBrandOverridesForBinding(const QColor& seed)
{
    return fluent::UserTheme::deriveBrandOverrides(seed).toVariantMap();
}

bool applyBrandSeedForBinding(const QColor& seed)
{
    return fluent::UserTheme::applyBrandSeed(seed);
}

QVariantMap exportDtcgTokensForBinding()
{
    return fluent::UserTheme::exportDtcgTokens().toVariantMap();
}

QVariantMap parseDtcgOverridesForBinding(const QVariantMap& dtcg)
{
    QString error;
    const QJsonObject parsed = fluent::UserTheme::parseDtcgOverrides(QJsonObject::fromVariantMap(dtcg), &error);
    return {
        {QStringLiteral("ok"), error.isEmpty()},
        {QStringLiteral("overrides"), parsed.toVariantMap()},
        {QStringLiteral("error"), error},
    };
}

bool applyDtcgTokensForBinding(const QVariantMap& dtcg)
{
    return fluent::UserTheme::applyDtcgTokens(QJsonObject::fromVariantMap(dtcg));
}

qreal oklchContrastRatioForBinding(const QColor& foreground, const QColor& background)
{
    return Oklch::contrastRatio(foreground, background);
}

QList<QColor> oklchTonalScaleForBinding(const QColor& seed, int steps)
{
    const QVector<QColor> scale = Oklch::generateTonalScale(seed, steps);
    return {scale.cbegin(), scale.cend()};
}
