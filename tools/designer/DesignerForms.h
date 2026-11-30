#pragma once

#include <QWidget>
namespace fluent::layout {
class Accordion;
class FlexLayout;
} // namespace fluent::layout

namespace fluent::spatial {
class SpatialItem;
class SpatialView;
} // namespace fluent::spatial

namespace fluentqt_designer {

// QWidget host for a layout that Designer cannot instantiate as a custom QLayout.
class FlexForm : public QWidget {
    Q_OBJECT
    Q_PROPERTY(int padding READ padding WRITE setPadding)
public:
    explicit FlexForm(QWidget* parent = nullptr);
    fluent::layout::FlexLayout* flexLayout() const;
    int padding() const;
    void setPadding(int value);
    Q_INVOKABLE void addFormWidget(QWidget* widget);
    void insertFormWidget(int index, QWidget* widget);
};

// Designer page commands can also supply an ordinary QWidget. Preserve it across save and undo.
void insertFormSection(fluent::layout::Accordion* host, int index, QWidget* page);
QWidget* formSectionPage(fluent::layout::Accordion* host, int index);
void removeFormSection(fluent::layout::Accordion* host, int index);

// Pass a heap-allocated form body after setupUi(). On success the host owns it.
// Ordinary forms return the body itself. Unknown or unavailable hosts return nullptr.
QWidget* makeFormHost(QWidget* body, QWidget* owner = nullptr);
void showFormHost(QWidget* host);

#ifdef FLUENT_QT_HAS_SPATIAL
// Insert an edited SpatialItem template into an existing scene. The view owns the body.
fluent::spatial::SpatialItem* addSpatialForm(fluent::spatial::SpatialView* view, QWidget* body);
#endif

} // namespace fluentqt_designer
