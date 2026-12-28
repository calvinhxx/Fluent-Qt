#include "TextFieldsSamples.h"
#include "DiffReviewSample.h"
#include "MemberSelectionSample.h"
#include "AsyncSearchSample.h"
#include "CaretCompletionSample.h"
#include "MarkdownCitationSample.h"
#include "InputSampleColumns.h"

#include <cmath>

#include <QFormLayout>
#include <QHBoxLayout>
#include <QFile>
#include <QIntValidator>
#include <QPainter>
#include <QPoint>
#include <QSizePolicy>
#include <QVBoxLayout>

#include "components/basicinput/Button.h"
#include "components/basicinput/ToggleSwitch.h"
#include "components/menus_toolbars/Menu.h"
#include "components/menus_toolbars/MenuBar.h"
#include "components/textfields/AutoSuggestBox.h"
#include "components/textfields/CodeBlock.h"
#include "components/textfields/DiffView.h"
#include "components/textfields/EditingCommandRouter.h"
#include "components/textfields/Label.h"
#include "components/textfields/LineEdit.h"
#include "components/textfields/MarkdownView.h"
#include "components/textfields/PromptComposer.h"
#include "components/textfields/NumberBox.h"
#include "components/textfields/PasswordBox.h"
#include "components/textfields/TextEdit.h"
#include "design/Typography.h"
#include "view/support/GalleryEditingCommands.h"
#include "SampleBuilders.h"

namespace fluent::gallery {
namespace {

using fluent::basicinput::Button;
using fluent::menus_toolbars::FluentMenu;
using fluent::menus_toolbars::FluentMenuBar;
using fluent::textfields::AutoSuggestBox;
using fluent::textfields::CodeBlock;
using fluent::textfields::EditingCommandRouter;
using fluent::textfields::Label;
using fluent::textfields::LineEdit;
using fluent::textfields::NumberBox;
using fluent::textfields::PasswordBox;
using fluent::textfields::TextEdit;
using samples::horizontalGroup;
using samples::makeSample;

class TextFieldSampleSurface : public QWidget, public fluent::FluentElement {
public:
    explicit TextFieldSampleSurface(QWidget* parent = nullptr) : QWidget(parent)
    {
        setSizePolicy(QSizePolicy::MinimumExpanding, QSizePolicy::Fixed);
        auto* layout = new QVBoxLayout(this);
        layout->setContentsMargins(16, 14, 16, 16);
        layout->setSpacing(12);
        layout->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(themeColors().strokeCard);
        painter.setBrush(themeColors().bgCanvas);
        painter.drawRoundedRect(rect().adjusted(0, 0, -1, -1), themeRadius().overlay, themeRadius().overlay);
    }
};

class ElideValueCell : public QWidget, public fluent::FluentElement {
public:
    explicit ElideValueCell(const QString& text, Qt::TextElideMode mode, int labelWidth, QWidget* parent = nullptr)
        : QWidget(parent)
    {
        setFixedSize(labelWidth + 22, 34);
        setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);

        auto* layout = new QHBoxLayout(this);
        layout->setContentsMargins(10, 0, 10, 0);
        layout->setSpacing(0);

        auto* label = new Label(text, this);
        label->setFluentTypography(Typography::FontRole::Body);
        label->setTextColorRole(Label::TextColorRole::Primary); // QSS-proof on the styled preview surface
        label->setTextElideMode(mode);
        label->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        label->setFixedWidth(labelWidth);
        layout->addWidget(label, 0, Qt::AlignVCenter);
    }

    void onThemeUpdated() override { update(); }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);

        const QRectF bgRect = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
        painter.setPen(QPen(themeColors().strokeDefault, 1));
        painter.setBrush(themeColors().controlDefault);
        painter.drawRoundedRect(bgRect, themeRadius().control, themeRadius().control);
    }
};

TextFieldSampleSurface* textFieldSurface(QWidget* parent, int spacing = 12)
{
    auto* surface = new TextFieldSampleSurface(parent);
    surface->layout()->setSpacing(spacing);
    return surface;
}

Label* makeStatusLabel(QWidget* parent, const QString& text)
{
    auto* label = new Label(text, parent);
    label->setFluentTypography(Typography::FontRole::Body);
    label->setWordWrap(true);
    label->setTextColorRole(Label::TextColorRole::Primary); // QSS-proof on the styled preview surface
    return label;
}

QString textChangeReasonName(AutoSuggestBox::TextChangeReason reason)
{
    switch (reason) {
    case AutoSuggestBox::TextChangeReason::UserInput:
        return QStringLiteral("UserInput");
    case AutoSuggestBox::TextChangeReason::ProgrammaticChange:
        return QStringLiteral("ProgrammaticChange");
    case AutoSuggestBox::TextChangeReason::SuggestionChosen:
        return QStringLiteral("SuggestionChosen");
    }
    return QString();
}

QString numberValueText(double value)
{
    if (std::isnan(value))
        return QStringLiteral("Value: NaN");
    return QStringLiteral("Value: %1").arg(value, 0, 'f', 2);
}

QString lineCountText(const TextEdit* textEdit)
{
    const int lineCount = qMax(1, textEdit->toPlainText().count(QLatin1Char('\n')) + 1);
    return QStringLiteral("Lines: %1, visible range: %2-%3")
        .arg(lineCount)
        .arg(textEdit->minVisibleLines())
        .arg(textEdit->maxVisibleLines());
}

const QStringList& fruitSuggestions()
{
    static const QStringList suggestions{QStringLiteral("Apple"), QStringLiteral("Apricot"), QStringLiteral("Banana"),
        QStringLiteral("Blueberry"), QStringLiteral("Cherry"), QStringLiteral("Grape"), QStringLiteral("Orange"),
        QStringLiteral("Strawberry")};
    return suggestions;
}

void addLabeledWidget(QWidget* parent, QVBoxLayout* layout, const QString& labelText, QWidget* widget)
{
    auto* row = horizontalGroup(parent, 12);
    auto* rowLayout = static_cast<QHBoxLayout*>(row->layout());

    auto* label = makeStatusLabel(row, labelText);
    label->setMinimumWidth(label->fontMetrics().horizontalAdvance(QStringLiteral("Header placeholder")));

    rowLayout->addWidget(label, 0, Qt::AlignVCenter);
    rowLayout->addWidget(widget, 0, Qt::AlignVCenter);
    rowLayout->addStretch(1);
    layout->addWidget(row);
}

void addElideRow(QWidget* parent,
    QVBoxLayout* layout,
    const QString& caption,
    const QString& text,
    Qt::TextElideMode mode,
    int width)
{
    auto* row = horizontalGroup(parent, 12);
    auto* rowLayout = static_cast<QHBoxLayout*>(row->layout());

    auto* captionLabel = makeStatusLabel(row, caption);
    captionLabel->setFluentTypography(Typography::FontRole::Caption);
    captionLabel->setMinimumWidth(captionLabel->fontMetrics().horizontalAdvance(QStringLiteral("ElideMiddle")) + 6);

    auto* valueCell = new ElideValueCell(text, mode, width, row);

    rowLayout->addWidget(captionLabel, 0, Qt::AlignVCenter);
    rowLayout->addWidget(valueCell, 0, Qt::AlignVCenter);
    rowLayout->addStretch(1);
    layout->addWidget(row);
}

QVector<GallerySample> tagInputSamples()
{
    auto basic = makeSample(
        QStringLiteral("tag-input-basic"), QStringLiteral("Select and remove tags"),
        QStringLiteral("Choose a suggestion, then remove its tag with the mouse or keyboard."),
        QStringLiteral(
            "auto* input = new fluent::textfields::TagInput(this);\n"
            "input->setAccessibleName(\"Technologies\");\n"
            "input->setPlaceholderText(\"Choose a technology\");\n"
            "input->setSuggestions({\"Qt\", \"C++\", \"Python\"});\n"
            "input->addItem(\"Qt\", \"Qt\");\n"
            "input->setMaximumWidth(360);"),
        [](QWidget* parent) {
            auto* input = new fluent::textfields::TagInput(parent);
            input->setAccessibleName(QStringLiteral("Technologies"));
            input->setObjectName(QStringLiteral("basicTagInput"));
            input->setPlaceholderText(QStringLiteral("Choose a technology"));
            input->setSuggestions({QStringLiteral("Qt"), QStringLiteral("C++"), QStringLiteral("Python")});
            input->addItem(QStringLiteral("Qt"), QStringLiteral("Qt"));
            input->setMaximumWidth(360);
            return input;
        },
        true);
    QFile source(QStringLiteral(":/app/samples/MemberSelectionSample.h"));
    source.open(QIODevice::ReadOnly);
    auto sample = makeSample(
        QStringLiteral("tag-input-project-members"), QStringLiteral("Select project members"),
        QStringLiteral(
            "Choose members by name or email. Selected tags survive searches and failures; Chinese composition and keyboard navigation stay in the native editor."),
        QString::fromUtf8(source.readAll()), [](QWidget* parent) { return new MemberSelectionSample(parent); }, true);
    sample.usageSnippet = QStringLiteral(
        "auto* input = new fluent::textfields::TagInput(this);\n"
        "input->setSuggestionModel(memberModel);\n"
        "input->setAsyncSuggestionsEnabled(true);\n"
        "input->addItem(\"chen-design\", \"Chen Chen · Design team\");\n"
        "input->addItem(\"lin\", \"Lin Xiao\");\n"
        "// Suggestions carry a stable key and a label in Qt::UserRole.\n"
        "connect(input, &AutoSuggestBox::suggestionsRequested, this, searchMembers);\n"
        "connect(input, &fluent::textfields::TagInput::tokensSubmitted, this, resolveEmails);\n"
        "// Full example includes the directory, retry and read-only controls.");
    sample.sourceFiles = {
        {QStringLiteral("MemberSelectionSample.h"), QStringLiteral("cpp"), sample.codeSnippet, sample.usageSnippet}};
    return {basic, sample};
}

