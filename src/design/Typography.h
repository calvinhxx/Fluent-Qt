#ifndef TYPOGRAPHY_H
#define TYPOGRAPHY_H

#include "../compatibility/LibraryExport.h"
#include <QFont>
#include <QObject>
#include <QString>

#include "../compatibility/FontCompat.h"
#include "IconCatalog.h"

/**
 * @brief Defines Fluent typography presets, font metrics, and icon glyph tokens.
 * Sizes and line heights use fixed pixel values from Windows UI Kit, backed by bundled Inter fonts (Text, Heading, Display).
 * zh_CN: 定义 Fluent 字号样式、字体度量和图标字符 token。字号与行高采用 Windows UI Kit 的固定像素值，并内置 Text、Heading、Display 三组静态 Inter 字体以保持跨平台一致。
 */
namespace Typography {
Q_NAMESPACE_EXPORT(FLUENT_QT_EXPORT)

// Font family tokens.
// zh_CN: 字体家族 token。
namespace FontFamily {
extern FLUENT_QT_EXPORT const QString UI;
extern FLUENT_QT_EXPORT const QString UIText;
extern FLUENT_QT_EXPORT const QString UIHeading;
extern FLUENT_QT_EXPORT const QString UIDisplay;
extern FLUENT_QT_EXPORT const QString FluentIcons;
} // namespace FontFamily

// Font sizes in pixels, measured from Figma.
// zh_CN: 从 Figma 实测的字体大小，单位为像素。
namespace FontSize {
const int Caption = 12;         // Small Regular    12/16
const int Body = 14;            // Text Regular     14/20
const int BodyStrong = 14;      // Text Semibold    14/20
const int BodyLarge = 18;       // Text Regular     18/24
const int BodyLargeStrong = 18; // Text Semibold    18/24
const int Subtitle = 20;        // Display Semibold 20/28
const int Title = 28;           // Display Semibold 28/36
const int TitleLarge = 40;      // Display Semibold 40/52
const int Display = 68;         // Display Semibold 68/92
} // namespace FontSize

// Optical design sizes used by the bundled Fluent UI System Icons face.
// WinUI's normal 32 px controls use a 16 px icon slot; compact indicators
// such as chevrons and checkmarks use the native 12 px drawing.
// zh_CN: 内置 Fluent UI System Icons 字形的光学设计尺寸。WinUI 的常规 32 px
// 控件使用 16 px 图标槽，chevron/checkmark 等紧凑指示符使用原生 12 px 字形。
namespace IconSize {
const int Compact = 12;
const int Standard = 16;
const int Large = 20;
const int XLarge = 24;
} // namespace IconSize

// Line heights in absolute pixels, not multipliers.
// zh_CN: 行高为绝对像素值，不是倍率。
namespace LineHeight {
const int Caption = 16;
const int Body = 20;
const int BodyStrong = 20;
const int BodyLarge = 24;
const int BodyLargeStrong = 24;
const int Subtitle = 28;
const int Title = 36;
const int TitleLarge = 52;
const int Display = 92;
} // namespace LineHeight

// Font weights measured from Figma.
// zh_CN: 从 Figma 实测的字体粗细。
// Display and TitleLarge use SemiBold (600), not Bold (700).
// zh_CN: Display 和 TitleLarge 使用 SemiBold(600)，不是 Bold(700)。
namespace FontWeight {
const int Regular = QFont::Normal;    // 400
const int Medium = QFont::Medium;     // 500; fallback not defined by Figma. zh_CN: 备用档，Figma 未定义。
const int SemiBold = QFont::DemiBold; // 600; used by heading styles. zh_CN: 标题样式使用。
const int Bold = QFont::Bold; // 700; fallback not defined by current Figma styles. zh_CN: 备用档，当前 Figma 未定义。
} // namespace FontWeight

// Common icon glyph shortcuts from the bundled FluentQt Icons font; use
// Icons::catalog() or Icons::glyph() for the full upstream set (see THIRD_PARTY_NOTICES.md).
// zh_CN: 内置 FluentQt Icons 字体的常用图标常量；完整图标列表请使用
// Icons::catalog() 或 Icons::glyph()（来源见 THIRD_PARTY_NOTICES.md）。
namespace Icons {
// Navigation & Window
extern FLUENT_QT_EXPORT const QString GlobalNav;
extern FLUENT_QT_EXPORT const QString ChevronDown;
extern FLUENT_QT_EXPORT const QString ChevronUp;
extern FLUENT_QT_EXPORT const QString ChevronLeft;
extern FLUENT_QT_EXPORT const QString ChevronRight;
extern FLUENT_QT_EXPORT const QString ChevronDownMed;
extern FLUENT_QT_EXPORT const QString ChevronUpMed;
extern FLUENT_QT_EXPORT const QString ChevronLeftMed;
extern FLUENT_QT_EXPORT const QString ChevronRightMed;
// FlipView-specific arrows, smaller and lighter than common chevrons.
// zh_CN: FlipView 专用箭头，比常规 Chevron 更小更细。
extern FLUENT_QT_EXPORT const QString FlipViewPrevH;
extern FLUENT_QT_EXPORT const QString FlipViewNextH;
extern FLUENT_QT_EXPORT const QString FlipViewPrevV;
extern FLUENT_QT_EXPORT const QString FlipViewNextV;
extern FLUENT_QT_EXPORT const QString Back;
extern FLUENT_QT_EXPORT const QString Forward;
extern FLUENT_QT_EXPORT const QString Home;
extern FLUENT_QT_EXPORT const QString Menu;
extern FLUENT_QT_EXPORT const QString Up;
extern FLUENT_QT_EXPORT const QString Down;
extern FLUENT_QT_EXPORT const QString FullScreen;
extern FLUENT_QT_EXPORT const QString BackToWindow;
extern FLUENT_QT_EXPORT const QString More;
extern FLUENT_QT_EXPORT const QString AllApps;
extern FLUENT_QT_EXPORT const QString TitleBarBack;
extern FLUENT_QT_EXPORT const QString ChromeMinimize;
extern FLUENT_QT_EXPORT const QString ChromeMaximize;
extern FLUENT_QT_EXPORT const QString ChromeRestore;
extern FLUENT_QT_EXPORT const QString ChromeClose;

// Common Actions & Editing
extern FLUENT_QT_EXPORT const QString Add;
extern FLUENT_QT_EXPORT const QString Cancel;
extern FLUENT_QT_EXPORT const QString Delete;
extern FLUENT_QT_EXPORT const QString Save;
extern FLUENT_QT_EXPORT const QString SaveAs;
extern FLUENT_QT_EXPORT const QString Search;
extern FLUENT_QT_EXPORT const QString View;
extern FLUENT_QT_EXPORT const QString Hide;
extern FLUENT_QT_EXPORT const QString Settings;
extern FLUENT_QT_EXPORT const QString Edit;
extern FLUENT_QT_EXPORT const QString Refresh;
extern FLUENT_QT_EXPORT const QString Share;
extern FLUENT_QT_EXPORT const QString Copy;
extern FLUENT_QT_EXPORT const QString Cut;
extern FLUENT_QT_EXPORT const QString Paste;
extern FLUENT_QT_EXPORT const QString Filter;
extern FLUENT_QT_EXPORT const QString Link;
extern FLUENT_QT_EXPORT const QString FavoriteStar;
extern FLUENT_QT_EXPORT const QString FavoriteStarFill;
extern FLUENT_QT_EXPORT const QString Pin;
extern FLUENT_QT_EXPORT const QString PinFill;
extern FLUENT_QT_EXPORT const QString Unpin;
extern FLUENT_QT_EXPORT const QString Flag;
extern FLUENT_QT_EXPORT const QString Block;
extern FLUENT_QT_EXPORT const QString Zoom;
extern FLUENT_QT_EXPORT const QString ZoomIn;
extern FLUENT_QT_EXPORT const QString ZoomOut;
extern FLUENT_QT_EXPORT const QString Undo;
extern FLUENT_QT_EXPORT const QString Redo;
extern FLUENT_QT_EXPORT const QString SelectAll;

// Media & Sound
extern FLUENT_QT_EXPORT const QString Play;
extern FLUENT_QT_EXPORT const QString Pause;
extern FLUENT_QT_EXPORT const QString Stop;
extern FLUENT_QT_EXPORT const QString Volume;
extern FLUENT_QT_EXPORT const QString Mute;
extern FLUENT_QT_EXPORT const QString Microphone;
extern FLUENT_QT_EXPORT const QString Video;
extern FLUENT_QT_EXPORT const QString Camera;
extern FLUENT_QT_EXPORT const QString Music;
extern FLUENT_QT_EXPORT const QString Movie;
extern FLUENT_QT_EXPORT const QString Headphones;
extern FLUENT_QT_EXPORT const QString Speaker;
extern FLUENT_QT_EXPORT const QString SkipBack;
extern FLUENT_QT_EXPORT const QString SkipForward;

// Communication & User
extern FLUENT_QT_EXPORT const QString Mail;
extern FLUENT_QT_EXPORT const QString People;
extern FLUENT_QT_EXPORT const QString Phone;
extern FLUENT_QT_EXPORT const QString Message;
extern FLUENT_QT_EXPORT const QString Send;
extern FLUENT_QT_EXPORT const QString Contact;
extern FLUENT_QT_EXPORT const QString Group;
extern FLUENT_QT_EXPORT const QString Emoji;
extern FLUENT_QT_EXPORT const QString World;
extern FLUENT_QT_EXPORT const QString ContactInfo;
extern FLUENT_QT_EXPORT const QString Accounts;

// Files & Folders
extern FLUENT_QT_EXPORT const QString Folder;
extern FLUENT_QT_EXPORT const QString File;
extern FLUENT_QT_EXPORT const QString Document;
extern FLUENT_QT_EXPORT const QString Cloud;
extern FLUENT_QT_EXPORT const QString Download;
extern FLUENT_QT_EXPORT const QString Upload;
extern FLUENT_QT_EXPORT const QString Sync;
extern FLUENT_QT_EXPORT const QString Storage;
extern FLUENT_QT_EXPORT const QString Calculator;
extern FLUENT_QT_EXPORT const QString Calendar;
extern FLUENT_QT_EXPORT const QString Clock;
extern FLUENT_QT_EXPORT const QString History;

// System & Hardware
extern FLUENT_QT_EXPORT const QString Wifi;
extern FLUENT_QT_EXPORT const QString Bluetooth;
extern FLUENT_QT_EXPORT const QString Battery;
extern FLUENT_QT_EXPORT const QString Print;
extern FLUENT_QT_EXPORT const QString Laptop;
extern FLUENT_QT_EXPORT const QString Mobile;
extern FLUENT_QT_EXPORT const QString Desktop;
extern FLUENT_QT_EXPORT const QString AppIconDefault;
extern FLUENT_QT_EXPORT const QString Mouse;
extern FLUENT_QT_EXPORT const QString Keyboard;
extern FLUENT_QT_EXPORT const QString Controller;
extern FLUENT_QT_EXPORT const QString Power;
extern FLUENT_QT_EXPORT const QString Brightness;
extern FLUENT_QT_EXPORT const QString Airplane;

// Feedback & Status
extern FLUENT_QT_EXPORT const QString Warning;
extern FLUENT_QT_EXPORT const QString ErrorIcon;
extern FLUENT_QT_EXPORT const QString Info;
extern FLUENT_QT_EXPORT const QString CheckMark;
extern FLUENT_QT_EXPORT const QString Success;
extern FLUENT_QT_EXPORT const QString AsteriskBadge12;
extern FLUENT_QT_EXPORT const QString CheckmarkBadge12;
extern FLUENT_QT_EXPORT const QString ErrorBadge12;
extern FLUENT_QT_EXPORT const QString ImportantBadge12;
extern FLUENT_QT_EXPORT const QString Hyphen;
extern FLUENT_QT_EXPORT const QString Shield;
extern FLUENT_QT_EXPORT const QString Lock;
extern FLUENT_QT_EXPORT const QString Unlock;
extern FLUENT_QT_EXPORT const QString PasswordKeyShow;
extern FLUENT_QT_EXPORT const QString PasswordKeyHide;
extern FLUENT_QT_EXPORT const QString RevealPasswordMedium;
extern FLUENT_QT_EXPORT const QString Heart;
extern FLUENT_QT_EXPORT const QString HeartFill;
extern FLUENT_QT_EXPORT const QString Star;
extern FLUENT_QT_EXPORT const QString Dismiss;
extern FLUENT_QT_EXPORT const QString Clear;

// Design & Layout
extern FLUENT_QT_EXPORT const QString Brush;
extern FLUENT_QT_EXPORT const QString Color;
extern FLUENT_QT_EXPORT const QString Font;
extern FLUENT_QT_EXPORT const QString Grid;
extern FLUENT_QT_EXPORT const QString List;
extern FLUENT_QT_EXPORT const QString AlignLeft;
extern FLUENT_QT_EXPORT const QString AlignCenter;
extern FLUENT_QT_EXPORT const QString AlignRight;
extern FLUENT_QT_EXPORT const QString MapPin;

// Weather
extern FLUENT_QT_EXPORT const QString Sunny;
extern FLUENT_QT_EXPORT const QString CloudWeather;
extern FLUENT_QT_EXPORT const QString Rain;
extern FLUENT_QT_EXPORT const QString Snow;
} // namespace Icons

/**
 * @brief Preset Fluent font size and weight tier.
 * zh_CN: 预设字号档位。
 */
enum class FontRole { Caption, Body, BodyStrong, BodyLarge, BodyLargeStrong, Subtitle, Title, TitleLarge, Display };
Q_ENUM_NS(FontRole)

/**
 * @brief Complete font configuration for a preset font tier, including static styleName and pixel line height.
 * zh_CN: 对应某个字号档位的完整字体配置，包含精确的静态字形样式名（styleName）与像素行高。
 */
struct FontStyle {
    QString family;
    QString styleName; // Figma style name, e.g. "Small Regular". zh_CN: Figma 字体样式名，如 "Small Regular"。
    int size;          // px
    int weight;        // QFont::Weight
    int lineHeight;    // Absolute pixels measured from Figma. zh_CN: Figma 实测绝对像素值。

