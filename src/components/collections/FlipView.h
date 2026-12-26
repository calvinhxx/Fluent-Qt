#ifndef FLIPVIEW_H
#define FLIPVIEW_H

#include "../../compatibility/LibraryExport.h"
#include "../../compatibility/InputEventCompat.h"
#include <QElapsedTimer>
#include <QMetaObject>
#include <QPointer>
#include <QWidget>
#include "../foundation/FluentElement.h"
#include "../foundation/QMLPlus.h"
#include "../foundation/WidgetOwnership.h"

class QPropertyAnimation;

#include <memory>

namespace compatibility::detail {
class ScopedWidgetCursor;
}

namespace fluent::collections {

/**
 * @brief Carousel container displaying one QWidget page at a time.
 * Supports navigation buttons, horizontal/vertical slide transitions, wheel/trackpad gestures, and page dots.
 * zh_CN: 每次展示单个页面的 Fluent 轮播容器，支持前后翻页按钮、滑动切换动画、滚轮/触控板手势及页码指示点。
 */
class FLUENT_QT_EXPORT FlipView : public QWidget, public FluentElement, public QMLPlus {
    Q_OBJECT
    /**
     * @brief Index of the currently displayed page (-1 when empty).
     * zh_CN: 当前显示页面的索引（无页面时为 -1）。
     */
    Q_PROPERTY(int currentIndex READ currentIndex WRITE setCurrentIndex NOTIFY currentIndexChanged)
    /**
     * @brief Navigation and slide direction (Horizontal or Vertical).
     * zh_CN: 翻页与滑动方向（横向或纵向）。
     */
    Q_PROPERTY(Qt::Orientation orientation READ orientation WRITE setOrientation NOTIFY orientationChanged)
    /**
     * @brief Allow dragging unhandled page content to turn one page on release. Off by default.
     * Child controls keep their own gestures. Escape cancels a drag without changing the index.
     * zh_CN: 允许拖动子控件未处理的页面区域，在松开时翻一页。默认关闭。按 Esc 可取消，不改变当前索引。
     */
    Q_PROPERTY(bool dragToFlipEnabled
        READ isDragToFlipEnabled
        WRITE setDragToFlipEnabled
        NOTIFY dragToFlipEnabledChanged)
    /**
     * @brief Whether previous/next navigation buttons appear on hover.
     * zh_CN: 悬停时是否显示上一页/下一页按钮。
     */
    Q_PROPERTY(bool showNavigationButtons
        READ showNavigationButtons
        WRITE setShowNavigationButtons
        NOTIFY showNavigationButtonsChanged)
    /**
     * @brief Whether the page indicator dots are visible.
     * zh_CN: 是否显示页码指示点。
     */
    Q_PROPERTY(bool showPageIndicator READ showPageIndicator WRITE setShowPageIndicator NOTIFY showPageIndicatorChanged)
    /**
     * @brief Signed offset of the current page in units of the viewport width or height.
     * zh_CN: 当前页面的有符号滑动偏移量，以视口宽度或高度为单位。
     */
    Q_PROPERTY(qreal slideOffset READ slideOffset WRITE setSlideOffset)

    friend class FlipViewOverlay;

public:
    explicit FlipView(QWidget* parent = nullptr);
    ~FlipView() override;

    void onThemeUpdated() override;

    void addPage(QWidget* page);
    /**
     * @brief Appends a page widget with an explicit WidgetOwnership disposal mode.
     * zh_CN: 追加页面控件并指定销毁方式。
     */
    bool addPage(QWidget* page, WidgetOwnership ownership);
    void insertPage(int index, QWidget* page);
    /**
     * @brief Inserts a page widget at index with an explicit WidgetOwnership disposal mode.
     * zh_CN: 在 index 处插入页面控件并指定销毁方式。
     */
    bool insertPage(int index, QWidget* page, WidgetOwnership ownership);
    /**
     * @brief Legacy removal that detaches the page without deleting it.
     * zh_CN: 兼容旧接口：移除页面但不删除（交还应用管理）。
     */
    void removePage(int index);
    /**
     * @brief Removes the page at index and disposes of it according to its WidgetOwnership mode.
     * zh_CN: 移除指定索引的页面，并按其配置的销毁方式释放或交还。
     */
    bool releasePage(int index);
    /**
     * @brief Removes and returns the page at index without deleting it.
     * zh_CN: 移除并返回指定索引的页面控件（不删除）。
     */
    QWidget* takePage(int index);
    QWidget* pageAt(int index) const;
    int pageCount() const;
    /**
     * @brief Returns the disposal mode configured for the page at index.
     * zh_CN: 返回指定索引页面的销毁方式。
     */
    WidgetOwnership pageOwnershipAt(int index) const;