QVector<GallerySample> autoSuggestBoxSamples()
{
    QVector<GallerySample> samples{
        makeSample(QStringLiteral("auto-suggest-box-suggestions"), QStringLiteral("Suggestions and query submit"),
            QStringLiteral("Suggestions, selection, and query submission are surfaced as separate signals."),
            QStringLiteral(
                "auto* box = new AutoSuggestBox(this);\n"
                "box->setHeader(\"Fruit\");\n"
                "box->setPlaceholderText(\"Type a fruit name\");\n"
                "box->setSuggestions({\"Apple\", \"Apricot\", \"Banana\", \"Blueberry\"});\n"
                "\n"
                "connect(box, &AutoSuggestBox::textChangedWithReason,\n"
                "        statusLabel, [statusLabel](const QString& text,\n"
                "                        AutoSuggestBox::TextChangeReason reason) {\n"
                "            statusLabel->setText(QStringLiteral(\"Text: %1, reason: %2\")\n"
                "                .arg(text, textChangeReasonName(reason)));\n"
                "        });\n"
                "connect(box, &AutoSuggestBox::suggestionChosen,\n"
                "        statusLabel, [statusLabel](const QVariant& item) {\n"
                "            statusLabel->setText(QStringLiteral(\"Chosen: %1\").arg(item.toString()));\n"
                "        });\n"
                "connect(box, &AutoSuggestBox::querySubmitted,\n"
                "        statusLabel, [statusLabel](const QString& query, const QVariant& chosen) {\n"
                "            statusLabel->setText(QStringLiteral(\"Submitted: %1 (%2)\")\n"
                "                .arg(query, chosen.toString()));\n"
                "        });"),
            [](QWidget* parent) {
                auto* surface = textFieldSurface(parent);
                auto* layout = static_cast<QVBoxLayout*>(surface->layout());

                auto* box = new AutoSuggestBox(surface);
                box->setHeader(QStringLiteral("Fruit"));
                box->setPlaceholderText(QStringLiteral("Type a fruit name"));
                box->setSuggestions(fruitSuggestions());
                box->setFixedWidth(320);

                auto* status = makeStatusLabel(surface, QStringLiteral("Text: , reason: ProgrammaticChange"));
                status->setMinimumWidth(
                    status->fontMetrics().horizontalAdvance(QStringLiteral("Submitted: Strawberry (Strawberry)")));

                QObject::connect(box, &AutoSuggestBox::textChangedWithReason, status,
                    [status](const QString& text, AutoSuggestBox::TextChangeReason reason) {
                        status->setText(QStringLiteral("Text: %1, reason: %2").arg(text, textChangeReasonName(reason)));
                    });
                QObject::connect(box, &AutoSuggestBox::suggestionChosen, status, [status](const QVariant& item) {
                    status->setText(QStringLiteral("Chosen: %1").arg(item.toString()));
                });
                QObject::connect(box, &AutoSuggestBox::querySubmitted, status,
                    [status](const QString& query, const QVariant& chosen) {
                        status->setText(QStringLiteral("Submitted: %1 (%2)").arg(query, chosen.toString()));
                    });

                layout->addWidget(box);
                layout->addWidget(status);
                return surface;
            }),
        makeSample(QStringLiteral("auto-suggest-box-query-placement"), QStringLiteral("Search-style query button"),
            QStringLiteral("The query affordance can move left and use compact suggestion rows."),
            QStringLiteral(
                "auto* box = new AutoSuggestBox(this);\n"
                "box->setPlaceholderText(\"Filter commands\");\n"
                "box->setSuggestions({\"Open\", \"Open recent\", \"Save\", \"Save as\"});\n"
                "box->setQueryButtonPlacement(AutoSuggestBox::QueryButtonPlacement::Left);\n"
                "box->setQueryIconGlyph(Typography::Icons::Filter);\n"
                "box->setInputHeight(28);\n"
                "box->setQueryButtonSize(20);\n"
                "box->setClearButtonSize(18);\n"
                "box->setSuggestionFontRole(Typography::FontRole::Caption);\n"
                "box->setSuggestionItemHeight(28);\n"
                "\n"
                "connect(box, &AutoSuggestBox::querySubmitted,\n"
                "        statusLabel, [statusLabel](const QString& query, const QVariant&) {\n"
                "            statusLabel->setText(QStringLiteral(\"Filter: %1\").arg(query));\n"
                "        });"),
            [](QWidget* parent) {
                auto* surface = textFieldSurface(parent);
                auto* layout = static_cast<QVBoxLayout*>(surface->layout());

                auto* box = new AutoSuggestBox(surface);
                box->setPlaceholderText(QStringLiteral("Filter commands"));
                box->setSuggestions({QStringLiteral("Open"), QStringLiteral("Open recent"), QStringLiteral("Save"),
                    QStringLiteral("Save as"), QStringLiteral("Settings"), QStringLiteral("Sync")});
                box->setQueryButtonPlacement(AutoSuggestBox::QueryButtonPlacement::Left);
                box->setQueryIconGlyph(Typography::Icons::Filter);
                box->setInputHeight(28);
                box->setQueryButtonSize(20);
                box->setClearButtonSize(18);
                box->setSuggestionFontRole(Typography::FontRole::Caption);
                box->setSuggestionItemHeight(28);
                box->setFixedWidth(320);

                auto* status = makeStatusLabel(surface, QStringLiteral("Filter:"));
                QObject::connect(box, &AutoSuggestBox::querySubmitted, status,
                    [status](const QString& query, const QVariant&) {
                        status->setText(QStringLiteral("Filter: %1").arg(query));
                    });

                layout->addWidget(box);
                layout->addWidget(status);
                return surface;
            })};
    QFile source(QStringLiteral(":/app/samples/AsyncSearchSample.h"));
    source.open(QIODevice::ReadOnly);
    auto async = makeSample(
        QStringLiteral("auto-suggest-box-async"), QStringLiteral("Search a project directory"),
        QStringLiteral("Find a project, see matching results and keep typing while it loads."),
        QString::fromUtf8(source.readAll()), [](QWidget* parent) { return new AsyncSearchSample(parent); }, true);
    async.usageSnippet = QStringLiteral(
        "auto* box = new AutoSuggestBox(this);\n"
        "box->setSuggestionModel(projectModel);\n"
        "box->setAsyncSuggestionsEnabled(true);\n"
        "box->setDebounceInterval(200);\n"
        "box->setLoadingText(\"Searching projects…\");\n"
        "box->setEmptyText(\"No projects found\");\n"
        "connect(box, &AutoSuggestBox::suggestionsRequested, this, searchProjects);\n"
        "// In the asynchronous result callback, before changing projectModel:\n"
        "if (!box->isSuggestionRequestCurrent(requestId))\n"
        "    return;\n"
        "// Update projectModel, then expose the results and pagination state.\n"
        "box->completeSuggestionRequest(requestId, hasMore);\n"
        "// On failure: box->failSuggestionRequest(requestId, \"Couldn’t load projects\");\n"
        "// Full example includes the simulated service and retry controls.");
    QFile columnsSource(QStringLiteral(":/app/samples/InputSampleColumns.h"));
    columnsSource.open(QIODevice::ReadOnly);
    async.sourceFiles = {
        {QStringLiteral("AsyncSearchSample.h"), QStringLiteral("cpp"), async.codeSnippet, async.usageSnippet},
        {QStringLiteral("InputSampleColumns.h"), QStringLiteral("cpp"), QString::fromUtf8(columnsSource.readAll()),
            QString()}};
    samples.append(async);
    return samples;
}

