#pragma once

#include <QString>

namespace fluent::menus_toolbars::detail {

inline QString textBeforeShortcut(QString text)
{
    const int tabIndex = text.indexOf(QLatin1Char('\t'));
    if (tabIndex >= 0)
        text.truncate(tabIndex);
    return text;
}

// Decode && as a literal &. Callers choose when to strip shortcuts and whitespace.
// zh_CN: 双写的 & 表示字面字符。快捷键后缀和首尾空白由调用方处理。
inline QString decodeMnemonics(const QString& text)
{
    if (!text.contains(QLatin1Char('&')))
        return text;

    QString result;
    result.reserve(text.size());
    for (int index = 0; index < text.size(); ++index) {
        if (text.at(index) != QLatin1Char('&')) {
            result.append(text.at(index));
            continue;
        }
        if (index + 1 < text.size() && text.at(index + 1) == QLatin1Char('&')) {
            result.append(QLatin1Char('&'));
            ++index;
        }
    }
    return result;
}

inline QString stripAccessMarkers(const QString& text)
{
    return decodeMnemonics(textBeforeShortcut(text)).trimmed();
}

} // namespace fluent::menus_toolbars::detail
