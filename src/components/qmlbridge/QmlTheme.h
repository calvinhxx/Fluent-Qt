#ifndef FLUENTQT_QMLBRIDGE_QMLTHEME_H
#define FLUENTQT_QMLBRIDGE_QMLTHEME_H

#include "../../compatibility/LibraryExport.h"
#include <QColor>
#include <QObject>

namespace fluent::qmlbridge {
class QmlView;

/**
 * @brief Exposes host Fluent colors, typography, and motion settings to QML as the read-only fluentTheme object.
 * Only affects QML elements that bind to its properties; standard Qt Quick controls are not restyled automatically.
 * zh_CN: 通过只读的 fluentTheme 上下文对象向 QML 提供宿主的 Fluent 颜色与字体设置。
 * 仅对显式绑定这些属性的 QML 内容生效，不会自动修改标准 Qt Quick 控件样式。
 */
class FLUENT_QT_QML_BRIDGE_EXPORT QmlTheme : public QObject {
    Q_OBJECT
    Q_PROPERTY(QColor background READ background NOTIFY changed)
    Q_PROPERTY(QColor surface READ surface NOTIFY changed)
    Q_PROPERTY(QColor surfaceAlt READ surfaceAlt NOTIFY changed)
    Q_PROPERTY(QColor text READ text NOTIFY changed)
    Q_PROPERTY(QColor secondaryText READ secondaryText NOTIFY changed)
    Q_PROPERTY(QColor accent READ accent NOTIFY changed)
    Q_PROPERTY(QColor onAccent READ onAccent NOTIFY changed)
    Q_PROPERTY(QColor border READ border NOTIFY changed)
    Q_PROPERTY(bool dark READ isDark NOTIFY changed)
    Q_PROPERTY(bool animationsEnabled READ areAnimationsEnabled NOTIFY changed)
    Q_PROPERTY(QString fontFamily READ fontFamily NOTIFY changed)
    Q_PROPERTY(int fontPixelSize READ fontPixelSize NOTIFY changed)
    Q_PROPERTY(int cornerRadius READ cornerRadius NOTIFY changed)
    Q_PROPERTY(int transitionDuration READ transitionDuration NOTIFY changed)
public:
    QColor background() const;
    QColor surface() const;
    /** @brief Alternate background color for cards and inset areas. zh_CN: 用于卡片/内嵌区域的背景底色。 */
    QColor surfaceAlt() const;
    QColor text() const;
    QColor secondaryText() const;
    QColor accent() const;
    QColor onAccent() const;
    QColor border() const;
    bool isDark() const;
    bool areAnimationsEnabled() const;
    QString fontFamily() const;
    int fontPixelSize() const;
    int cornerRadius() const;
    int transitionDuration() const;

signals:
    /** @brief Emitted when any host theme color, font, or motion setting changes. zh_CN: 宿主颜色、字体或动效设置变化时触发。 */
    void changed();

private:
    friend class QmlView;
    explicit QmlTheme(QmlView* view);
    QmlView* m_view;
};
} // namespace fluent::qmlbridge
#endif // FLUENTQT_QMLBRIDGE_QMLTHEME_H