QVector<GallerySample> labelSamples()
{
    return {
        makeSample(QStringLiteral("label-typography"), QStringLiteral("Typography roles"),
            QStringLiteral("Labels map text to the Fluent type ramp and preserve the role across theme updates."),
            QStringLiteral(
                "const QVector<QPair<Typography::FontRole, QString>> roles = {\n"
                "    {Typography::FontRole::Caption, \"Caption\"},\n"
                "    {Typography::FontRole::Body, \"Body\"},\n"
                "    {Typography::FontRole::BodyStrong, \"Body strong\"},\n"
                "    {Typography::FontRole::Subtitle, \"Subtitle\"},\n"
                "    {Typography::FontRole::Title, \"Title\"}\n"
                "};\n"
                "\n"
                "for (const auto& role : roles) {\n"
                "    auto* label = new Label(role.second, this);\n"
                "    label->setFluentTypography(role.first);\n"
                "}"),
            [](QWidget* parent) {
                auto* surface = textFieldSurface(parent, 8);
                auto* layout = static_cast<QVBoxLayout*>(surface->layout());
                const QVector<QPair<Typography::FontRole, QString>> roles{
                    {Typography::FontRole::Caption, QStringLiteral("Caption")},
                    {Typography::FontRole::Body, QStringLiteral("Body")},
                    {Typography::FontRole::BodyStrong, QStringLiteral("Body strong")},
                    {Typography::FontRole::Subtitle, QStringLiteral("Subtitle")},
                    {Typography::FontRole::Title, QStringLiteral("Title")}};
                for (const auto& role : roles) {
                    auto* label = new Label(role.second, surface);
                    label->setFluentTypography(role.first);
                    label->setTextColorRole(Label::TextColorRole::Primary); // QSS-proof on the styled preview surface
                    layout->addWidget(label);
                }
                return surface;
            }),
        makeSample(QStringLiteral("label-elide"), QStringLiteral("Elided values with full-text tooltip"),
            QStringLiteral("Elide modes keep the full text value while rendering a constrained label."),
            QStringLiteral(
                "auto* componentLabel = new Label(componentPathText, this);\n"
                "componentLabel->setTextElideMode(Qt::ElideMiddle);\n"
                "componentLabel->setFixedWidth(260);\n"
                "\n"
                "auto* releaseLabel = new Label(releaseText, this);\n"
                "releaseLabel->setTextElideMode(Qt::ElideRight);\n"
                "releaseLabel->setFixedWidth(190);\n"
                "\n"
                "auto* artifactLabel = new Label(artifactText, this);\n"
                "artifactLabel->setTextElideMode(Qt::ElideLeft);\n"
                "artifactLabel->setFixedWidth(240);"),
            [](QWidget* parent) {
                auto* surface = textFieldSurface(parent, 10);
                auto* layout = static_cast<QVBoxLayout*>(surface->layout());

                addElideRow(surface, layout, QStringLiteral("ElideRight"),
                    QStringLiteral("Quarterly release summary for the planning review"), Qt::ElideRight, 190);
                addElideRow(surface, layout, QStringLiteral("ElideMiddle"),
                    QStringLiteral("src/components/textfields/examples/LabelSample.cpp"), Qt::ElideMiddle, 260);
                addElideRow(surface, layout, QStringLiteral("ElideLeft"),
                    QStringLiteral("fluent-qt-release-textfields-label-preview-bundle"), Qt::ElideLeft, 240);
                return surface;
            })};
}

