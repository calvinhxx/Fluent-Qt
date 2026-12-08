#pragma once

#include "DesignerForms.h"

#include <QtDesigner/QDesignerContainerExtension>
#include <QtDesigner/QDesignerFormEditorInterface>
#include <QtDesigner/QExtensionFactory>
#include <QtDesigner/QExtensionManager>

#include <FluentQt/Layout.h>
#include <FluentQt/Scrolling.h>

namespace fluentqt_designer {

class PageExtension final : public QObject, public QDesignerContainerExtension {
    Q_OBJECT
    Q_INTERFACES(QDesignerContainerExtension)
public:
    PageExtension(QWidget* host, QObject* parent) : QObject(parent), m_host(host) {}
    QWidget* widget(int index) const override
    {
        if (index != 0)
            return nullptr;
        if (auto* field = qobject_cast<fluent::layout::Field*>(m_host))
            return field->editor();
        if (auto* settingCard = qobject_cast<fluent::layout::SettingCard*>(m_host))
            return settingCard->actionWidget();
        if (auto* expander = qobject_cast<fluent::layout::Expander*>(m_host))
            return expander->contentWidget();
        return static_cast<fluent::scrolling::ScrollView*>(m_host)->contentWidget();
    }
    int count() const override { return widget(0) ? 1 : 0; }
    int currentIndex() const override { return count() - 1; }
    bool canAddWidget() const override { return count() == 0; }
    bool canRemove(int index) const override { return widget(index) != nullptr; }
    void setCurrentIndex(int) override {}
    void addWidget(QWidget* page) override { insertWidget(0, page); }
    void insertWidget(int index, QWidget* page) override
    {
        if (index != 0 || !canAddWidget())
            return;
        if (auto* field = qobject_cast<fluent::layout::Field*>(m_host))
            field->setEditor(page, fluent::WidgetOwnership::Owned);
        else if (auto* settingCard = qobject_cast<fluent::layout::SettingCard*>(m_host))
            settingCard->setActionWidget(page, fluent::WidgetOwnership::Owned);
        else if (auto* expander = qobject_cast<fluent::layout::Expander*>(m_host))
            expander->setContentWidget(page, fluent::WidgetOwnership::Owned);
        else
            static_cast<fluent::scrolling::ScrollView*>(m_host)->setContentWidget(page, fluent::WidgetOwnership::Owned);
    }
    void remove(int index) override
    {
        if (!canRemove(index))
            return;
        if (auto* field = qobject_cast<fluent::layout::Field*>(m_host))
            field->takeEditor();
        else if (auto* settingCard = qobject_cast<fluent::layout::SettingCard*>(m_host))
            settingCard->takeActionWidget();
        else if (auto* expander = qobject_cast<fluent::layout::Expander*>(m_host))
            expander->takeContentWidget();
        else
            static_cast<fluent::scrolling::ScrollView*>(m_host)->takeContentWidget();
    }

private:
    QWidget* m_host;
};

class MultiChildExtension : public QObject, public QDesignerContainerExtension {
    Q_OBJECT
    Q_INTERFACES(QDesignerContainerExtension)
public:
    using QObject::QObject;
    int currentIndex() const override { return qMin(m_current, count() - 1); }
    bool canAddWidget() const override { return true; }
    bool canRemove(int index) const override { return index >= 0 && index < count(); }
    void setCurrentIndex(int index) override
    {
        if (canRemove(index))
            m_current = index;
    }
    void addWidget(QWidget* page) override { insertWidget(count(), page); }

private:
    int m_current = 0;
};

class AccordionExtension final : public MultiChildExtension {
public:
    AccordionExtension(fluent::layout::Accordion* host, QObject* parent) : MultiChildExtension(parent), m_host(host) {}
    QWidget* widget(int index) const override { return formSectionPage(m_host, index); }
    int count() const override { return m_host->count(); }
    void insertWidget(int index, QWidget* page) override { insertFormSection(m_host, index, page); }
    void remove(int index) override { removeFormSection(m_host, index); }

private:
    fluent::layout::Accordion* m_host;
};

class SettingGroupExtension final : public MultiChildExtension {
public:
    SettingGroupExtension(fluent::layout::SettingGroup* host, QObject* parent)
        : MultiChildExtension(parent), m_host(host)
    {}
    QWidget* widget(int index) const override { return m_host->cardAt(index); }
    int count() const override { return m_host->count(); }
    void insertWidget(int index, QWidget* page) override
    {
        m_host->insertCard(index, page, fluent::WidgetOwnership::Owned);
    }
    void remove(int index) override { (void)m_host->takeCard(index); }

private:
    fluent::layout::SettingGroup* m_host;
};

class FlexExtension final : public MultiChildExtension {
public:
    FlexExtension(FlexForm* host, QObject* parent) : MultiChildExtension(parent), m_host(host) {}
    QWidget* widget(int index) const override
    {
        auto* item = m_host->layout()->itemAt(index);
        return item ? item->widget() : nullptr;
    }
    int count() const override { return m_host->layout()->count(); }
    void insertWidget(int index, QWidget* page) override { m_host->insertFormWidget(index, page); }
    void remove(int index) override { delete m_host->layout()->takeAt(index); }

private:
    FlexForm* m_host;
};

class PageFactory final : public QExtensionFactory {
public:
    using QExtensionFactory::QExtensionFactory;
    QObject* createExtension(QObject* object, const QString& iid, QObject* parent) const override
    {
        if (iid != Q_TYPEID(QDesignerContainerExtension))
            return nullptr;
        if (auto* flex = qobject_cast<FlexForm*>(object))
            return new FlexExtension(flex, parent);
        if (auto* accordion = qobject_cast<fluent::layout::Accordion*>(object))
            return new AccordionExtension(accordion, parent);
        if (auto* settingGroup = qobject_cast<fluent::layout::SettingGroup*>(object))
            return new SettingGroupExtension(settingGroup, parent);
        if (qobject_cast<fluent::layout::Field*>(object) || qobject_cast<fluent::layout::SettingCard*>(object)
            || qobject_cast<fluent::layout::Expander*>(object) || qobject_cast<fluent::scrolling::ScrollView*>(object))
            return new PageExtension(static_cast<QWidget*>(object), parent);
        return nullptr;
    }
};

} // namespace fluentqt_designer
