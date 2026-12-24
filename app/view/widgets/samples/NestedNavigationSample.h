#pragma once

#include <FluentQt/FluentQt.h>
#include <QHBoxLayout>
#include <QVBoxLayout>

namespace fluent::gallery {

// One page selection drives both the inline children and the compact flyout.
// zh_CN: 内联子项与紧凑浮层共享同一个页面选择。
class NestedNavigationSample final : public QWidget {
    using Button = basicinput::Button;
    using Flyout = dialogs_flyouts::Flyout;
    using Label = textfields::Label;

public:
    explicit NestedNavigationSample(QWidget* parent = nullptr) : QWidget(parent)
    {
        auto* body = new QVBoxLayout(this);
        body->setContentsMargins(0, 0, 0, 0);
        body->setSpacing(8);
        m_toggle = new Button(this);
        m_toggle->setIconGlyph(Typography::Icons::GlobalNav);
        body->addWidget(m_toggle, 0, Qt::AlignLeft);
        m_nav = new navigation::NavigationView(this);
        m_nav->setObjectName("navigationViewNestedMenuPreview");
        m_nav->setMinimumWidth(440);
        m_nav->setMaximumWidth(620);
        m_nav->setFixedHeight(232);
        m_nav->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        m_nav->setDisplayMode(navigation::NavigationView::DisplayMode::Left);
        m_nav->setExpandedPaneWidth(180);
        m_nav->setCompactPaneWidth(52);
        m_nav->setPaneOpen(true);
        body->addWidget(m_nav);

        auto* pane = new QWidget(m_nav);
        auto* rows = new QVBoxLayout(pane);
        rows->setContentsMargins(8, 8, 8, 8);
        rows->setSpacing(4);
        m_home = addRow(rows, "Home", Typography::Icons::Home);
        m_library = addRow(rows, "Library", Typography::Icons::Folder);
        m_chevron = new FontIcon(m_library);
        m_chevron->setAttribute(Qt::WA_TransparentForMouseEvents);
        m_library->layout()->addWidget(m_chevron);
        m_children = new QWidget(pane);
        auto* inlineRows = new QVBoxLayout(m_children);
        inlineRows->setContentsMargins(24, 0, 0, 0);
        inlineRows->setSpacing(4);
        rows->addWidget(m_children);
        rows->addStretch();
        m_nav->setMainChromeWidget(pane);

        m_flyout = new Flyout(m_library);
        m_flyout->setAccessibleName("Library");
        m_flyout->setPlacement(Flyout::Right);
        // Flyout attaches to the top-level window when opened.
        connect(this, &QObject::destroyed, m_flyout, &QObject::deleteLater);
        auto* flyoutRows = new QVBoxLayout(m_flyout);
        flyoutRows->setContentsMargins(6, 6, 6, 6);
        flyoutRows->setSpacing(4);
        const QStringList pages{"Home", "Documents", "Downloads"};
        auto* host = m_nav->contentHost();
        for (int i = 0; i < pages.size(); ++i) {
            auto* page = new Label(i ? "Library / " + pages[i] : pages[i], host);
            page->setAlignment(Qt::AlignCenter);
            page->setFluentTypography(Typography::FontRole::BodyStrong);
            host->insertPage(i, page);
            if (i == 0)
                continue;
            for (auto* list : {inlineRows, flyoutRows}) {
                auto* child = new Button(pages[i], list->parentWidget());
                child->setMinimumWidth(124);
                list->addWidget(child);
                connect(child, &Button::clicked, this, [this, i] { navigate(i); });
                m_routes.append({child, i});
            }
        }
        connect(m_toggle, &Button::clicked, this, [this] {
            m_flyout->close();
            m_nav->setPaneOpen(!m_nav->isPaneOpen());
            refresh();
        });
        connect(m_home, &Button::clicked, this, [this] { navigate(0); });
        connect(m_library, &Button::clicked, this, [this] {
            if (!m_nav->isPaneOpen()) {
                m_flyout->showAt(m_library);
                return;
            }
            m_expanded = !m_expanded;
            refresh();
        });
        host->setCurrentIndex(0, 0, false);
        refresh();
    }

private:
    Button* addRow(QVBoxLayout* rows, const QString& text, const QString& glyph)
    {
        auto* button = new Button(rows->parentWidget());
        button->setAccessibleName(text);
        button->setToolTip(text);
        button->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        button->setFixedHeight(36);
        auto* row = new QHBoxLayout(button);
        row->setContentsMargins(8, 0, 8, 0);
        row->setSpacing(8);
        auto* icon = new FontIcon(glyph, button);
        icon->setFixedSize(20, 20);
        auto* label = new Label(text, button);
        label->setTextColorRole(Label::TextColorRole::Primary);
        label->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        icon->setAttribute(Qt::WA_TransparentForMouseEvents);
        label->setAttribute(Qt::WA_TransparentForMouseEvents);
        row->addWidget(icon);
        row->addWidget(label, 1);
        row->addStretch();
        m_labels.append(label);
        rows->addWidget(button);
        return button;
    }

    void navigate(int index)
    {
        auto* host = m_nav->contentHost();
        host->setCurrentIndex(index, index >= host->currentIndex() ? 1 : -1, true);
        if (index != 0)
            m_expanded = true;
        m_flyout->close();
        refresh();
    }

    void refresh()
    {
        const bool open = m_nav->isPaneOpen();
        const int index = m_nav->contentHost()->currentIndex();
        m_toggle->setText(open ? "Collapse pane" : "Expand pane");
        for (auto* label : m_labels)
            label->setVisible(open);
        m_chevron->setVisible(open);
        m_chevron->setGlyph(m_expanded ? Typography::Icons::ChevronDown : Typography::Icons::ChevronRight);
        m_children->setVisible(open && m_expanded);
        m_home->setFluentStyle(index == 0 ? Button::Standard : Button::Subtle);
        m_library->setFluentStyle(index != 0 && !(open && m_expanded) ? Button::Standard : Button::Subtle);
        for (const auto& route : m_routes)
            route.first->setFluentStyle(index == route.second ? Button::Accent : Button::Subtle);
    }

    navigation::NavigationView* m_nav;
    Button* m_toggle;
    Button* m_home;
    Button* m_library;
    FontIcon* m_chevron;
    QWidget* m_children;
    Flyout* m_flyout;
    QList<Label*> m_labels;
    QList<QPair<Button*, int>> m_routes;
    bool m_expanded = true;
};
} // namespace fluent::gallery