QVector<GallerySample> lineEditSamples()
{
    return {
        makeSample(
            QStringLiteral("line-edit-trailing-content"), QStringLiteral("Units and inline actions"),
            QStringLiteral("Keep the value easy to read, with its context close at hand."),
            QStringLiteral(
                "auto* width = new LineEdit(this);\n"
                "width->setAccessibleName(\"Canvas width\");\n"
                "width->setText(\"1280\");\n"
                "width->setTrailingText(\"px\");\n"
                "width->setClearButtonAccessibleName(\"Clear canvas width\");\n"
                "width->setClearButtonFocusPolicy(Qt::StrongFocus);\n\n"
                "auto* name = new LineEdit(this);\n"
                "name->setAccessibleName(\"Export name\");\n"
                "name->setText(\"gallery-preview-v2\");\n"
                "name->setClearButtonEnabled(false);\n"
                "auto* reset = new Button(\"Reset\");\n"
                "reset->setFluentStyle(Button::Subtle);\n"
                "reset->setFluentSize(Button::Small);\n"
                "reset->setFontRole(Typography::FontRole::Caption);\n"
                "auto actionFont = reset->font();\n"
                "actionFont.setStyleName(QString());\n"
                "actionFont.setWeight(QFont::DemiBold);\n"
                "reset->setFont(actionFont);\n"
                "reset->setTextColorRole(Button::TextColorRole::Accent);\n"
                "reset->setFixedSize(Spacing::XXLarge, Spacing::ControlHeight::Small);\n"
                "reset->setFocusVisual(true);\n"
                "reset->setAccessibleName(\"Reset export name\");\n"
                "name->setTrailingWidget(reset, WidgetOwnership::Owned);\n"
                "connect(reset, &Button::clicked, name, [name] {\n"
                "    name->setText(\"gallery-preview\");\n"
                "});"),
            [](QWidget* parent) {
                auto* surface = new InputSampleColumns(parent);
                auto* widthColumn = surface->addColumn();
                auto* nameColumn = surface->addColumn();
                auto* width = new LineEdit(widthColumn);
                width->setObjectName(QStringLiteral("galleryTrailingWidth"));
                width->setAccessibleName(QStringLiteral("Canvas width"));
                width->setText(QStringLiteral("1280"));
                width->setTrailingText(QStringLiteral("px"));
                width->setClearButtonAccessibleName(QStringLiteral("Clear canvas width"));
                width->setClearButtonFocusPolicy(Qt::StrongFocus);
                auto* name = new LineEdit(nameColumn);
                name->setObjectName(QStringLiteral("galleryTrailingName"));
                name->setAccessibleName(QStringLiteral("Export name"));
                name->setText(QStringLiteral("gallery-preview-v2"));
                name->setClearButtonEnabled(false);
                auto* reset = new Button(QStringLiteral("Reset"));
                reset->setObjectName(QStringLiteral("galleryTrailingReset"));
                reset->setFluentStyle(Button::Subtle);
                reset->setFluentSize(Button::Small);
                reset->setFontRole(Typography::FontRole::Caption);
                auto actionFont = reset->font();
                actionFont.setStyleName(QString());
                actionFont.setWeight(QFont::DemiBold);
                reset->setFont(actionFont);
                reset->setTextColorRole(Button::TextColorRole::Accent);
                reset->setFixedSize(::Spacing::XXLarge, ::Spacing::ControlHeight::Small);
                reset->setFocusVisual(true);
                reset->setAccessibleName(QStringLiteral("Reset export name"));
                name->setTrailingWidget(reset, WidgetOwnership::Owned);
                QObject::connect(reset, &Button::clicked, name, [name] {
                    name->setText(QStringLiteral("gallery-preview"));
                });
                for (auto* field : {width, name}) {
                    field->setMaximumWidth(370);
                    field->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
                }
                for (auto* field : {width, name}) {
                    auto* label = new Label(field->accessibleName(), field->parentWidget());
                    label->setMinimumHeight(Typography::LineHeight::Body);
                    label->setBuddy(field);
                    field->parentWidget()->layout()->addWidget(label);
                    field->parentWidget()->layout()->addWidget(field);
                }
                return surface;
            },
            true),
        makeSample(QStringLiteral("line-edit-clear"), QStringLiteral("Input with clear button"),
            QStringLiteral("The clear button appears when text is present and text changes are easy to observe."),
            QStringLiteral(
                "auto* lineEdit = new LineEdit(this);\n"
                "lineEdit->setPlaceholderText(\"Enter your name\");\n"
                "lineEdit->setClearButtonEnabled(true);\n"
                "\n"
                "connect(lineEdit, &QLineEdit::textChanged,\n"
                "        statusLabel, [statusLabel](const QString& text) {\n"
                "            statusLabel->setText(QStringLiteral(\"Text length: %1\").arg(text.size()));\n"
                "        });"),
            [](QWidget* parent) {
                auto* surface = textFieldSurface(parent);
                auto* layout = static_cast<QVBoxLayout*>(surface->layout());

                auto* lineEdit = new LineEdit(surface);
                lineEdit->setPlaceholderText(QStringLiteral("Enter your name"));
                lineEdit->setClearButtonEnabled(true);
                lineEdit->setFixedWidth(300);

                auto* status = makeStatusLabel(surface, QStringLiteral("Text length: 0"));
                QObject::connect(lineEdit, &QLineEdit::textChanged, status, [status](const QString& text) {
                    status->setText(QStringLiteral("Text length: %1").arg(text.size()));
                });

                layout->addWidget(lineEdit);
                layout->addWidget(status);
                return surface;
            }),
        makeSample(QStringLiteral("line-edit-editing-commands"), QStringLiteral("Window-scoped editing commands"),
            QStringLiteral("One Edit menu follows focus between the single-line LineEdit and multi-line TextEdit. "
                           "TextEdit keeps its default height animation as you add or remove lines."),
            QStringLiteral(
                "using Command = EditingCommandRouter::Command;\n"
                "\n"
                "auto* router = new EditingCommandRouter(this, this);\n"
                "auto* menuBar = new FluentMenuBar(this);\n"
                "menuBar->setBackgroundVisible(false);\n"
                "menuBar->setFixedWidth(360);\n"
                "\n"
                "auto* editMenu = new FluentMenu(\"Edit\", menuBar);\n"
                "editMenu->addAction(router->action(Command::Undo));\n"
                "editMenu->addAction(router->action(Command::Redo));\n"
                "editMenu->addSeparator();\n"
                "editMenu->addAction(router->action(Command::Cut));\n"
                "editMenu->addAction(router->action(Command::Copy));\n"
                "editMenu->addAction(router->action(Command::Paste));\n"
                "editMenu->addAction(router->action(Command::Delete));\n"
                "editMenu->addSeparator();\n"
                "editMenu->addAction(router->action(Command::SelectAll));\n"
                "menuBar->addMenu(editMenu);\n"
                "\n"
                "auto* lineEdit = new LineEdit(this);\n"
                "lineEdit->setAccessibleName(\"Single line\");\n"
                "lineEdit->setText(\"Edit this line\");\n"
                "lineEdit->setFixedWidth(360);\n"
                "auto* lineLabel = new Label(\"LineEdit — single line\", this);\n"
                "lineLabel->setBuddy(lineEdit);\n"
                "\n"
                "auto* textEdit = new TextEdit(this);\n"
                "textEdit->setAccessibleName(\"Multiple lines\");\n"
                "textEdit->setPlainText(\"The same actions follow this editor.\");\n"
                "textEdit->setFixedWidth(360);\n"
                "auto* textLabel = new Label(\"TextEdit — multiple lines\", this);\n"
                "textLabel->setBuddy(textEdit);\n"
                "\n"
                "auto* statusLabel = new Label(\"No editing target\", this);\n"
                "connect(router, &EditingCommandRouter::activeTargetChanged,\n"
                "        statusLabel, [statusLabel](bool active) {\n"
                "            statusLabel->setText(active\n"
                "                ? \"Editing target active\"\n"
                "                : \"No editing target\");\n"
                "        });"),
            [](QWidget* parent) {
                using Command = EditingCommandRouter::Command;

                auto* surface = textFieldSurface(parent);
                auto* layout = static_cast<QVBoxLayout*>(surface->layout());
                auto* router = galleryWindowEditingCommandRouter(surface);

                auto* menuBar = new FluentMenuBar(surface);
                menuBar->setBackgroundVisible(false);
                menuBar->setFixedWidth(360);

                auto* editMenu = new FluentMenu(QStringLiteral("Edit"), menuBar);
                editMenu->addAction(router->action(Command::Undo));
                editMenu->addAction(router->action(Command::Redo));
                editMenu->addSeparator();
                editMenu->addAction(router->action(Command::Cut));
                editMenu->addAction(router->action(Command::Copy));
                editMenu->addAction(router->action(Command::Paste));
                editMenu->addAction(router->action(Command::Delete));
                editMenu->addSeparator();
                editMenu->addAction(router->action(Command::SelectAll));
                menuBar->addMenu(editMenu);

                auto* lineEdit = new LineEdit(surface);
                lineEdit->setAccessibleName(QStringLiteral("Single line"));
                lineEdit->setText(QStringLiteral("Edit this line"));
                lineEdit->setFixedWidth(360);
                auto* lineLabel = new Label(QStringLiteral("LineEdit — single line"), surface);
                lineLabel->setBuddy(lineEdit);

                auto* textEdit = new TextEdit(surface);
                textEdit->setAccessibleName(QStringLiteral("Multiple lines"));
                textEdit->setPlainText(QStringLiteral("The same actions follow this editor."));
                textEdit->setFixedWidth(360);
                auto* textLabel = new Label(QStringLiteral("TextEdit — multiple lines"), surface);
                textLabel->setBuddy(textEdit);

                auto* status = makeStatusLabel(surface, QStringLiteral("No editing target"));
                QObject::connect(router, &EditingCommandRouter::activeTargetChanged, status, [status](bool active) {
                    status->setText(
                        active ? QStringLiteral("Editing target active") : QStringLiteral("No editing target"));
                });

                layout->addWidget(menuBar);
                layout->addWidget(lineLabel);
                layout->addWidget(lineEdit);
                layout->addWidget(textLabel);
                layout->addWidget(textEdit);
                layout->addWidget(status);
                return surface;
            }),
        makeSample(QStringLiteral("line-edit-validator"), QStringLiteral("Validated numeric input"),
            QStringLiteral("LineEdit can host a Qt validator while keeping Fluent visuals and clear-button behavior."),
            QStringLiteral(
                "auto* lineEdit = new LineEdit(this);\n"
                "lineEdit->setPlaceholderText(\"0-100\");\n"
                "lineEdit->setValidator(new QIntValidator(0, 100, lineEdit));\n"
                "lineEdit->setText(\"42\");\n"
                "\n"
                "connect(lineEdit, &QLineEdit::textChanged,\n"
                "        statusLabel, [lineEdit, statusLabel] {\n"
                "            statusLabel->setText(lineEdit->hasAcceptableInput()\n"
                "                ? \"Acceptable input\" : \"Out of range\");\n"
                "        });"),
            [](QWidget* parent) {
                auto* surface = textFieldSurface(parent);
                auto* layout = static_cast<QVBoxLayout*>(surface->layout());

                auto* lineEdit = new LineEdit(surface);
                lineEdit->setPlaceholderText(QStringLiteral("0-100"));
                lineEdit->setValidator(new QIntValidator(0, 100, lineEdit));
                lineEdit->setText(QStringLiteral("42"));
                lineEdit->setFixedWidth(220);

                auto* status = makeStatusLabel(surface, QStringLiteral("Acceptable input"));
                QObject::connect(lineEdit, &QLineEdit::textChanged, status, [lineEdit, status] {
                    status->setText(lineEdit->hasAcceptableInput()
                            ? QStringLiteral("Acceptable input")
                            : QStringLiteral("Out of range"));
                });

                layout->addWidget(lineEdit);
                layout->addWidget(status);
                return surface;
            }),
        makeSample(QStringLiteral("line-edit-frame-metrics"), QStringLiteral("Frame and content metrics"),
            QStringLiteral("Margins, border widths, and frame visibility can be tuned independently."),
            QStringLiteral(
                "auto* emphasizedEdit = new LineEdit(this);\n"
                "emphasizedEdit->setText(\"Border thickness demo\");\n"
                "emphasizedEdit->setContentMargins(QMargins(10, 4, 10, 4));\n"
                "emphasizedEdit->setFocusedBorderWidth(3);\n"
                "emphasizedEdit->setUnfocusedBorderWidth(2);\n"
                "\n"
                "auto* inlineEdit = new LineEdit(this);\n"
                "inlineEdit->setText(\"Frameless inline field\");\n"
                "inlineEdit->setFrameVisible(false);\n"
                "inlineEdit->setClearButtonOffset(QPoint(12, 0));"),
            [](QWidget* parent) {
                auto* surface = textFieldSurface(parent, 10);
                auto* layout = static_cast<QVBoxLayout*>(surface->layout());

                auto* emphasizedEdit = new LineEdit(surface);
                emphasizedEdit->setText(QStringLiteral("Border thickness demo"));
                emphasizedEdit->setContentMargins(QMargins(10, 4, 10, 4));
                emphasizedEdit->setFocusedBorderWidth(3);
                emphasizedEdit->setUnfocusedBorderWidth(2);
                emphasizedEdit->setFixedWidth(300);

                auto* inlineEdit = new LineEdit(surface);
                inlineEdit->setText(QStringLiteral("Frameless inline field"));
                inlineEdit->setFrameVisible(false);
                inlineEdit->setClearButtonOffset(QPoint(12, 0));
                inlineEdit->setFixedWidth(300);

                addLabeledWidget(surface, layout, QStringLiteral("Emphasized"), emphasizedEdit);
                addLabeledWidget(surface, layout, QStringLiteral("Frameless"), inlineEdit);
                return surface;
            })};
}

