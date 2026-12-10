#include "design/Oklch.h"
#include "design/ThemeColors.h"

#include <QColor>
#include <QVector>

#include <cmath>
#include <gtest/gtest.h>

namespace {

double circularHueDelta(double a, double b)
{
    double diff = std::abs(a - b);
    if (diff > 180.0)
        diff = 360.0 - diff;
    return diff;
}

TEST(OklchColorTest, Contract_RgbRoundTripAndCssFormatting)
{
    const QVector<QColor> samples = {
        QColor(QStringLiteral("#005FB8")),
        QColor(QStringLiteral("#60CDFF")),
        QColor(QStringLiteral("#FFB900")),
        QColor(QStringLiteral("#6750A4")),
        QColor(QStringLiteral("#00B7C3")),
        QColor(QStringLiteral("#E81123")),
        QColor(QStringLiteral("#107C10")),
        QColor(QStringLiteral("#111111")),
        QColor(QStringLiteral("#F3F3F3")),
        QColor(QStringLiteral("#FFFFFF")),
        QColor(0, 120, 212, 180),
    };

    for (const QColor& sample : samples) {
        const Oklch::Color ok = Oklch::fromRgb(sample);
        const QColor back = Oklch::toRgb(ok);
        EXPECT_LE(std::abs(back.red() - sample.red()), 1) << sample.name().toStdString();
        EXPECT_LE(std::abs(back.green() - sample.green()), 1) << sample.name().toStdString();
        EXPECT_LE(std::abs(back.blue() - sample.blue()), 1) << sample.name().toStdString();
        EXPECT_LE(std::abs(back.alpha() - sample.alpha()), 1) << sample.name().toStdString();
    }

    EXPECT_EQ(Oklch::toRgb({0.0, 0.2, 200.0, 1.0}), QColor(0, 0, 0, 255));
    EXPECT_EQ(Oklch::toRgb({1.0, 0.2, 200.0, 1.0}), QColor(255, 255, 255, 255));
    EXPECT_FALSE(Oklch::toRgb({std::numeric_limits<double>::quiet_NaN(), 0.1, 100.0, 1.0}).isValid());

    const Oklch::Color outOfGamut{0.65, 0.45, 142.0, 1.0};
    const QColor mapped = Oklch::toRgb(outOfGamut);
    ASSERT_TRUE(mapped.isValid());
    const Oklch::Color mappedOk = Oklch::fromRgb(mapped);
    EXPECT_NEAR(mappedOk.l, 0.65, 0.015);
    EXPECT_LT(circularHueDelta(mappedOk.h, 142.0), 2.5);

    const QString css = Oklch::toCssString(Oklch::fromRgb(QColor(QStringLiteral("#005FB8"))));
    EXPECT_TRUE(css.startsWith(QStringLiteral("oklch(")));
    Oklch::Color parsed{};
    EXPECT_TRUE(Oklch::parseCssString(css, &parsed));
    const QColor cssRoundTrip = Oklch::toRgb(parsed);
    EXPECT_LE(std::abs(cssRoundTrip.red() - 0x00), 1);
    EXPECT_LE(std::abs(cssRoundTrip.green() - 0x5F), 1);
    EXPECT_LE(std::abs(cssRoundTrip.blue() - 0xB8), 1);
}

TEST(OklchColorTest, Contract_CssParserUnitsAndInvalidInputs)
{
    Oklch::Color c{};
    ASSERT_TRUE(Oklch::parseCssString(QStringLiteral("oklch(62.5% 0.18 0.5turn / 50%)"), &c));
    EXPECT_NEAR(c.l, 0.625, 1e-4);
    EXPECT_NEAR(c.c, 0.18, 1e-4);
    EXPECT_NEAR(c.h, 180.0, 1e-4);
    EXPECT_NEAR(c.alpha, 0.5, 1e-4);

    ASSERT_TRUE(Oklch::parseCssString(QStringLiteral("oklch(0.7 50% 200grad)"), &c));
    EXPECT_NEAR(c.l, 0.7, 1e-4);
    EXPECT_NEAR(c.c, 0.2, 1e-4);
    EXPECT_NEAR(c.h, 180.0, 1e-4);
    EXPECT_NEAR(c.alpha, 1.0, 1e-4);

    ASSERT_TRUE(Oklch::parseCssString(QStringLiteral("OKLCH(0.5 0.1 3.14159265rad)"), &c));
    EXPECT_NEAR(c.h, 180.0, 1e-3);

    EXPECT_FALSE(Oklch::parseCssString(QStringLiteral("oklch(0.5 -0.1 120)"), &c));
    EXPECT_FALSE(Oklch::parseCssString(QStringLiteral("oklch(0.5 0.1)"), &c));
    EXPECT_FALSE(Oklch::parseCssString(QStringLiteral("oklch(0.5 0.1 120 / 0.5 / 0.2)"), &c));
    EXPECT_FALSE(Oklch::parseCssString(QStringLiteral("rgb(1, 2, 3)"), &c));
    EXPECT_FALSE(Oklch::parseCssString(QStringLiteral("oklch(0.5 0.1 120)"), nullptr));
}

TEST(OklchColorTest, Contract_WcagContrastAndAdaptiveAccentRamp)
{
    EXPECT_NEAR(Oklch::relativeLuminance(QColor(Qt::black)), 0.0, 1e-6);
    EXPECT_NEAR(Oklch::relativeLuminance(QColor(Qt::white)), 1.0, 1e-6);
    EXPECT_NEAR(Oklch::contrastRatio(QColor(Qt::black), QColor(Qt::white)), 21.0, 1e-3);
    EXPECT_NEAR(Oklch::contrastRatio(QColor(255, 255, 255, 128), QColor(Qt::white)), 1.0, 1e-3);

    EXPECT_EQ(Oklch::accessibleForeground(QColor(QStringLiteral("#FFB900"))), QColor(Qt::black));
    EXPECT_EQ(Oklch::accessibleForeground(QColor(QStringLiteral("#00B7C3"))), QColor(Qt::black));
    EXPECT_EQ(Oklch::accessibleForeground(QColor(QStringLiteral("#005FB8"))), QColor(Qt::white));

    const QVector<QColor> seeds = {
        QColor(QStringLiteral("#005FB8")),
        QColor(QStringLiteral("#FFB900")),
        QColor(QStringLiteral("#6750A4")),
        QColor(QStringLiteral("#00B7C3")),
        QColor(QStringLiteral("#E81123")),
        QColor(QStringLiteral("#107C10")),
        QColor(QStringLiteral("#111111")),
        QColor(QStringLiteral("#F5F5F5")),
    };

    for (const QColor& seed : seeds) {
        const auto light = Oklch::deriveAccentRamp(seed, false);
        EXPECT_GE(Oklch::contrastRatio(light.accentDefault, light.textOnAccent), 4.5) << seed.name().toStdString();
        EXPECT_GE(Oklch::contrastRatio(light.accentSecondary, light.textOnAccent), 4.5) << seed.name().toStdString();
        EXPECT_GE(Oklch::contrastRatio(light.accentTertiary, light.textOnAccent), 4.5) << seed.name().toStdString();
        EXPECT_GE(Oklch::contrastRatio(light.accentDefault, ThemeColors::Light::BackgroundLayer), 1.8)
            << seed.name().toStdString();
        EXPECT_GE(Oklch::contrastRatio(light.textAccentPrimary, ThemeColors::Light::BackgroundLayer), 4.5)
            << seed.name().toStdString();
        EXPECT_GE(Oklch::contrastRatio(light.textAccentPrimary, ThemeColors::Light::BackgroundCanvas), 4.5)
            << seed.name().toStdString();

        const auto dark = Oklch::deriveAccentRamp(seed, true);
        EXPECT_GE(Oklch::contrastRatio(dark.accentDefault, dark.textOnAccent), 4.5) << seed.name().toStdString();
        EXPECT_GE(Oklch::contrastRatio(dark.accentSecondary, dark.textOnAccent), 4.5) << seed.name().toStdString();
        EXPECT_GE(Oklch::contrastRatio(dark.accentTertiary, dark.textOnAccent), 4.5) << seed.name().toStdString();
        EXPECT_GE(Oklch::contrastRatio(dark.accentDefault, ThemeColors::Dark::BackgroundLayer), 4.5)
            << seed.name().toStdString();
        EXPECT_GE(Oklch::contrastRatio(dark.textAccentPrimary, ThemeColors::Dark::BackgroundLayer), 7.0)
            << seed.name().toStdString();
    }
}

TEST(OklchColorTest, Contract_TonalScaleIsMonotonicAndHandlesEdges)
{
    EXPECT_TRUE(Oklch::generateTonalScale(QColor(), 11).isEmpty());
    EXPECT_TRUE(Oklch::generateTonalScale(QColor(QStringLiteral("#005FB8")), 0).isEmpty());

    const auto single = Oklch::generateTonalScale(QColor(QStringLiteral("#005FB8")), 1);
    ASSERT_EQ(single.size(), 1);
    EXPECT_EQ(single.first(), QColor(QStringLiteral("#005FB8")));

    const auto scale = Oklch::generateTonalScale(QColor(QStringLiteral("#005FB8")), 11);
    ASSERT_EQ(scale.size(), 11);
    double prevL = 2.0;
    for (const QColor& step : scale) {
        ASSERT_TRUE(step.isValid());
        EXPECT_EQ(step.alpha(), 255);
        const double currL = Oklch::fromRgb(step).l;
        EXPECT_LT(currL, prevL);
        prevL = currL;
    }
}

} // namespace