    QFont toQFont() const
    {
        QFont font(family, -1, weight);
        font.setPixelSize(size);
        fluentApplyFontStyleName(font, styleName);
        fluentConfigureTextRendering(font);
        return font;
    }

    QString toStyleSheet() const
    {
        QString w;
        if (weight == QFont::Bold)
            w = "700";
        else if (weight == QFont::DemiBold)
            w = "600";
        else if (weight == QFont::Medium)
            w = "500";
        else
            w = "400";
        return QString("font-family: \"%1\"; font-size: %2px; font-weight: %3; line-height: %4px;")
            .arg(family)
            .arg(size)
            .arg(w)
            .arg(lineHeight);
    }
};

// Predefined style instances mapped to each preset font tier.
// zh_CN: 与各预设字号档位对应的预定义字体配置。
namespace Styles {
extern FLUENT_QT_EXPORT const FontStyle Caption;
extern FLUENT_QT_EXPORT const FontStyle Body;
extern FLUENT_QT_EXPORT const FontStyle BodyStrong;
extern FLUENT_QT_EXPORT const FontStyle BodyLarge;
extern FLUENT_QT_EXPORT const FontStyle BodyLargeStrong;
extern FLUENT_QT_EXPORT const FontStyle Subtitle;
extern FLUENT_QT_EXPORT const FontStyle Title;
extern FLUENT_QT_EXPORT const FontStyle TitleLarge;
extern FLUENT_QT_EXPORT const FontStyle Display;
} // namespace Styles

/**
 * @brief Returns the stable serialization key for a preset font tier.
 * zh_CN: 返回字号档位用于序列化的稳定键名。
 */
inline QString fontRoleKey(FontRole role)
{
    switch (role) {
    case FontRole::Caption:
        return QStringLiteral("Caption");
    case FontRole::Body:
        return QStringLiteral("Body");
    case FontRole::BodyStrong:
        return QStringLiteral("BodyStrong");
    case FontRole::BodyLarge:
        return QStringLiteral("BodyLarge");
    case FontRole::BodyLargeStrong:
        return QStringLiteral("BodyLargeStrong");
    case FontRole::Subtitle:
        return QStringLiteral("Subtitle");
    case FontRole::Title:
        return QStringLiteral("Title");
    case FontRole::TitleLarge:
        return QStringLiteral("TitleLarge");
    case FontRole::Display:
        return QStringLiteral("Display");
    }
    return QStringLiteral("Body");
}

/**
 * @brief Returns the predefined font configuration for a preset font tier.
 * zh_CN: 返回指定字号档位对应的预设字体配置。
 */
inline const FontStyle& fontStyle(FontRole role)
{
    switch (role) {
    case FontRole::Caption:
        return Styles::Caption;
    case FontRole::BodyStrong:
        return Styles::BodyStrong;
    case FontRole::BodyLarge:
        return Styles::BodyLarge;
    case FontRole::BodyLargeStrong:
        return Styles::BodyLargeStrong;
    case FontRole::Subtitle:
        return Styles::Subtitle;
    case FontRole::Title:
        return Styles::Title;
    case FontRole::TitleLarge:
        return Styles::TitleLarge;
    case FontRole::Display:
        return Styles::Display;
    case FontRole::Body:
        return Styles::Body;
    }
    return Styles::Body;
}
} // namespace Typography

Q_DECLARE_METATYPE(Typography::FontRole)

#endif // TYPOGRAPHY_H
