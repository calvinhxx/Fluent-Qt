#pragma once

#include <FluentQt/FluentQt.h>
#include <QJsonDocument>
#include <QJsonObject>
#include <QUrl>

namespace fluent::gallery {

inline QWidget* createPreviewLinks(QWidget* parent)
{
    using basicinput::Button;
    using basicinput::HyperlinkButton;
    auto* panel = new QWidget(parent);
    auto* row = new layout::FlexLayout(panel);
    row->setContentsMargins(0, 0, 0, 0);
    row->setWrap(layout::FlexLayout::Wrap::Wrap);
    row->setAlignItems(layout::FlexLayout::AlignItems::Center);
    row->setColumnGap(12);
    row->setRowGap(8);

    auto* preview = new Button("Continue", panel);
    preview->setObjectName("previewPreset");
    preview->setMinimumWidth(preview->sizeHint().width());
    preview->setAccessibleDescription("Switch the Button Playground preset");
    auto* playground = new HyperlinkButton("Playground · Light · Python", panel);
    playground->setObjectName("previewPlaygroundLink");
    playground->setMinimumWidth(playground->sizeHint().width());
    auto* studio = new HyperlinkButton("Page Studio · Device monitor", panel);
    studio->setObjectName("previewStudioLink");
    studio->setUrl(QUrl("https://calvinhxx.github.io/Fluent-Qt/studio/?template=device-monitor&intro=0"));
    row->addWidget(preview);
    row->addWidget(playground);
    row->addWidget(studio);
    auto* audit = new HyperlinkButton("Check three widths", panel);
    audit->setObjectName("previewAuditLink");
    audit->setUrl(QUrl("https://calvinhxx.github.io/Fluent-Qt/studio/?template=device-monitor&intro=0&audit=1"));
    row->addWidget(audit);

    // Only these two built-in presets are encoded. No editor or project data is read.
    // zh_CN: 只编码两组内置预设，不读取输入框或项目数据。
    const auto setPreset = [preview, playground](bool review) {
        const QString text = review ? "Review" : "Continue";
        preview->setText(text);
        preview->setFluentStyle(review ? Button::Accent : Button::Standard);
        preview->setProperty("fluentThemeOverride", int(review ? FluentElement::Dark : FluentElement::Light));
        preview->onThemeUpdated();
        const QJsonObject values{{"text", text}, {"fluentStyle", review ? "Accent" : "Standard"}};
        const QJsonObject state{{"route", "button"}, {"sample", "button-styles"}, {"state", "styles"}, {"target", 1},
            {"theme", review ? "dark" : "light"}, {"language", review ? "cpp" : "python"}, {"width", 900},
            {"height", 650}, {"values", values}};
        const auto token =
            QJsonDocument(state)
                .toJson(QJsonDocument::Compact)
                .toBase64(QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals);
        QUrl url("https://calvinhxx.github.io/Fluent-Qt/api/button/?playground=1");
        url.setFragment("preview=v1." + QString::fromLatin1(token));
        playground->setUrl(url);
        playground->setText(review ? "Playground · Dark · C++" : "Playground · Light · Python");
    };
    setPreset(true);
    QObject::connect(preview, &QAbstractButton::clicked, panel, [preview, setPreset] {
        setPreset(preview->fluentStyle() != Button::Accent);
    });
    return panel;
}

} // namespace fluent::gallery
