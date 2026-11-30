#include "DesignerForms.h"

#include <FluentQt/DialogsFlyouts.h>
#include <FluentQt/Layout.h>
#include <FluentQt/Windowing.h>
#ifdef FLUENT_QT_HAS_SPATIAL
#include <FluentQt/Spatial.h>
#endif
#include <algorithm>
#include <QDialogButtonBox>
#include <QVariant>
#include <QVBoxLayout>

namespace fluentqt_designer {
using fluent::dialogs_flyouts::ContentDialog;
using fluent::dialogs_flyouts::Dialog;
using fluent::windowing::Window;

namespace {
class WrappedPage final : public fluent::layout::Expander {
public:
    using Expander::Expander;
};
} // namespace

FlexForm::FlexForm(QWidget* parent) : QWidget(parent)
{
    new fluent::layout::FlexLayout(this);
}

fluent::layout::FlexLayout* FlexForm::flexLayout() const
{
    return static_cast<fluent::layout::FlexLayout*>(layout());
}

int FlexForm::padding() const
{
    return layout()->contentsMargins().left();
}

void FlexForm::setPadding(int value)
{
    layout()->setContentsMargins(value, value, value, value);
}

void FlexForm::addFormWidget(QWidget* widget)
{
    layout()->addWidget(widget);
}

void FlexForm::insertFormWidget(int index, QWidget* widget)
{
    // Designer can insert into the middle when undoing removal.
    if (!widget)
        return;
    layout()->removeWidget(widget);
    const auto tail = std::clamp(index, 0, layout()->count());
    QVector<QWidget*> following;
    for (int i = tail; i < layout()->count(); ++i)
        following.append(layout()->itemAt(i)->widget());
    addFormWidget(widget);
    for (auto* child : following)
        addFormWidget(child);
}

void insertFormSection(fluent::layout::Accordion* host, int index, QWidget* page)
{
    if (!page)
        return;
    auto* section = qobject_cast<fluent::layout::Expander*>(page);
    if (!section) {
        section = new WrappedPage(host);
        const auto text = page->property("text").toString().trimmed();
        section->setHeaderText(text.isEmpty() ? page->objectName() : text);
        section->setContentWidget(page, fluent::WidgetOwnership::Owned);
    }
    host->insertItem(index, section, fluent::WidgetOwnership::Owned);
}

QWidget* formSectionPage(fluent::layout::Accordion* host, int index)
{
    auto* section = host->itemAt(index);
    return dynamic_cast<WrappedPage*>(section) ? section->contentWidget() : section;
}

void removeFormSection(fluent::layout::Accordion* host, int index)
{
    if (auto* wrapper = dynamic_cast<WrappedPage*>(host->takeItem(index))) {
        wrapper->takeContentWidget();
        delete wrapper;
    }
}

#ifdef FLUENT_QT_HAS_SPATIAL
fluent::spatial::SpatialItem* addSpatialForm(fluent::spatial::SpatialView* view, QWidget* body)
{
    if (!view || !body)
        return nullptr;
    auto* item = view->addWidget(body, fluent::WidgetOwnership::Owned);
    if (item) {
        const QVariant scale = body->property("fluentItemScale");
        if (scale.isValid())
            item->setScale(scale.toDouble());
        item->setRotation(QVector3D(0, body->property("fluentItemRotationY").toFloat(), 0));
    }
    return item;
}
#endif

QWidget* makeFormHost(QWidget* body, QWidget* owner)
{
    if (!body)
        return nullptr;
    const QString kind = body->property("fluentFormHost").toString();
    const QString title = body->windowTitle();
    const QSize size = body->size();
    QWidget* host = nullptr;
    if (kind.isEmpty())
        return body;
    if (owner == body || (owner && body->isAncestorOf(owner)))
        return nullptr;
    if (kind == QStringLiteral("Window")) {
        auto* window = new Window(owner);
        window->setContentWidget(body);
        host = window;
    } else if (kind == QStringLiteral("Dialog")) {
        auto* dialog = new Dialog(owner);
        auto* layout = new QVBoxLayout(dialog);
        layout->addWidget(body);
        if (auto* buttons = body->findChild<QDialogButtonBox*>(QStringLiteral("buttonBox"))) {
            QObject::connect(buttons, &QDialogButtonBox::accepted, dialog, &QDialog::accept);
            QObject::connect(buttons, &QDialogButtonBox::rejected, dialog, &QDialog::reject);
        }
        host = dialog;
    } else if (kind == QStringLiteral("ContentDialog")) {
        auto* dialog = new ContentDialog(owner);
        dialog->setTitle(title);
        dialog->setPrimaryButtonText(body->property("fluentPrimaryText").toString());
        dialog->setCloseButtonText(body->property("fluentCloseText").toString());
        dialog->setContent(body);
        host = dialog;
#ifdef FLUENT_QT_HAS_SPATIAL
    } else if (kind == QStringLiteral("SpatialItem")) {
        auto* view = new fluent::spatial::SpatialView(owner);
        if (!addSpatialForm(view, body)) {
            delete view;
            return nullptr;
        }
        host = view;
#endif
    } else {
        return nullptr;
    }
    host->setWindowTitle(title);
    host->resize(size.expandedTo(host->sizeHint()));
    return host;
}

void showFormHost(QWidget* host)
{
    if (auto* dialog = qobject_cast<Dialog*>(host))
        dialog->open();
    else if (host)
        host->show();
}
} // namespace fluentqt_designer
