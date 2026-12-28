#ifndef FLUENTQT_DESIGN_CODETOKENS_P_H
#define FLUENTQT_DESIGN_CODETOKENS_P_H
#include <QString>
namespace fluent::code_tokens {
// VSCode-style token palettes (light = "Light+", dark = "Dark+").
// zh_CN: VSCode 风格的 token 配色（light = "Light+"，dark = "Dark+"）。
struct Palette {
    QString text;
    QString keyword;
    QString type;
    QString function;
    QString string;
    QString comment;
    QString number;
    QString preprocessor;
};

struct DiffLineColors {
    QString text;
    QString background;
};

struct DiffPalette {
    DiffLineColors added;
    DiffLineColors removed;
    DiffLineColors hunk;
    QString metadata;
};

inline const DiffPalette& diffPaletteFor(bool dark)
{
    static const DiffPalette light{{QStringLiteral("#11692D"), QStringLiteral("rgba(46, 160, 67, 0.16)")},
        {QStringLiteral("#B11B29"), QStringLiteral("rgba(248, 81, 73, 0.16)")},
        {QStringLiteral("#0758B5"), QStringLiteral("rgba(56, 139, 253, 0.12)")}, QStringLiteral("#57606A")};
    static const DiffPalette darkPalette{{QStringLiteral("#7EE787"), QStringLiteral("rgba(35, 134, 54, 0.24)")},
        {QStringLiteral("#FFB4AA"), QStringLiteral("rgba(248, 81, 73, 0.24)")},
        {QStringLiteral("#8BCAFF"), QStringLiteral("rgba(56, 139, 253, 0.16)")}, QStringLiteral("#B6BEC8")};
    return dark ? darkPalette : light;
}

inline const Palette& paletteFor(bool dark)
{
    static const Palette light{QStringLiteral("#1F1F1F"), QStringLiteral("#0000FF"), QStringLiteral("#267F99"),
        QStringLiteral("#795E26"), QStringLiteral("#A31515"), QStringLiteral("#008000"), QStringLiteral("#098658"),
        QStringLiteral("#800000")};
    static const Palette darkPalette{QStringLiteral("#D4D4D4"), QStringLiteral("#569CD6"), QStringLiteral("#4EC9B0"),
        QStringLiteral("#DCDCAA"), QStringLiteral("#CE9178"), QStringLiteral("#6A9955"), QStringLiteral("#B5CEA8"),
        QStringLiteral("#C586C0")};
    return dark ? darkPalette : light;
}

} // namespace fluent::code_tokens
#endif