QVector<GallerySample> numberBoxSamples()
{
    return {
        makeSample(QStringLiteral("number-box-scrubbing"), QStringLiteral("Drag to adjust a value"),
            QStringLiteral(
                "Drag the handle for a live preview. Shift makes fine changes; Escape restores the starting value."),
            QStringLiteral(
                "auto* number = new NumberBox(this);\n"
                "number->setObjectName(\"scrubNumber\");\n"
                "number->setAccessibleName(\"Rotation angle\");\n"
                "number->setHeader(\"Rotation angle\");\n"
                "number->setRange(-180, 180);\n"
                "number->setValue(30);\n"
                "number->setScrubbingEnabled(true);\n"
                "number->setScrubSensitivity(0.5);\n"
                "number->setDisplayPrecision(1);\n"
                "number->setFixedWidth(260);"),
            [](QWidget* parent) {
                auto* number = new NumberBox(parent);
                number->setObjectName(QStringLiteral("scrubNumber"));
                number->setAccessibleName(QStringLiteral("Rotation angle"));
                number->setHeader(QStringLiteral("Rotation angle"));
                number->setRange(-180, 180);
                number->setValue(30);
                number->setScrubbingEnabled(true);
                number->setScrubSensitivity(0.5);
                number->setDisplayPrecision(1);
                number->setFixedWidth(260);
                return number;
            }),
        makeSample(QStringLiteral("number-box-expression"), QStringLiteral("Expression input"),
            QStringLiteral("Typed arithmetic can be evaluated on commit when expression support is enabled."),
            QStringLiteral(
                "auto* numberBox = new NumberBox(this);\n"
                "numberBox->setHeader(\"Equation\");\n"
                "numberBox->setPlaceholderText(\"1 + 2^2\");\n"
                "numberBox->setAcceptsExpression(true);\n"
                "\n"
                "connect(numberBox, &NumberBox::valueChanged,\n"
                "        statusLabel, [statusLabel](double value) {\n"
                "            statusLabel->setText(numberValueText(value));\n"
                "        });"),
            [](QWidget* parent) {
                auto* surface = textFieldSurface(parent);
                auto* layout = static_cast<QVBoxLayout*>(surface->layout());

                auto* numberBox = new NumberBox(surface);
                numberBox->setHeader(QStringLiteral("Equation"));
                numberBox->setPlaceholderText(QStringLiteral("1 + 2^2"));
                numberBox->setAcceptsExpression(true);
                numberBox->setFixedWidth(260);

                auto* status = makeStatusLabel(surface, QStringLiteral("Value: NaN"));
                QObject::connect(numberBox, &NumberBox::valueChanged, status, [status](double value) {
                    status->setText(numberValueText(value));
                });

                layout->addWidget(numberBox);
                layout->addWidget(status);
                return surface;
            }),
        makeSample(QStringLiteral("number-box-spin-placement"), QStringLiteral("Quantity and precision"),
            QStringLiteral("Adjust a required quantity or precision, or leave the discount empty."),
            QStringLiteral(
                "auto* quantity = new NumberBox(this);\n"
                "quantity->setHeader(\"Purchase quantity\");\n"
                "quantity->setRange(1, 99);\n"
                "quantity->setEmptyAllowed(false);\n"
                "quantity->setValue(3);\n"
                "quantity->setSpinButtonPlacementMode(NumberBox::SpinButtonPlacementMode::Split);\n"
                "\n"
                "auto* precision = new NumberBox(this);\n"
                "precision->setHeader(\"Decimal places\");\n"
                "precision->setRange(0, 6);\n"
                "precision->setEmptyAllowed(false);\n"
                "precision->setValue(2);\n"
                "precision->setSpinButtonPlacementMode(NumberBox::SpinButtonPlacementMode::Compact);\n"
                "\n"
                "auto* discount = new NumberBox(this);\n"
                "discount->setHeader(\"Discount (optional)\");\n"
                "discount->setRange(0, 100);\n"
                "discount->setTrailingText(\"%\");\n"
                "discount->setSpinButtonPlacementMode(NumberBox::SpinButtonPlacementMode::Inline);"),
            [](QWidget* parent) {
                auto* surface = new QWidget(parent);
                auto* form = new QFormLayout(surface);
                form->setContentsMargins(0, 0, 0, 0);
                form->setRowWrapPolicy(QFormLayout::WrapLongRows);
                form->setFormAlignment(Qt::AlignLeading | Qt::AlignTop);
                form->setSpacing(::Spacing::Medium);
                using Placement = NumberBox::SpinButtonPlacementMode;
                auto field = [surface](const QString& label, Placement mode, int minimum, int maximum) {
                    auto* box = new NumberBox(surface);
                    box->setHeader(label);
                    box->setRange(minimum, maximum);
                    box->setSpinButtonPlacementMode(mode);
                    box->setFixedWidth(168);
                    return box;
                };
                auto* quantity = field(QStringLiteral("Purchase quantity"), Placement::Split, 1, 99);
                quantity->setEmptyAllowed(false);
                quantity->setValue(3);

                auto* precision = field(QStringLiteral("Decimal places"), Placement::Compact, 0, 6);
                precision->setEmptyAllowed(false);
                precision->setValue(2);
                form->addRow(quantity, precision);

                auto* discount = field(QStringLiteral("Discount (optional)"), Placement::Inline, 0, 100);
                discount->setTrailingText(QStringLiteral("%"));
                form->addRow(discount);
                return surface;
            }),
        makeSample(QStringLiteral("number-box-formatting"), QStringLiteral("Precision and format step"),
            QStringLiteral("Formatting can round committed values to a fixed step and display precision."),
            QStringLiteral(
                "auto* numberBox = new NumberBox(this);\n"
                "numberBox->setHeader(\"Amount\");\n"
                "numberBox->setDisplayPrecision(2);\n"
                "numberBox->setFormatStep(0.25);\n"
                "numberBox->setValue(1.13);\n"
                "\n"
                "connect(numberBox, &NumberBox::valueChanged,\n"
                "        statusLabel, [statusLabel](double value) {\n"
                "            statusLabel->setText(QStringLiteral(\"Rounded: %1\")\n"
                "                .arg(value, 0, 'f', 2));\n"
                "        });"),
            [](QWidget* parent) {
                auto* surface = textFieldSurface(parent);
                auto* layout = static_cast<QVBoxLayout*>(surface->layout());

                auto* numberBox = new NumberBox(surface);
                numberBox->setHeader(QStringLiteral("Amount"));
                numberBox->setDisplayPrecision(2);
                numberBox->setFormatStep(0.25);
                numberBox->setValue(1.13);
                numberBox->setFixedWidth(240);

                auto* status = makeStatusLabel(surface,
                    QStringLiteral("Rounded: %1").arg(numberBox->value(), 0, 'f', 2));
                QObject::connect(numberBox, &NumberBox::valueChanged, status, [status](double value) {
                    status->setText(QStringLiteral("Rounded: %1").arg(value, 0, 'f', 2));
                });

                layout->addWidget(numberBox);
                layout->addWidget(status);
                return surface;
            })};
}

QVector<GallerySample> passwordBoxSamples()
{
    return {
        makeSample(QStringLiteral("password-box-basic"), QStringLiteral("Password value"),
            QStringLiteral("setPassword() updates the underlying editor text; passwordChanged reports changes."),
            QStringLiteral(
                "auto* passwordBox = new PasswordBox(this);\n"
                "passwordBox->setPassword(\"Fluent123\");\n"
                "\n"
                "connect(passwordBox, &PasswordBox::passwordChanged,\n"
                "        statusLabel, [statusLabel](const QString& password) {\n"
                "            statusLabel->setText(QStringLiteral(\"Length: %1\").arg(password.size()));\n"
                "        });"),
            [](QWidget* parent) {
                auto* surface = textFieldSurface(parent);
                auto* layout = static_cast<QVBoxLayout*>(surface->layout());

                auto* passwordBox = new PasswordBox(surface);
                passwordBox->setPassword(QStringLiteral("Fluent123"));
                passwordBox->setFixedWidth(300);

                auto* status = makeStatusLabel(surface, QStringLiteral("Length: 9"));
                QObject::connect(passwordBox, &PasswordBox::passwordChanged, status, [status](const QString& password) {
                    status->setText(QStringLiteral("Length: %1").arg(password.size()));
                });

                layout->addWidget(passwordBox);
                layout->addWidget(status);
                return surface;
            }),
        makeSample(QStringLiteral("password-box-header-placeholder"), QStringLiteral("Header and placeholder"),
            QStringLiteral("A header labels the credential field while placeholder text explains the expected input."),
            QStringLiteral(
                "auto* passwordBox = new PasswordBox(this);\n"
                "passwordBox->setHeader(\"Password\");\n"
                "passwordBox->setPlaceholderText(\"Enter your password\");"),
            [](QWidget* parent) {
                auto* passwordBox = new PasswordBox(parent);
                passwordBox->setHeader(QStringLiteral("Password"));
                passwordBox->setPlaceholderText(QStringLiteral("Enter your password"));
                passwordBox->setFixedWidth(300);
                return passwordBox;
            }),
        makeSample(QStringLiteral("password-box-reveal-modes"), QStringLiteral("Reveal modes"),
            QStringLiteral("Peek, hidden, and visible modes control whether the reveal button is available."),
            QStringLiteral(
                "auto* peekBox = new PasswordBox(this);\n"
                "peekBox->setPassword(\"Peek mode\");\n"
                "peekBox->setPasswordRevealMode(PasswordBox::PasswordRevealMode::Peek);\n"
                "\n"
                "auto* hiddenBox = new PasswordBox(this);\n"
                "hiddenBox->setPassword(\"Hidden mode\");\n"
                "hiddenBox->setPasswordRevealMode(PasswordBox::PasswordRevealMode::Hidden);\n"
                "\n"
                "auto* visibleBox = new PasswordBox(this);\n"
                "visibleBox->setPassword(\"Visible mode\");\n"
                "visibleBox->setPasswordRevealMode(PasswordBox::PasswordRevealMode::Visible);"),
            [](QWidget* parent) {
                auto* surface = textFieldSurface(parent, 10);
                auto* layout = static_cast<QVBoxLayout*>(surface->layout());

                auto createBox = [surface](const QString& password, PasswordBox::PasswordRevealMode mode) {
                    auto* box = new PasswordBox(surface);
                    box->setPassword(password);
                    box->setPasswordRevealMode(mode);
                    box->setFixedWidth(280);
                    return box;
                };

                addLabeledWidget(surface, layout, QStringLiteral("Peek"),
                    createBox(QStringLiteral("Peek mode"), PasswordBox::PasswordRevealMode::Peek));
                addLabeledWidget(surface, layout, QStringLiteral("Hidden"),
                    createBox(QStringLiteral("Hidden mode"), PasswordBox::PasswordRevealMode::Hidden));
                addLabeledWidget(surface, layout, QStringLiteral("Visible"),
                    createBox(QStringLiteral("Visible mode"), PasswordBox::PasswordRevealMode::Visible));
                return surface;
            })};
}