    int currentIndex() const { return m_currentIndex; }
    void setCurrentIndex(int index);

    Qt::Orientation orientation() const { return m_orientation; }
    void setOrientation(Qt::Orientation orientation);

    bool isDragToFlipEnabled() const { return bool(m_drag); }
    void setDragToFlipEnabled(bool enabled);

    bool showNavigationButtons() const { return m_showNavButtons; }
    bool areNavigationButtonsVisible() const { return showNavigationButtons(); }
    void setShowNavigationButtons(bool show);

    bool showPageIndicator() const { return m_showPageIndicator; }
    bool isPageIndicatorVisible() const { return showPageIndicator(); }
    void setShowPageIndicator(bool show);

    qreal slideOffset() const { return m_slideOffset; }
    void setSlideOffset(qreal offset);

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

    void goNext();
    void goPrevious();

signals:
    void currentIndexChanged(int index);
    void orientationChanged();
    void dragToFlipEnabledChanged();
    void showNavigationButtonsChanged();
    void showPageIndicatorChanged();

protected:
    bool event(QEvent* event) override;
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void changeEvent(QEvent* event) override;
    void enterEvent(FluentEnterEvent* event) override;
    void leaveEvent(QEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;

private:
    std::unique_ptr<::compatibility::detail::ScopedWidgetCursor> m_pointerCursor;
    struct PageRecord {
        QWidget* identity = nullptr;
        QPointer<QWidget> page;
        QPointer<QWidget> originalParent;
        WidgetOwnership ownership = WidgetOwnership::Owned;
        QMetaObject::Connection destroyedConnection;
    };

    // ── Geometry. zh_CN: 几何 ──
    QRect contentRect() const;
    QRect prevButtonRect() const;
    QRect nextButtonRect() const;
    QRect pageIndicatorRect() const;

    // ── Internals. zh_CN: 内部 ──
    void layoutPages();
    void positionVisiblePages();
    void setSlideNeighbor(int index);
    void animateSlide(qreal startOffset);
    void cancelDrag(bool animate);
    void updateDrag(const QPoint& position);
    void finishDrag(const QPoint& position);
    void drawNavButton(QPainter& p, const QRect& rect, bool isNext, bool hovered, bool pressed);
    void drawPageIndicator(QPainter& p);
    void updateMask();
    void raiseOverlay();
    QPoint m_hoverPosition;
    void refreshNavigationHover();
    void updateVisuals();
    int indexOfPage(const QWidget* page) const;
    PageRecord extractPageRecord(int index);
    void updateAfterPageRemoval(int index);
    void handlePageDestroyed(QWidget* page);
    bool isValidPageIndex(int index) const;

    QWidget* m_overlay = nullptr;
    QList<PageRecord> m_pages;
    int m_currentIndex = -1;
    Qt::Orientation m_orientation = Qt::Horizontal;
    bool m_showNavButtons = true;
    bool m_showPageIndicator = true;

    // Animation state. zh_CN: 动画。
    qreal m_slideOffset = 0.0;
    QPropertyAnimation* m_slideAnimation = nullptr;
    int m_animatingFromIndex = -1;
    struct DragState;
    std::unique_ptr<DragState> m_drag;

    // Hover state. zh_CN: 悬停状态。
    bool m_isHovered = false;
    bool m_prevBtnHovered = false;
    bool m_nextBtnHovered = false;
    bool m_prevBtnPressed = false;
    bool m_nextBtnPressed = false;

    // Wheel / trackpad input
    QElapsedTimer m_wheelCooldown;
    int m_gestureAccum = 0;         // Phase-based gesture accumulation
    bool m_gestureConsumed = false; // Current phase gesture already flipped
    int m_pendingFlipDir = 0;       // Queued flip during animation (-1 prev, 0 none, 1 next)
    int m_npAccum = 0;              // NoScrollPhase cluster accumulation
    bool m_npConsumed = false;      // Current NoScrollPhase cluster already flipped
    bool m_destroying = false;
};

} // namespace fluent::collections

#endif // FLIPVIEW_H
