#pragma once

#include <FluentQt/FluentQt.h>
#include <QVBoxLayout>

namespace fluent::gallery {

inline QWidget* createMarkdownCitation(QWidget* parent)
{
    auto* root = new QWidget(parent);
    auto* layout = new QVBoxLayout(root);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(8);
    layout->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    auto* report = new textfields::MarkdownView(root);
    report->setObjectName(QStringLiteral("citationReport"));
    report->setCitation(QStringLiteral("cfg.fan"), QStringLiteral("Fan speed"));
    report->setCitation(QStringLiteral("cfg.temp"), QStringLiteral("Temperature limit"));
    report->setScrollable(false);
    report->setFrameVisible(false);
    report->setMarkdown(
        QStringLiteral("Fan speed increased [1](cite:cfg.fan). Temperature limit lowered [2](cite:cfg.temp)."));
    auto* diff = new textfields::DiffView(root);
    diff->setObjectName(QStringLiteral("citationDiff"));
    diff->setViewMode(textfields::DiffView::ViewMode::Unified);
    diff->setFixedHeight(230);
    diff->setContextLines(1);
    const auto common = QStringLiteral("\nmode=auto\nport=3\nunit=C\nlog=true\nzone=1\nsensor=board\ncycle=20\n");
    diff->setOriginalText(QStringLiteral("rpm=900") + common + QStringLiteral("limit=95"));
    diff->setModifiedText(QStringLiteral("rpm=1200") + common + QStringLiteral("limit=85"));
    QObject::connect(report, &textfields::MarkdownView::citationActivated, diff, [diff](const QString& id) {
        diff->jumpToHunk(id == QStringLiteral("cfg.fan") ? 0 : 1);
    });
    layout->addWidget(report);
    layout->addWidget(diff);
    return root;
}

} // namespace fluent::gallery