QVector<GallerySample> textEditSamples()
{
    QVector<GallerySample> samples{
        makeSample(QStringLiteral("text-edit-visible-lines"), QStringLiteral("Auto height from visible lines"),
            QStringLiteral("TextEdit grows between min and max visible lines before scrolling is needed."),
            QStringLiteral(
                "auto* textEdit = new TextEdit(this);\n"
                "textEdit->setAccessibleName(\"Notes\");\n"
                "textEdit->setPlaceholderText(\"Type your notes here\");\n"
                "textEdit->setMinVisibleLines(2);\n"
                "textEdit->setMaxVisibleLines(4);\n"
                "textEdit->setPlainText(\"First line\\nSecond line\");\n"
                "\n"
                "connect(textEdit, &TextEdit::textChanged,\n"
                "        statusLabel, [textEdit, statusLabel] {\n"
                "            statusLabel->setText(lineCountText(textEdit));\n"
                "        });"),
            [](QWidget* parent) {
                auto* surface = textFieldSurface(parent);
                auto* layout = static_cast<QVBoxLayout*>(surface->layout());

                auto* textEdit = new TextEdit(surface);
                textEdit->setAccessibleName(QStringLiteral("Notes"));
                textEdit->setPlaceholderText(QStringLiteral("Type your notes here"));
                textEdit->setMinVisibleLines(2);
                textEdit->setMaxVisibleLines(4);
                textEdit->setPlainText(QStringLiteral("First line\nSecond line"));
                textEdit->setFixedWidth(360);

                auto* status = makeStatusLabel(surface, lineCountText(textEdit));
                QObject::connect(textEdit, &TextEdit::textChanged, status, [textEdit, status] {
                    status->setText(lineCountText(textEdit));
                });

                layout->addWidget(textEdit);
                layout->addWidget(status);
                return surface;
            }),
        makeSample(QStringLiteral("text-edit-scrollable-content"), QStringLiteral("Scrollable multi-line content"),
            QStringLiteral(
                "When text exceeds the maximum visible line count, the Fluent vertical scrollbar takes over."),
            QStringLiteral(
                "auto* textEdit = new TextEdit(this);\n"
                "textEdit->setAccessibleName(\"Scrollable notes\");\n"
                "textEdit->setMinVisibleLines(3);\n"
                "textEdit->setMaxVisibleLines(3);\n"
                "textEdit->setLineHeight(28);\n"
                "textEdit->setPlainText(\"Alpha\\nBeta\\nGamma\\nDelta\\nEpsilon\\nZeta\");"),
            [](QWidget* parent) {
                auto* textEdit = new TextEdit(parent);
                textEdit->setAccessibleName(QStringLiteral("Scrollable notes"));
                textEdit->setMinVisibleLines(3);
                textEdit->setMaxVisibleLines(3);
                textEdit->setLineHeight(28);
                textEdit->setPlainText(QStringLiteral("Alpha\nBeta\nGamma\nDelta\nEpsilon\nZeta"));
                textEdit->setFixedWidth(360);
                return textEdit;
            }),
        makeSample(QStringLiteral("text-edit-log-append"), QStringLiteral("Append plain-text logs"),
            QStringLiteral(
                "Append records to a read-only log. New records follow the bottom while earlier records stay in view when you scroll up."),
            QStringLiteral(
                "auto* log = new TextEdit(this);\n"
                "log->setAccessibleName(\"Activity log\");\n"
                "log->setReadOnly(true);\n"
                "log->setMinVisibleLines(3);\n"
                "log->setMaxVisibleLines(3);\n"
                "log->setPlaceholderText(\"No log entries\");\n"
                "log->appendPlainText(\"INFO Connection opened\\nINFO Waiting for records\");\n"
                "auto* appendButton = new Button(\"Append entry\", this);\n"
                "auto* clearButton = new Button(\"Clear\", this);\n"
                "connect(appendButton, &Button::clicked, log, [log] {\n"
                "    log->appendPlainText(\"INFO Received: <ready>\");\n"
                "});\n"
                "connect(clearButton, &Button::clicked, log, &TextEdit::clear);"),
            [](QWidget* parent) {
                auto* surface = textFieldSurface(parent);
                auto* layout = static_cast<QVBoxLayout*>(surface->layout());
                auto* log = new TextEdit(surface);
                log->setObjectName(QStringLiteral("appendLog"));
                log->setAccessibleName(QStringLiteral("Activity log"));
                log->setReadOnly(true);
                log->setMinVisibleLines(3);
                log->setMaxVisibleLines(3);
                log->setPlaceholderText(QStringLiteral("No log entries"));
                log->setFixedWidth(360);
                log->appendPlainText(QStringLiteral("INFO Connection opened\nINFO Waiting for records"));
                layout->addWidget(log);
                auto* actions = new QHBoxLayout();
                actions->setSpacing(8);
                auto* appendButton = new Button(QStringLiteral("Append entry"), surface);
                appendButton->setObjectName(QStringLiteral("appendLogEntry"));
                auto* clearButton = new Button(QStringLiteral("Clear"), surface);
                clearButton->setObjectName(QStringLiteral("clearLog"));
                QObject::connect(appendButton, &Button::clicked, log, [log] {
                    log->appendPlainText(QStringLiteral("INFO Received: <ready>"));
                });
                QObject::connect(clearButton, &Button::clicked, log, &TextEdit::clear);
                actions->addWidget(appendButton);
                actions->addWidget(clearButton);
                actions->addStretch();
                layout->addLayout(actions);
                return surface;
            }),
        makeSample(QStringLiteral("text-edit-read-only"), QStringLiteral("Read-only text surface"),
            QStringLiteral("Read-only text keeps the Fluent frame and typography while blocking edits."),
            QStringLiteral(
                "auto* textEdit = new TextEdit(this);\n"
                "textEdit->setAccessibleName(\"Review terms\");\n"
                "textEdit->setPlainText(\"Terms reviewed and locked for approval.\");\n"
                "textEdit->setReadOnly(true);\n"
                "textEdit->setFontRole(Typography::FontRole::BodyStrong);\n"
                "textEdit->setContentMargins(QMargins(12, 6, 12, 6));"),
            [](QWidget* parent) {
                auto* textEdit = new TextEdit(parent);
                textEdit->setAccessibleName(QStringLiteral("Review terms"));
                textEdit->setPlainText(QStringLiteral("Terms reviewed and locked for approval."));
                textEdit->setReadOnly(true);
                textEdit->setFontRole(Typography::FontRole::BodyStrong);
                textEdit->setContentMargins(QMargins(12, 6, 12, 6));
                textEdit->setFixedWidth(360);
                return textEdit;
            })};
    QFile source(QStringLiteral(":/app/samples/CaretCompletionSample.h"));
    source.open(QIODevice::ReadOnly);
    auto completion = makeSample(
        QStringLiteral("text-edit-caret-completion"), QStringLiteral("Mention people while you write"),
        QStringLiteral("Type @ to find a member. Suggestions follow the caret while the editor keeps focus."),
        QString::fromUtf8(source.readAll()), [](QWidget* parent) { return new CaretCompletionSample(parent); }, true);
    completion.usageSnippet = QStringLiteral(
        "connect(editor, &TextEdit::cursorRectChanged, this, updatePopupPosition);\n"
        "const QRect caret = editor->cursorRect();\n"
        "popup->setPosition(editor, caret.bottomLeft() + QPoint(0, 8));\n"
        "// Full example includes matching, window containment, keyboard navigation, and insertion.");
    completion.sourceFiles = {{QStringLiteral("CaretCompletionSample.h"), QStringLiteral("cpp"), completion.codeSnippet,
        completion.usageSnippet}};
    samples.append(completion);
    return samples;
}

