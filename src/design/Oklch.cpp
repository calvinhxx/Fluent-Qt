#include "design/Oklch.h"

#include <QtGlobal>

#include <algorithm>
#include <cmath>

#include "design/ThemeColors.h"

namespace Oklch {
namespace {

constexpr double kPi = 3.14159265358979323846;

double srgbChannelToLinear(double c)
{
    return c <= 0.04045 ? (c / 12.92) : std::pow((c + 0.055) / 1.055, 2.4);
}

double linearChannelToSrgb(double c)
{
    const double clamped = qBound(0.0, c, 1.0);
    return clamped <= 0.0031308 ? (12.92 * clamped) : (1.055 * std::pow(clamped, 1.0 / 2.4) - 0.055);
}

struct LinearRgb {
    double r = 0.0;
    double g = 0.0;
    double b = 0.0;
};

LinearRgb oklchToLinearSrgb(double l, double c, double hDeg)
{
    const double rad = hDeg * (kPi / 180.0);
    const double a = c * std::cos(rad);
    const double b = c * std::sin(rad);

    const double l_ = l + 0.3963377774 * a + 0.2158037573 * b;
    const double m_ = l - 0.1055613458 * a - 0.0638541728 * b;
    const double s_ = l - 0.0894841775 * a - 1.2914855480 * b;

    const double lmsL = l_ * l_ * l_;
    const double lmsM = m_ * m_ * m_;
    const double lmsS = s_ * s_ * s_;

    return {
        +4.0767416621 * lmsL - 3.3077115913 * lmsM + 0.2309699292 * lmsS,
        -1.2684380046 * lmsL + 2.6097574011 * lmsM - 0.3413193965 * lmsS,
        -0.0041960863 * lmsL - 0.7034186147 * lmsM + 1.7076147010 * lmsS,
    };
}

bool inGamut(const LinearRgb& rgb, double eps = 1e-6)
{
    return rgb.r >= -eps && rgb.r <= 1.0 + eps && rgb.g >= -eps && rgb.g <= 1.0 + eps && rgb.b >= -eps
        && rgb.b <= 1.0 + eps;
}

double normalizeHue(double deg)
{
    double h = std::fmod(deg, 360.0);
    if (h < 0.0)
        h += 360.0;
    if (h >= 360.0)
        h = 0.0;
    return h;
}

QColor opaqueColor(const QColor& c)
{
    if (!c.isValid())
        return {};
    return QColor(c.red(), c.green(), c.blue(), 255);
}

bool parseNumberToken(const QString& token, double* out)
{
    if (token == QLatin1String("none")) {
        *out = 0.0;
        return true;
    }
    bool ok = false;
    const double v = token.toDouble(&ok);
    if (!ok || !std::isfinite(v))
        return false;
    *out = v;
    return true;
}

bool parseLightnessToken(const QString& token, double* out)
{
    if (token.endsWith(QLatin1Char('%'))) {
        double v = 0.0;
        if (!parseNumberToken(token.left(token.length() - 1), &v))
            return false;
        *out = v / 100.0;
        return true;
    }
    return parseNumberToken(token, out);
}

bool parseChromaToken(const QString& token, double* out)
{
    if (token.endsWith(QLatin1Char('%'))) {
        double v = 0.0;
        if (!parseNumberToken(token.left(token.length() - 1), &v))
            return false;
        *out = v * 0.004; // CSS Color 4: 100% chroma maps to 0.4.
        return *out >= 0.0;
    }
    double v = 0.0;
    if (!parseNumberToken(token, &v) || v < 0.0)
        return false;
    *out = v;
    return true;
}

bool parseHueToken(const QString& token, double* out)
{
    const QString lower = token.toLower();
    if (lower == QLatin1String("none")) {
        *out = 0.0;
        return true;
    }
    double factor = 1.0;
    QString num = lower;
    if (lower.endsWith(QLatin1String("deg"))) {
        num = lower.left(lower.length() - 3);
    } else if (lower.endsWith(QLatin1String("grad"))) {
        num = lower.left(lower.length() - 4);
        factor = 0.9;
    } else if (lower.endsWith(QLatin1String("rad"))) {
        num = lower.left(lower.length() - 3);
        factor = 180.0 / kPi;
    } else if (lower.endsWith(QLatin1String("turn"))) {
        num = lower.left(lower.length() - 4);
        factor = 360.0;
    }
    bool ok = false;
    const double v = num.toDouble(&ok);
    if (!ok || !std::isfinite(v))
        return false;
    *out = normalizeHue(v * factor);
    return true;
}

bool parseAlphaToken(const QString& token, double* out)
{
    if (token.endsWith(QLatin1Char('%'))) {
        double v = 0.0;
        if (!parseNumberToken(token.left(token.length() - 1), &v))
            return false;
        *out = qBound(0.0, v / 100.0, 1.0);
        return true;
    }
    double v = 1.0;
    if (!parseNumberToken(token, &v))
        return false;
    *out = qBound(0.0, v, 1.0);
    return true;
}

QVector<QString> splitWhitespaceTokens(const QString& body)
{
    QVector<QString> tokens;
    QString current;
    for (QChar ch : body) {
        if (ch.isSpace()) {
            if (!current.isEmpty()) {
                tokens.append(current);
                current.clear();
            }
        } else {
            current.append(ch);
        }
    }
    if (!current.isEmpty())
        tokens.append(current);
    return tokens;
}

QColor binarySearchLightness(const Color& base, const QColor& bg, double minContrast, bool searchUpward)
{
    const double startL = qBound(0.0, base.l, 1.0);
    const double extremeL = searchUpward ? 1.0 : 0.0;
    const QColor extremeColor = toRgb({extremeL, base.c, base.h, 1.0});
    if (contrastRatio(extremeColor, bg) < minContrast)
        return {};

    double lo = startL;
    double hi = extremeL;
    QColor best = extremeColor;
    for (int i = 0; i < 24; ++i) {
        const double mid = 0.5 * (lo + hi);
        const QColor cand = toRgb({mid, base.c, base.h, 1.0});
        if (contrastRatio(cand, bg) >= minContrast) {
            best = cand;
            hi = mid; // Move closer to startL while preserving contrast.
        } else {
            lo = mid;
        }
    }
    return best;
}

QColor shiftStateFill(const Color& base,
    double deltaL,
    const QColor& textOnAccent,
    const QColor& surface,
    double minSurfaceContrast,
    bool preferLighterOnFallback)
{
    const double shiftedL = qBound(0.18, base.l + deltaL, 0.90);
    QColor cand = toRgb({shiftedL, base.c, base.h, 1.0});
    if (contrastRatio(cand, textOnAccent) >= 4.5 && contrastRatio(cand, surface) >= minSurfaceContrast)
        return cand;

    const QColor safe = adjustLightnessForContrast(cand, textOnAccent, 4.5, preferLighterOnFallback);
    if (contrastRatio(safe, surface) >= minSurfaceContrast)
        return safe;
    return toRgb({base.l, base.c, base.h, 1.0});
}

} // namespace

Color fromRgb(const QColor& color)
{
    if (!color.isValid())
        return {};

    const double r = srgbChannelToLinear(static_cast<double>(color.red()) / 255.0);
    const double g = srgbChannelToLinear(static_cast<double>(color.green()) / 255.0);
    const double b = srgbChannelToLinear(static_cast<double>(color.blue()) / 255.0);

    const double l = 0.4122214708 * r + 0.5363325363 * g + 0.0514459929 * b;
    const double m = 0.2119034982 * r + 0.6806995451 * g + 0.1073969566 * b;
    const double s = 0.0883024619 * r + 0.2817188376 * g + 0.6299787005 * b;

    const double l_ = std::cbrt(l);
    const double m_ = std::cbrt(m);
    const double s_ = std::cbrt(s);

    const double okL = 0.2104542553 * l_ + 0.7936177850 * m_ - 0.0040720468 * s_;
    const double okA = 1.9779984951 * l_ - 2.4285922050 * m_ + 0.4505937099 * s_;
    const double okB = 0.0259040371 * l_ + 0.7827717662 * m_ - 0.8086757660 * s_;

    const double c = std::hypot(okA, okB);
    double h = 0.0;
    if (c > 1e-7) {
        h = normalizeHue(std::atan2(okB, okA) * (180.0 / kPi));
    }
    return {
        qBound(0.0, okL, 1.0),
        c > 1e-7 ? c : 0.0,
        h,
        static_cast<double>(color.alpha()) / 255.0,
    };
}

QColor toRgb(const Color& color)
{
    if (!std::isfinite(color.l) || !std::isfinite(color.c) || !std::isfinite(color.h) || !std::isfinite(color.alpha)) {
        return {};
    }

    const double l = qBound(0.0, color.l, 1.0);
    const double c = std::max(0.0, color.c);
    const double h = normalizeHue(color.h);
    const int alpha = qBound(0, qRound(qBound(0.0, color.alpha, 1.0) * 255.0), 255);

    if (l <= 0.0)
        return QColor(0, 0, 0, alpha);
    if (l >= 1.0)
        return QColor(255, 255, 255, alpha);

    LinearRgb rgb = oklchToLinearSrgb(l, c, h);
    if (!inGamut(rgb)) {
        double lo = 0.0;
        double hi = c;
        for (int i = 0; i < 20; ++i) {
            const double mid = 0.5 * (lo + hi);
            const LinearRgb probe = oklchToLinearSrgb(l, mid, h);
            if (inGamut(probe)) {
                lo = mid;
                rgb = probe;
            } else {
                hi = mid;
            }
        }
        rgb = oklchToLinearSrgb(l, lo, h);
    }

    const int r = qBound(0, qRound(linearChannelToSrgb(rgb.r) * 255.0), 255);
    const int g = qBound(0, qRound(linearChannelToSrgb(rgb.g) * 255.0), 255);
    const int b = qBound(0, qRound(linearChannelToSrgb(rgb.b) * 255.0), 255);
    return QColor(r, g, b, alpha);
}

QString toCssString(const Color& color)
{
    if (!std::isfinite(color.l) || !std::isfinite(color.c) || !std::isfinite(color.h) || !std::isfinite(color.alpha)) {
        return {};
    }
    const double l = qBound(0.0, color.l, 1.0);
    const double c = std::max(0.0, color.c);
    const double h = normalizeHue(color.h);
    const double a = qBound(0.0, color.alpha, 1.0);
    if (a < 1.0 - 1e-4)
        return QString::asprintf("oklch(%.4f %.4f %.2f / %.3f)", l, c, h, a);
    return QString::asprintf("oklch(%.4f %.4f %.2f)", l, c, h);
}

bool parseCssString(const QString& text, Color* out)
{
    if (!out)
        return false;

    const QString trimmed = text.trimmed();
    if (!trimmed.startsWith(QLatin1String("oklch("), Qt::CaseInsensitive) || !trimmed.endsWith(QLatin1Char(')')))
        return false;

    const QString inner = trimmed.mid(6, trimmed.length() - 7).trimmed();
    const int slashCount = inner.count(QLatin1Char('/'));
    if (slashCount > 1)
        return false;

    const int slashIndex = inner.indexOf(QLatin1Char('/'));
    const QString coordPart = (slashIndex >= 0 ? inner.left(slashIndex) : inner).trimmed();
    const QVector<QString> coords = splitWhitespaceTokens(coordPart);
    if (coords.size() != 3)
        return false;

    double l = 0.0;
    double c = 0.0;
    double h = 0.0;
    if (!parseLightnessToken(coords[0], &l) || !parseChromaToken(coords[1], &c) || !parseHueToken(coords[2], &h))
        return false;

    double alpha = 1.0;
    if (slashIndex >= 0) {
        const QString alphaPart = inner.mid(slashIndex + 1).trimmed();
        if (alphaPart.isEmpty() || splitWhitespaceTokens(alphaPart).size() != 1)
            return false;
        if (!parseAlphaToken(alphaPart, &alpha))
            return false;
    }

    *out = {qBound(0.0, l, 1.0), std::max(0.0, c), h, alpha};
    return true;
}

double relativeLuminance(const QColor& color)
{
    if (!color.isValid())
        return 0.0;
    const double r = srgbChannelToLinear(static_cast<double>(color.red()) / 255.0);
    const double g = srgbChannelToLinear(static_cast<double>(color.green()) / 255.0);
    const double b = srgbChannelToLinear(static_cast<double>(color.blue()) / 255.0);
    return 0.2126 * r + 0.7152 * g + 0.0722 * b;
}

QColor compositeOverOpaque(const QColor& fg, const QColor& bg)
{
    const double a = static_cast<double>(fg.alpha()) / 255.0;
    const double inv = 1.0 - a;
    const int r = qBound(0, qRound(static_cast<double>(fg.red()) * a + static_cast<double>(bg.red()) * inv), 255);
    const int g = qBound(0, qRound(static_cast<double>(fg.green()) * a + static_cast<double>(bg.green()) * inv), 255);
    const int b = qBound(0, qRound(static_cast<double>(fg.blue()) * a + static_cast<double>(bg.blue()) * inv), 255);
    return QColor(r, g, b, 255);
}

double contrastRatio(const QColor& foreground, const QColor& background)
{
    if (!foreground.isValid() || !background.isValid())
        return 1.0;

    const QColor bg = opaqueColor(background);
    const QColor fg = foreground.alpha() < 255 ? compositeOverOpaque(foreground, bg) : opaqueColor(foreground);

    const double l1 = relativeLuminance(fg);
    const double l2 = relativeLuminance(bg);
    const double hi = std::max(l1, l2);
    const double lo = std::min(l1, l2);
    return (hi + 0.05) / (lo + 0.05);
}

QColor accessibleForeground(const QColor& background, const QColor& darkCandidate, const QColor& lightCandidate)
{
    if (!background.isValid())
        return darkCandidate;
    const double darkContrast = contrastRatio(darkCandidate, background);
    const double lightContrast = contrastRatio(lightCandidate, background);
    return darkContrast >= lightContrast ? darkCandidate : lightCandidate;
}

QColor adjustLightnessForContrast(const QColor& seed, const QColor& background, double minContrast, bool preferLighter)
{
    if (!seed.isValid() || !background.isValid())
        return opaqueColor(seed);

    const QColor bg = opaqueColor(background);
    const QColor initial = opaqueColor(seed);
    if (contrastRatio(initial, bg) >= minContrast)
        return initial;

    const Color base = fromRgb(initial);
    if (const QColor preferred = binarySearchLightness(base, bg, minContrast, preferLighter); preferred.isValid())
        return preferred;
    if (const QColor fallback = binarySearchLightness(base, bg, minContrast, !preferLighter); fallback.isValid())
        return fallback;

    const QColor whiteEnd = toRgb({1.0, base.c, base.h, 1.0});
    const QColor blackEnd = toRgb({0.0, base.c, base.h, 1.0});
    return contrastRatio(whiteEnd, bg) >= contrastRatio(blackEnd, bg) ? whiteEnd : blackEnd;
}

AccentRamp
deriveAccentRamp(const QColor& seed, bool dark, const QColor& surfaceBackground, const QColor& canvasBackground)
{
    if (!seed.isValid()) {
        if (dark) {
            return {
                ThemeColors::Dark::Fill::AccentDefault,
                ThemeColors::Dark::Fill::AccentSecondary,
                ThemeColors::Dark::Fill::AccentTertiary,
                ThemeColors::Dark::Text::AccentPrimary,
                ThemeColors::Dark::Text::OnAccentPrimary,
            };
        }
        return {
            ThemeColors::Light::Fill::AccentDefault,
            ThemeColors::Light::Fill::AccentSecondary,
            ThemeColors::Light::Fill::AccentTertiary,
            ThemeColors::Light::Text::AccentPrimary,
            ThemeColors::Light::Text::OnAccentPrimary,
        };
    }

    const QColor canvas = canvasBackground.isValid()
        ? canvasBackground
        : (dark ? ThemeColors::Dark::BackgroundCanvas : ThemeColors::Light::BackgroundCanvas);
    const QColor surface = compositeOverOpaque(surfaceBackground.isValid()
            ? surfaceBackground
            : (dark ? ThemeColors::Dark::BackgroundLayer : ThemeColors::Light::BackgroundLayer),
        canvas);
    auto readableLink = [&](const QColor& start, double target) {
        const QColor link = adjustLightnessForContrast(start, surface, target, dark);
        if (contrastRatio(link, canvas) >= 4.8)
            return link;
        const QColor onCanvas = adjustLightnessForContrast(link, canvas, 4.8, dark);
        return contrastRatio(onCanvas, surface) >= 4.5 ? onCanvas : link;
    };
    const QColor opaqueSeed = opaqueColor(seed);
    const Color base = fromRgb(opaqueSeed);

    if (!dark) {
        const double accentL = qBound(0.24, base.l, 0.84);
        QColor accentDefault = toRgb({accentL, base.c, base.h, 1.0});
        // Keep pale brand fills visibly separated from light card surfaces.
        if (contrastRatio(accentDefault, surface) < 1.8)
            accentDefault = adjustLightnessForContrast(accentDefault, surface, 1.8, false);

        const QColor textOnAccent = accessibleForeground(accentDefault);
        const Color resolved = fromRgb(accentDefault);

        // Shift opposite to textOnAccent when close to AA limits so hover/pressed states stay >= 4.5:1.
        const bool whiteText = (textOnAccent == QColor(Qt::white));
        const bool canLightenSafely = whiteText
            && contrastRatio(toRgb({qMin(0.90, resolved.l + 0.08), resolved.c, resolved.h, 1.0}), textOnAccent) >= 4.5;
        const double step1 = (whiteText && !canLightenSafely) ? -0.04 : (whiteText ? 0.04 : -0.045);
        const double step2 = (whiteText && !canLightenSafely) ? -0.08 : (whiteText ? 0.08 : -0.09);

        const QColor accentSecondary = shiftStateFill(resolved, step1, textOnAccent, surface, 1.8, !whiteText);
        const QColor accentTertiary = shiftStateFill(resolved, step2, textOnAccent, surface, 1.8, !whiteText);
        const QColor textAccentPrimary = readableLink(opaqueSeed, 4.8);
        return {accentDefault, accentSecondary, accentTertiary, textAccentPrimary, textOnAccent};
    }

    const double targetL = base.l < 0.74 ? 0.78 : qMin(base.l, 0.84);
    const double targetC = qMin(base.c, 0.19);
    QColor accentDefault = toRgb({targetL, targetC, base.h, 1.0});
    if (contrastRatio(accentDefault, surface) < 4.5)
        accentDefault = adjustLightnessForContrast(accentDefault, surface, 4.5, true);

    const QColor textOnAccent = accessibleForeground(accentDefault);
    const Color resolved = fromRgb(accentDefault);
    const QColor accentSecondary = shiftStateFill(resolved, -0.045, textOnAccent, surface, 3.0, true);
    const QColor accentTertiary = shiftStateFill(resolved, -0.09, textOnAccent, surface, 3.0, true);

    const QColor linkStart = toRgb({qBound(0.84, resolved.l + 0.06, 0.92), qMin(base.c, 0.18), base.h, 1.0});
    const QColor textAccentPrimary = readableLink(linkStart, 7.0);

    return {accentDefault, accentSecondary, accentTertiary, textAccentPrimary, textOnAccent};
}

QVector<QColor> generateTonalScale(const QColor& seed, int steps)
{
    if (!seed.isValid() || steps <= 0)
        return {};

    const QColor baseColor = opaqueColor(seed);
    if (steps == 1)
        return {baseColor};

    const Color base = fromRgb(baseColor);
    QVector<QColor> scale;
    scale.reserve(steps);

    constexpr double kLightestL = 0.97;
    constexpr double kDarkestL = 0.18;
    for (int i = 0; i < steps; ++i) {
        const double t = static_cast<double>(i) / static_cast<double>(steps - 1);
        const double l = kLightestL + t * (kDarkestL - kLightestL);
        double envelope = 1.0;
        if (l > 0.85)
            envelope = std::max(0.18, (1.0 - l) / 0.15);
        else if (l < 0.30)
            envelope = std::max(0.30, l / 0.30);
        scale.append(toRgb({l, base.c * envelope, base.h, 1.0}));
    }
    return scale;
}

} // namespace Oklch