QVector<GallerySample> codeBlockSamples()
{
    return {
        makeSample(
            QStringLiteral("code-block-basic"), QStringLiteral("Read and copy code"),
            QStringLiteral("Select a passage to copy, or use the header to copy everything and fold the block."),
            QStringLiteral(
                "auto* code = new CodeBlock(this);\n"
                "code->setLanguage(\"cpp\");\n"
                "code->setCode(\"// A small FluentQt window\\n\"\n"
                "              \"auto* button = new Button(\\\"Continue\\\");\\n\"\n"
                "              \"button->setFluentStyle(Button::Accent);\");"),
            [](QWidget* parent) -> QWidget* {
                auto* code = new CodeBlock(parent);
                code->setObjectName(QStringLiteral("sampleCodeBlock"));
                code->setLanguage(QStringLiteral("cpp"));
                code->setCode(QStringLiteral(
                    "// A small FluentQt window\n"
                    "auto* button = new Button(\"Continue\");\n"
                    "button->setFluentStyle(Button::Accent);"));
                return code;
            },
            true),
        makeSample(
            QStringLiteral("code-block-scrolling"), QStringLiteral("Long code in a small space"),
            QStringLiteral(
                "Six visible lines keep the page compact. Turn wrapping off to scroll long lines horizontally."),
            QStringLiteral(
                "auto* code = new CodeBlock(this);\n"
                "code->setLanguage(\"python\");\n"
                "QString source = \"# Project destinations\\nprojects = [\\n\";\n"
                "for (int i = 1; i <= 16; ++i)\n"
                "    source += QString(\"    {\\\"name\\\": \\\"Project %1\\\", \\\"path\\\": \\\"workspace/design/components/project-%1\\\"},\\n\").arg(i);\n"
                "code->setCode(source + \"]\");\n"
                "code->setMaxVisibleLines(6);\n"
                "auto* wrap = new ToggleSwitch(this);\n"
                "wrap->setOnContent(\"Wrap long lines\");\n"
                "wrap->setOffContent(\"Wrap long lines\");\n"
                "wrap->setAccessibleName(\"Wrap long lines\");\n"
                "wrap->setIsOn(true);\n"
                "connect(wrap, &ToggleSwitch::toggled, code, &CodeBlock::setWordWrap);"),
            [](QWidget* parent) -> QWidget* {
                auto* root = new QWidget(parent);
                auto* layout = new QVBoxLayout(root);
                layout->setContentsMargins(0, 0, 0, 0);
                layout->setSpacing(12);
                layout->setAlignment(Qt::AlignTop);
                auto* code = new CodeBlock(root);
                code->setObjectName(QStringLiteral("sampleCodeBlock"));
                code->setLanguage(QStringLiteral("python"));
                QString source = QStringLiteral("# Project destinations\nprojects = [\n");
                for (int i = 1; i <= 16; ++i)
                    source += QStringLiteral(
                        "    {\"name\": \"Project %1\", \"path\": \"workspace/design/components/project-%1\"},\n")
                                  .arg(i);
                code->setCode(source + QStringLiteral("]"));
                code->setMaxVisibleLines(6);
                auto* wrap = new basicinput::ToggleSwitch(root);
                wrap->setOnContent(QStringLiteral("Wrap long lines"));
                wrap->setOffContent(QStringLiteral("Wrap long lines"));
                wrap->setAccessibleName(QStringLiteral("Wrap long lines"));
                wrap->setObjectName(QStringLiteral("codeBlockWrap"));
                wrap->setIsOn(true);
                QObject::connect(wrap, &basicinput::ToggleSwitch::toggled, code, &CodeBlock::setWordWrap);
                layout->addWidget(wrap);
                layout->addWidget(code);
                return root;
            },
            true),
        makeSample(
            QStringLiteral("code-block-diff"), QStringLiteral("Read a unified diff"),
            QStringLiteral("Use diff or patch to highlight changes. Copying keeps the + and - prefixes."),
            QStringLiteral(
                "auto* code = new CodeBlock(this);\n"
                "code->setLanguage(\"diff\");\n"
                "code->setCode(\"--- a/settings.ini\\n\"\n"
                "              \"+++ b/settings.ini\\n\"\n"
                "              \"@@ -1,2 +1,2 @@\\n\"\n"
                "              \" [network]\\n\"\n"
                "              \"-timeout = 30\\n\"\n"
                "              \"+timeout = 60\");"),
            [](QWidget* parent) -> QWidget* {
                auto* code = new CodeBlock(parent);
                code->setObjectName(QStringLiteral("sampleCodeBlock"));
                code->setLanguage(QStringLiteral("diff"));
                code->setCode(QStringLiteral(
                    "--- a/settings.ini\n"
                    "+++ b/settings.ini\n"
                    "@@ -1,2 +1,2 @@\n"
                    " [network]\n"
                    "-timeout = 30\n"
                    "+timeout = 60"));
                return code;
            },
            true)};
}

QVector<GallerySample> diffViewSamples()
{
    auto basic = makeSample(
        QStringLiteral("diff-view-basic"), QStringLiteral("Side-by-side and unified diff"),
        QStringLiteral("Inspect syntax-highlighted line changes, word diffs, and jump cleanly between hunks."),
        QStringLiteral(
            "auto* diff = new DiffView(this);\n"
            "diff->setOriginalTitle(\"v1/Server.cpp\");\n"
            "diff->setModifiedTitle(\"v2/Server.cpp\");\n"
            "diff->setLanguage(\"cpp\");\n"
            "diff->setOriginalText(\n"
            "    \"struct ServerConfig {\\n\"\n"
            "    \"    int timeoutSeconds = 30;\\n\"\n"
            "    \"    bool autoReconnect = false;\\n\"\n"
            "    \"};\\n\"\n"
            "    \"void startServer() { listen(8080); }\");\n"
            "diff->setModifiedText(\n"
            "    \"struct ServerConfig {\\n\"\n"
            "    \"    int timeoutSeconds = 120;\\n\"\n"
            "    \"    bool autoReconnect = true;\\n\"\n"
            "    \"    int maxConnections = 64;\\n\"\n"
            "    \"};\\n\"\n"
            "    \"void startServer() { listen(8443); }\");"),
        [](QWidget* parent) -> QWidget* {
            auto* diff = new textfields::DiffView(parent);
            diff->setObjectName(QStringLiteral("sampleDiffView"));
            diff->setFixedSize(760, 210);
            diff->setOriginalTitle(QStringLiteral("v1/Server.cpp"));
            diff->setModifiedTitle(QStringLiteral("v2/Server.cpp"));
            diff->setLanguage(QStringLiteral("cpp"));
            diff->setOriginalText(QStringLiteral(
                "struct ServerConfig {\n"
                "    int timeoutSeconds = 30;\n"
                "    bool autoReconnect = false;\n"
                "};\n"
                "void startServer() { listen(8080); }"));
            diff->setModifiedText(QStringLiteral(
                "struct ServerConfig {\n"
                "    int timeoutSeconds = 120;\n"
                "    bool autoReconnect = true;\n"
                "    int maxConnections = 64;\n"
                "};\n"
                "void startServer() { listen(8443); }"));
            return diff;
        },
        true);
    QFile source(QStringLiteral(":/app/samples/DiffReviewSample.h"));
    source.open(QIODevice::ReadOnly);
    auto review = makeSample(
        QStringLiteral("diff-view-review"), QStringLiteral("Review individual changes"),
        QStringLiteral(
            "Navigate with the arrows or F7. Accept, reject or mark each change. "
            "Edit its note and copy just that change. Decisions stay in memory."),
        QString::fromUtf8(source.readAll()), [](QWidget* parent) { return new DiffReviewSample(parent); }, true);
    review.usageSnippet = QStringLiteral(R"(using fluent::textfields::DiffView;
diff->setLineAnnotation(4, "TLS required");
connect(diff, &DiffView::hunkDecisionRequested, this, [diff](int index, bool accepted) {
    diff->setHunkReviewState(index,
        accepted ? DiffView::ReviewState::Accepted : DiffView::ReviewState::Rejected);
});
diff->requestHunkDecision(diff->currentHunkIndex(), true);
diff->copyHunk(diff->currentHunkIndex());)");
    review.sourceFiles = {
        {QStringLiteral("DiffReviewSample.h"), QStringLiteral("cpp"), review.codeSnippet, review.usageSnippet}};
    return {basic, review};
}

QVector<GallerySample> markdownViewSamples()
{
    auto basic = makeSample(
        QStringLiteral("markdown-view-basic"), QStringLiteral("Streaming AI Markdown"),
        QStringLiteral(
            "Render headings, quotes, task checklists, tables, and live streaming code fences with native "
            "Fluent controls."),
        QStringLiteral(
            "auto* markdown = new MarkdownView(this);\n"
            "markdown->setStreaming(true);\n"
            "markdown->setMarkdown(\n"
            "    \"## Release Notes\\n\\n\"\n"
            "    \"> **Tip:** Choose Append chunk to add a paragraph.\\n\\n\"\n"
            "    \"- [x] Check the accent color\\n\"\n"
            "    \"- [ ] Review the Markdown preview\\n\\n\"\n"
            "    \"| Target | Status |\\n\"\n"
            "    \"| :--- | ---: |\\n\"\n"
            "    \"| FluentQt | Ready |\\n\\n\"\n"
            "    \"```json\\n\"\n"
            "    \"{\\\"ready\\\": true}\\n\"\n"
            "    \"```\");"),
        [](QWidget* parent) -> QWidget* {
            auto* container = new QWidget(parent);
            auto* layout = new QVBoxLayout(container);
            layout->setContentsMargins(0, 0, 0, 0);
            layout->setSpacing(8);

            auto* controls = new QHBoxLayout();
            controls->setContentsMargins(0, 0, 0, 0);
            controls->setSpacing(8);
            auto* streamBtn = new Button(QStringLiteral("Append chunk"), container);
            streamBtn->setFluentStyle(Button::Accent);
            auto* finishBtn = new Button(QStringLiteral("Finish stream"), container);
            controls->addWidget(streamBtn);
            controls->addWidget(finishBtn);
            controls->addStretch(1);
            layout->addLayout(controls);

            auto* view = new textfields::MarkdownView(container);
            view->setObjectName(QStringLiteral("sampleMarkdownView"));
            view->setMaximumWidth(760);
            view->setFixedHeight(260);
            view->setCodeBlockMaxVisibleLines(5);
            view->setStreaming(true);
            view->setMarkdown(QStringLiteral(
                "## Release Notes\n\n"
                "> **Tip:** Choose Append chunk to add a paragraph.\n\n"
                "- [x] Check the accent color\n"
                "- [ ] Review the Markdown preview\n\n"
                "| Target | Status |\n"
                "| :--- | ---: |\n"
                "| FluentQt | Ready |\n\n"
                "```json\n"
                "{\"ready\": true}\n"
                "```"));
            layout->addWidget(view);

            QObject::connect(streamBtn, &Button::clicked, view, [view]() {
                view->setStreaming(true);
                view->appendMarkdownChunk(QStringLiteral("\n\n**Delta:** Synced token snapshot cleanly."));
            });
            QObject::connect(finishBtn, &Button::clicked, view, &textfields::MarkdownView::finishStreaming);
            return container;
        },
        true);
    QFile citationSource(QStringLiteral(":/app/samples/MarkdownCitationSample.h"));
    citationSource.open(QIODevice::ReadOnly | QIODevice::Text);
    auto references = makeSample(QStringLiteral("markdown-view-citations"), QStringLiteral("Inspect cited changes"),
        QStringLiteral("Activate a source number to jump to its change in the configuration."),
        QString::fromUtf8(citationSource.readAll()), createMarkdownCitation, true);
    return {basic, references};
}

QVector<GallerySample> promptComposerSamples()
{
    auto basic = makeSample(
        QStringLiteral("prompt-composer-basic"), QStringLiteral("Multimodal composer & model picker"),
        QStringLiteral("Compose prompts with removable context chips, selectable model presets, and Enter submission."),
        QStringLiteral(
            "auto* composer = new PromptComposer(\"Ask anything about this project...\", this);\n"
            "composer->setModeOptions({\"Gemini 2.5 Pro\", \"Claude 3.7\", \"Local Qwen\"});\n"
            "composer->setAttachments({\n"
            "    PromptAttachment(\"PromptComposer.cpp\", \"C++\", \"Component source\"),\n"
            "    PromptAttachment(\"ThemeColors.h\", \"Context\", \"Design tokens\"),\n"
            "});\n"
            "auto* status = new Label(this);\n"
            "connect(composer, &PromptComposer::submitted, status,\n"
            "    [composer, status](const QString& prompt, const QVector<PromptAttachment>& files) {\n"
            "        status->setText(QStringLiteral(\"Sent (%1, %2 attachments): %3\")\n"
            "            .arg(composer->currentMode()).arg(files.size()).arg(prompt.left(48)));\n"
            "    });\n"
            "connect(composer, &PromptComposer::attachRequested, composer, [composer] {\n"
            "    auto name = QStringLiteral(\"Context-%1.md\").arg(composer->attachmentCount() + 1);\n"
            "    composer->addAttachment(PromptAttachment(name, \"Note\"));\n"
            "});"),
        [](QWidget* parent) -> QWidget* {
            auto* container = new QWidget(parent);
            auto* layout = new QVBoxLayout(container);
            layout->setContentsMargins(0, 0, 0, 0);
            layout->setSpacing(8);

            auto* composer = new textfields::PromptComposer(QStringLiteral("Ask anything about this project..."),
                container);
            composer->setObjectName(QStringLiteral("samplePromptComposer"));
            composer->setMaximumWidth(740);
            composer->setModeOptions(
                {QStringLiteral("Gemini 2.5 Pro"), QStringLiteral("Claude 3.7"), QStringLiteral("Local Qwen")});
            composer->setAttachments({
                textfields::PromptAttachment(QStringLiteral("PromptComposer.cpp"), QStringLiteral("C++"),
                    QStringLiteral("Component source")),
                textfields::PromptAttachment(QStringLiteral("ThemeColors.h"), QStringLiteral("Context"),
                    QStringLiteral("Design tokens")),
            });
            layout->addWidget(composer);

            auto* status = new Label(QStringLiteral("Ready — press Enter to send or + to attach context."), container);
            status->setFluentTypography(Typography::FontRole::Caption);
            status->setTextColorRole(Label::TextColorRole::Secondary);
            layout->addWidget(status);

            QObject::connect(composer, &textfields::PromptComposer::submitted, status,
                [composer, status](const QString& prompt, const QVector<textfields::PromptAttachment>& files) {
                    status->setText(QStringLiteral("Sent (%1, %2 attachments): %3")
                            .arg(composer->currentMode())
                            .arg(files.size())
                            .arg(prompt.left(48)));
                });
            QObject::connect(composer, &textfields::PromptComposer::attachRequested, composer, [composer]() {
                const int nextIdx = composer->attachmentCount() + 1;
                composer->addAttachment(
                    textfields::PromptAttachment(QStringLiteral("Context-%1.md").arg(nextIdx), QStringLiteral("Note")));
            });
            return container;
        },
        true);

    auto streaming = makeSample(
        QStringLiteral("prompt-composer-streaming"), QStringLiteral("Generating Stop & length limits"),
        QStringLiteral(
            "Switch SubmitBehavior to Ctrl+Enter, enforce soft character limits, and toggle generating Stop mode."),
        QStringLiteral(
            "auto* composer = new PromptComposer(\"Draft a detailed specification...\", this);\n"
            "composer->setSubmitBehavior(PromptComposer::SubmitBehavior::CtrlEnterSubmits);\n"
            "composer->setMaxLength(160);\n"
            "composer->setGenerating(true);\n"
            "connect(composer, &PromptComposer::stopRequested, composer,\n"
            "    [composer]() { composer->setGenerating(false); });"),
        [](QWidget* parent) -> QWidget* {
            auto* container = new QWidget(parent);
            auto* layout = new QVBoxLayout(container);
            layout->setContentsMargins(0, 0, 0, 0);
            layout->setSpacing(8);

            auto* controls = new QHBoxLayout();
            controls->setContentsMargins(0, 0, 0, 0);
            controls->setSpacing(8);
            auto* toggleBtn = new Button(QStringLiteral("Toggle generating"), container);
            toggleBtn->setFluentStyle(Button::Accent);
            controls->addWidget(toggleBtn);
            controls->addStretch(1);
            layout->addLayout(controls);

            auto* composer = new textfields::PromptComposer(QStringLiteral("Draft a detailed specification..."),
                container);
            composer->setObjectName(QStringLiteral("samplePromptComposerStreaming"));
            composer->setMaximumWidth(740);
            composer->setSubmitBehavior(textfields::PromptComposer::SubmitBehavior::CtrlEnterSubmits);
            composer->setMaxLength(160);
            composer->setGenerating(true);
            composer->setText(QStringLiteral("Edit this draft while the response is generating, or click Stop."));
            layout->addWidget(composer);

            QObject::connect(toggleBtn, &Button::clicked, composer, [composer]() {
                composer->setGenerating(!composer->isGenerating());
            });
            QObject::connect(composer, &textfields::PromptComposer::stopRequested, composer, [composer]() {
                composer->setGenerating(false);
            });
            return container;
        },
        true);

    return {basic, streaming};
}

} // namespace

QVector<GallerySample> textFieldsSamples(const QString& routeId)
{
    if (routeId == QStringLiteral("markdown-view"))
        return markdownViewSamples();
    if (routeId == QStringLiteral("prompt-composer"))
        return promptComposerSamples();
    if (routeId == QStringLiteral("diff-view"))
        return diffViewSamples();
    if (routeId == QStringLiteral("tag-input"))
        return tagInputSamples();
    if (routeId == QStringLiteral("code-block"))
        return codeBlockSamples();
    if (routeId == QStringLiteral("auto-suggest-box"))
        return autoSuggestBoxSamples();
    if (routeId == QStringLiteral("label"))
        return labelSamples();
    if (routeId == QStringLiteral("line-edit"))
        return lineEditSamples();
    if (routeId == QStringLiteral("number-box"))
        return numberBoxSamples();
    if (routeId == QStringLiteral("password-box"))
        return passwordBoxSamples();
    if (routeId == QStringLiteral("text-edit"))
        return textEditSamples();
    return {};
}

} // namespace fluent::gallery
