#include "LayoutSamples.h"

#include <algorithm>
#include <QBoxLayout>
#include <QFile>
#include <QHBoxLayout>
#include <QSizePolicy>
#include <QVBoxLayout>

#include "components/basicinput/Button.h"
#include "components/basicinput/ComboBox.h"
#include "components/basicinput/Slider.h"
#include "components/basicinput/ToggleSwitch.h"
#include "components/foundation/FontIcon.h"
#include "components/foundation/WidgetOwnership.h"
#include "components/layout/Accordion.h"
#include "components/layout/Card.h"
#include "components/layout/Divider.h"
#include "components/layout/Expander.h"
#include "components/layout/Field.h"
#include "components/layout/SettingCard.h"
#include "components/layout/SettingGroup.h"
#include "components/textfields/Label.h"
#include "components/textfields/LineEdit.h"
#include "design/Typography.h"
#include "ChartWorkbenchSample.h"
#include "ConnectionForm.h"
#include "DataGridWorkspaceSample.h"
#include "FileBrowserSample.h"
#include "FlexLayoutSample.h"
#include "SampleBuilders.h"

namespace fluent::gallery {
namespace {

using fluent::basicinput::Button;
using fluent::basicinput::ComboBox;
using fluent::basicinput::Slider;
using fluent::basicinput::ToggleSwitch;
using fluent::layout::Accordion;
using fluent::layout::Card;
using fluent::layout::Divider;
using fluent::layout::Expander;
using fluent::layout::Field;
using fluent::layout::SettingCard;
using fluent::layout::SettingGroup;
using fluent::textfields::Label;
using fluent::textfields::LineEdit;
using samples::horizontalGroup;
using samples::makeSample;
using samples::verticalGroup;

QBoxLayout* boxLayout(QWidget* widget)
{
    return qobject_cast<QBoxLayout*>(widget ? widget->layout() : nullptr);
}

Label* sampleLabel(QWidget* parent,
    const QString& text,
    Typography::FontRole role = Typography::FontRole::Body,
    Label::TextColorRole colorRole = Label::TextColorRole::Primary)
{
    auto* label = new Label(text, parent);
    label->setFluentTypography(role);
    label->setTextColorRole(colorRole);
    label->setWordWrap(true);
    return label;
}

Card* appearanceCard(QWidget* parent,
    const QString& title,
    const QString& detail,
    Card::Appearance appearance,
    bool borderVisible = true)
{
    auto* card = new Card(parent);
    card->setAppearance(appearance);
    card->setBorderVisible(borderVisible);
    card->setFixedSize(170, 88);

    auto* layout = new QVBoxLayout(card);
    layout->setContentsMargins(16, 12, 16, 12);
    layout->setSpacing(3);
    layout->addWidget(sampleLabel(card, title, Typography::FontRole::BodyStrong));
    layout->addWidget(sampleLabel(card, detail, Typography::FontRole::Caption, Label::TextColorRole::Secondary));
    layout->addStretch(1);
    return card;
}

QWidget* expanderBody(const QString& detail)
{
    auto* body = new QWidget;
    auto* layout = new QVBoxLayout(body);
    layout->setContentsMargins(16, 12, 16, 14);
    layout->setSpacing(4);
    layout->addWidget(sampleLabel(body, QStringLiteral("Additional details"), Typography::FontRole::BodyStrong));
    layout->addWidget(sampleLabel(body, detail));
    return body;
}

Expander* accordionItem(QWidget* parent, const QString& title, const QString& detail)
{
    auto* item = new Expander(parent);
    item->setHeaderText(title);
    item->setContentWidget(expanderBody(detail), WidgetOwnership::Owned);
    return item;
}

QVector<GallerySample> cardSamples()
{
    return {
        makeSample(QStringLiteral("card-surface-appearances"), QStringLiteral("Surface appearances"),
            QStringLiteral("Choose a semantic surface token so grouped content follows the active theme."),
            QStringLiteral(
                "auto* layer = new Card(this);\n"
                "layer->setAppearance(Card::Layer);\n"
                "layer->setFixedSize(170, 88);\n"
                "auto* layerLayout = new QVBoxLayout(layer);\n"
                "layerLayout->setContentsMargins(16, 12, 16, 12);\n"
                "layerLayout->addWidget(new Label(\"Layer\", layer));\n"
                "layerLayout->addWidget(new Label(\"Default grouped surface\", layer));\n"
                "\n"
                "auto* alternate = new Card(this);\n"
                "alternate->setAppearance(Card::LayerAlt);\n"
                "alternate->setFixedSize(170, 88);\n"
                "auto* alternateLayout = new QVBoxLayout(alternate);\n"
                "alternateLayout->setContentsMargins(16, 12, 16, 12);\n"
                "alternateLayout->addWidget(new Label(\"LayerAlt\", alternate));\n"
                "alternateLayout->addWidget(new Label(\"Alternate layer tone\", alternate));\n"
                "\n"
                "auto* canvas = new Card(this);\n"
                "canvas->setAppearance(Card::Canvas);\n"
                "canvas->setFixedSize(170, 88);\n"
                "auto* canvasLayout = new QVBoxLayout(canvas);\n"
                "canvasLayout->setContentsMargins(16, 12, 16, 12);\n"
                "canvasLayout->addWidget(new Label(\"Canvas\", canvas));\n"
                "canvasLayout->addWidget(new Label(\"Matches the page canvas\", canvas));"),
            [](QWidget* parent) {
                QWidget* row = horizontalGroup(parent, 12);
                boxLayout(row)->addWidget(appearanceCard(row, QStringLiteral("Layer"),
                    QStringLiteral("Default grouped surface"), Card::Layer));
                boxLayout(row)->addWidget(appearanceCard(row, QStringLiteral("LayerAlt"),
                    QStringLiteral("Alternate layer tone"), Card::LayerAlt));
                boxLayout(row)->addWidget(appearanceCard(row, QStringLiteral("Canvas"),
                    QStringLiteral("Matches the page canvas"), Card::Canvas));
                return row;
            }),
        makeSample(QStringLiteral("card-border-visibility"), QStringLiteral("Optional border"),
            QStringLiteral("Keep the hairline for discrete cards or remove it when the "
                           "surrounding layout already defines the group."),
            QStringLiteral(
                "auto* bordered = new Card(this);\n"
                "bordered->setAppearance(Card::Layer);\n"
                "bordered->setBorderVisible(true);\n"
                "bordered->setFixedSize(170, 88);\n"
                "auto* borderedLayout = new QVBoxLayout(bordered);\n"
                "borderedLayout->addWidget(new Label(\"Bordered\", bordered));\n"
                "borderedLayout->addWidget(new Label(\"Independent surface\", bordered));\n"
                "\n"
                "auto* borderless = new Card(this);\n"
                "borderless->setAppearance(Card::Layer);\n"
                "borderless->setBorderVisible(false);\n"
                "borderless->setFixedSize(170, 88);\n"
                "auto* borderlessLayout = new QVBoxLayout(borderless);\n"
                "borderlessLayout->addWidget(new Label(\"Borderless\", borderless));\n"
                "borderlessLayout->addWidget(new Label(\"Nested composition\", borderless));"),
            [](QWidget* parent) {
                QWidget* row = horizontalGroup(parent, 12);
                boxLayout(row)->addWidget(appearanceCard(row, QStringLiteral("Bordered"),
                    QStringLiteral("Independent surface"), Card::Layer, true));
                boxLayout(row)->addWidget(appearanceCard(row, QStringLiteral("Borderless"),
                    QStringLiteral("Nested composition"), Card::Layer, false));
                return row;
            })};
}

QVector<GallerySample> dividerSamples()
{
    return {
        makeSample(QStringLiteral("divider-horizontal-insets"), QStringLiteral("Horizontal dividers and insets"),
            QStringLiteral("Insets align a separator with the text or icon content around it."),
            QStringLiteral(
                "auto* card = new Card(this);\n"
                "auto* layout = new QVBoxLayout(card);\n"
                "layout->setContentsMargins(16, 14, 16, 14);\n"
                "layout->setSpacing(10);\n"
                "\n"
                "layout->addWidget(new Label(\"Full-width separator\", card));\n"
                "layout->addWidget(new Divider(card));\n"
                "\n"
                "layout->addWidget(new Label(\"Inset separator\", card));\n"
                "auto* inset = new Divider(card);\n"
                "inset->setLeadingInset(24);\n"
                "inset->setTrailingInset(48);\n"
                "layout->addWidget(inset);"),
            [](QWidget* parent) {
                auto* card = new Card(parent);
                card->setFixedSize(520, 116);
                auto* layout = new QVBoxLayout(card);
                layout->setContentsMargins(16, 14, 16, 14);
                layout->setSpacing(10);
                layout->addWidget(
                    sampleLabel(card, QStringLiteral("Full-width separator"), Typography::FontRole::BodyStrong));
                layout->addWidget(new Divider(card));
                layout->addWidget(
                    sampleLabel(card, QStringLiteral("Inset separator"), Typography::FontRole::BodyStrong));
                auto* inset = new Divider(card);
                inset->setLeadingInset(24);
                inset->setTrailingInset(48);
                layout->addWidget(inset);
                return card;
            }),
        makeSample(QStringLiteral("divider-vertical-orientation"), QStringLiteral("Vertical separators"),
            QStringLiteral("Vertical orientation divides neighboring commands or "
                           "content regions without adding interaction."),
            QStringLiteral(
                "auto* card = new Card(this);\n"
                "auto* layout = new QHBoxLayout(card);\n"
                "layout->setContentsMargins(20, 16, 20, 16);\n"
                "layout->setSpacing(16);\n"
                "\n"
                "layout->addWidget(new Label(\"Details\", card));\n"
                "\n"
                "auto* first = new Divider(Qt::Vertical, card);\n"
                "first->setLeadingInset(4);\n"
                "first->setTrailingInset(4);\n"
                "first->setFixedHeight(44);\n"
                "layout->addWidget(first);\n"
                "\n"
                "layout->addWidget(new Label(\"Activity\", card));\n"
                "\n"
                "auto* second = new Divider(Qt::Vertical, card);\n"
                "second->setLeadingInset(4);\n"
                "second->setTrailingInset(4);\n"
                "second->setFixedHeight(44);\n"
                "layout->addWidget(second);\n"
                "\n"
                "layout->addWidget(new Label(\"History\", card));"),
            [](QWidget* parent) {
                auto* card = new Card(parent);
                card->setFixedSize(420, 76);
                auto* layout = new QHBoxLayout(card);
                layout->setContentsMargins(20, 16, 20, 16);
                layout->setSpacing(16);
                layout->addWidget(sampleLabel(card, QStringLiteral("Details")));
                auto* first = new Divider(Qt::Vertical, card);
                first->setLeadingInset(4);
                first->setTrailingInset(4);
                first->setFixedHeight(44);
                layout->addWidget(first);
                layout->addWidget(sampleLabel(card, QStringLiteral("Activity")));
                auto* second = new Divider(Qt::Vertical, card);
                second->setLeadingInset(4);
                second->setTrailingInset(4);
                second->setFixedHeight(44);
                layout->addWidget(second);
                layout->addWidget(sampleLabel(card, QStringLiteral("History")));
                layout->addStretch(1);
                return card;
            })};
}

QVector<GallerySample> expanderSamples()
{
    return {
        makeSample(QStringLiteral("expander-text-content"), QStringLiteral("Header and content"),
            QStringLiteral("Use an Expander to keep secondary details available without showing "
                           "them all the time."),
            QStringLiteral(
                "auto* expander = new Expander(this);\n"
                "expander->setHeaderText(\"Connection details\");\n"
                "\n"
                "auto* body = new QWidget;\n"
                "auto* bodyLayout = new QVBoxLayout(body);\n"
                "bodyLayout->setContentsMargins(16, 12, 16, 14);\n"
                "bodyLayout->setSpacing(4);\n"
                "bodyLayout->addWidget(new Label(\"Additional details\", body));\n"
                "bodyLayout->addWidget(new Label(\n"
                "    \"Server: api.example.com\\nTransport: TLS 1.3\", body));\n"
                "\n"
                "expander->setContentWidget(body, WidgetOwnership::Owned);\n"
                "expander->setExpandedAnimated(true, false);"),
            [](QWidget* parent) {
                QWidget* group = verticalGroup(parent);
                auto* expander = new Expander(group);
                expander->setObjectName(QStringLiteral("galleryExpanderTextContent"));
                expander->setFixedWidth(520);
                expander->setHeaderText(QStringLiteral("Connection details"));
                expander->setContentWidget(expanderBody(QStringLiteral("Server: api.example.com\nTransport: TLS 1.3")),
                    WidgetOwnership::Owned);
                expander->setExpandedAnimated(true, false);
                boxLayout(group)->addWidget(expander);
                return group;
            }),
        makeSample(QStringLiteral("expander-state-signal"), QStringLiteral("Expanded state"),
            QStringLiteral("The expandedChanged signal keeps nearby status or application state "
                           "synchronized with disclosure."),
            QStringLiteral(
                "auto* status = new Label(\"Collapsed\", this);\n"
                "\n"
                "auto* options = new QWidget;\n"
                "auto* optionsLayout = new QVBoxLayout(options);\n"
                "optionsLayout->setContentsMargins(16, 12, 16, 14);\n"
                "optionsLayout->addWidget(new Label(\"Additional details\", options));\n"
                "optionsLayout->addWidget(new Label(\n"
                "    \"Diagnostic logging and retry behavior.\", options));\n"
                "\n"
                "auto* expander = new Expander(this);\n"
                "expander->setHeaderText(\"Advanced options\");\n"
                "expander->setContentWidget(options, WidgetOwnership::Owned);\n"
                "\n"
                "connect(expander, &Expander::expandedChanged,\n"
                "        status, [status](bool expanded) {\n"
                "    status->setText(expanded ? \"Expanded\" : \"Collapsed\");\n"
                "});"),
            [](QWidget* parent) {
                QWidget* group = verticalGroup(parent, 8);
                auto* status = sampleLabel(group, QStringLiteral("Collapsed"), Typography::FontRole::Caption);
                status->setObjectName(QStringLiteral("galleryExpanderStateLabel"));

                auto* expander = new Expander(group);
                expander->setFixedWidth(520);
                expander->setHeaderText(QStringLiteral("Advanced options"));
                expander->setContentWidget(expanderBody(QStringLiteral("Diagnostic logging and retry behavior.")),
                    WidgetOwnership::Owned);
                QObject::connect(expander, &Expander::expandedChanged, status, [status](bool expanded) {
                    status->setText(expanded ? QStringLiteral("Expanded") : QStringLiteral("Collapsed"));
                });
                boxLayout(group)->addWidget(expander);
                boxLayout(group)->addWidget(status);
                return group;
            })};
}

QVector<GallerySample> accordionSamples()
{
    return {
        makeSample(QStringLiteral("accordion-single-expansion"), QStringLiteral("Single expansion"),
            QStringLiteral("Single mode closes the previous section when another header is opened."),
            QStringLiteral(
                "auto* accordion = new Accordion(this);\n"
                "accordion->setExpansionMode(\n"
                "    Accordion::ExpansionMode::Single);\n"
                "accordion->setFixedWidth(520);\n"
                "\n"
                "auto makeSection = [](const QString& title,\n"
                "                     const QString& detail) {\n"
                "    auto* item = new Expander;\n"
                "    item->setHeaderText(title);\n"
                "    auto* body = new QWidget;\n"
                "    auto* bodyLayout = new QVBoxLayout(body);\n"
                "    bodyLayout->setContentsMargins(16, 12, 16, 14);\n"
                "    bodyLayout->addWidget(\n"
                "        new Label(\"Additional details\", body));\n"
                "    bodyLayout->addWidget(new Label(detail, body));\n"
                "    item->setContentWidget(\n"
                "        body, WidgetOwnership::Owned);\n"
                "    return item;\n"
                "};\n"
                "\n"
                "accordion->addItem(\n"
                "    makeSection(\"Account\",\n"
                "        \"Profile, sign-in, and recovery options.\"),\n"
                "    WidgetOwnership::Owned);\n"
                "accordion->addItem(\n"
                "    makeSection(\"Notifications\",\n"
                "        \"Choose which activity can interrupt you.\"),\n"
                "    WidgetOwnership::Owned);\n"
                "accordion->addItem(\n"
                "    makeSection(\"Privacy\",\n"
                "        \"Review diagnostics and personalization settings.\"),\n"
                "    WidgetOwnership::Owned);\n"
                "accordion->itemAt(0)->setExpandedAnimated(true, false);"),
            [](QWidget* parent) {
                QWidget* group = verticalGroup(parent);
                auto* accordion = new Accordion(group);
                accordion->setObjectName(QStringLiteral("galleryAccordionSingle"));
                accordion->setFixedWidth(520);
                accordion->addItem(
                    accordionItem(accordion, QStringLiteral("Account"),
                        QStringLiteral("Profile, sign-in, and recovery options.")),
                    WidgetOwnership::Owned);
                accordion->addItem(
                    accordionItem(accordion, QStringLiteral("Notifications"),
                        QStringLiteral("Choose which activity can interrupt you.")),
                    WidgetOwnership::Owned);
                accordion->addItem(
                    accordionItem(accordion, QStringLiteral("Privacy"),
                        QStringLiteral("Review diagnostics and personalization settings.")),
                    WidgetOwnership::Owned);
                accordion->itemAt(0)->setExpandedAnimated(true, false);
                boxLayout(group)->addWidget(accordion);
                return group;
            }),
        makeSample(QStringLiteral("accordion-multiple-expansion"),
            QStringLiteral("Multiple expansion and keyboard navigation"),
            QStringLiteral("Multiple mode keeps independent sections open; Up, Down, "
                           "Home, and End move focus between headers."),
            QStringLiteral(
                "auto* accordion = new Accordion(this);\n"
                "accordion->setExpansionMode(\n"
                "    Accordion::ExpansionMode::Multiple);\n"
                "accordion->setFixedWidth(520);\n"
                "\n"
                "auto* networkItem = new Expander;\n"
                "networkItem->setHeaderText(\"Network\");\n"
                "auto* networkBody = new QWidget;\n"
                "auto* networkLayout = new QVBoxLayout(networkBody);\n"
                "networkLayout->setContentsMargins(16, 12, 16, 14);\n"
                "networkLayout->addWidget(\n"
                "    new Label(\"Additional details\", networkBody));\n"
                "networkLayout->addWidget(new Label(\n"
                "    \"Wi-Fi and Ethernet are connected.\",\n"
                "    networkBody));\n"
                "networkItem->setContentWidget(\n"
                "    networkBody, WidgetOwnership::Owned);\n"
                "\n"
                "auto* proxyItem = new Expander;\n"
                "proxyItem->setHeaderText(\"Proxy\");\n"
                "auto* proxyBody = new QWidget;\n"
                "auto* proxyLayout = new QVBoxLayout(proxyBody);\n"
                "proxyLayout->setContentsMargins(16, 12, 16, 14);\n"
                "proxyLayout->addWidget(\n"
                "    new Label(\"Additional details\", proxyBody));\n"
                "proxyLayout->addWidget(new Label(\n"
                "    \"Use system proxy settings.\", proxyBody));\n"
                "proxyItem->setContentWidget(\n"
                "    proxyBody, WidgetOwnership::Owned);\n"
                "\n"
                "accordion->addItem(\n"
                "    networkItem, WidgetOwnership::Owned);\n"
                "accordion->addItem(\n"
                "    proxyItem, WidgetOwnership::Owned);\n"
                "networkItem->setExpandedAnimated(true, false);\n"
                "proxyItem->setExpandedAnimated(true, false);"),
            [](QWidget* parent) {
                QWidget* group = verticalGroup(parent, 8);
                auto* accordion = new Accordion(group);
                accordion->setObjectName(QStringLiteral("galleryAccordionMultiple"));
                accordion->setFixedWidth(520);
                accordion->setExpansionMode(Accordion::ExpansionMode::Multiple);

                auto* network = accordionItem(accordion, QStringLiteral("Network"),
                    QStringLiteral("Wi-Fi and Ethernet are connected."));
                auto* proxy = accordionItem(accordion, QStringLiteral("Proxy"),
                    QStringLiteral("Use system proxy settings."));
                accordion->addItem(network, WidgetOwnership::Owned);
                accordion->addItem(proxy, WidgetOwnership::Owned);
                network->setExpandedAnimated(true, false);
                proxy->setExpandedAnimated(true, false);
                boxLayout(group)->addWidget(accordion);
                return group;
            })};
}

QVector<GallerySample> fieldSamples()
{
    QFile formSource(QStringLiteral(":/app/samples/ConnectionForm.h"));
    formSource.open(QIODevice::ReadOnly);
    auto connection = makeSample(
        QStringLiteral("field-connection-form"), QStringLiteral("Connection settings"),
        QStringLiteral(
            "Coordinate edits, asynchronous validation, and saving with FormController. "
            "The demo uses a local simulation; no credentials leave this page."),
        QString::fromUtf8(formSource.readAll()), [](QWidget* parent) { return new ConnectionForm(parent); }, true);
    connection.usageSnippet = QStringLiteral(
        "auto* form = new fluent::FormController(this);\n"
        "form->addField(\"address\", addressField);\n"
        "connect(addressEditor, &LineEdit::textChanged, form, [form] {\n"
        "    form->markFieldChanged(\"address\");\n"
        "});\n"
        "// Complete validationRequested(key, token) with completeValidation().\n"
        "// Complete submitRequested(token) with completeSubmit().\n"
        "form->submit();");
    connection.sourceFiles = {
        {QStringLiteral("ConnectionForm.h"), QStringLiteral("cpp"), connection.codeSnippet, connection.usageSnippet}};
    return {connection,
        makeSample(QStringLiteral("field-helper-text"), QStringLiteral("Wrap any input control"),
            QStringLiteral("Use the same label and helper treatment around text, choice, date, or "
                           "other existing editors."),
            QStringLiteral(
                "auto* emailField = new Field(this);\n"
                "emailField->setLabelText(\"Email\");\n"
                "emailField->setHelperText(\"Used only for account recovery.\");\n"
                "\n"
                "auto* emailEditor = new LineEdit;\n"
                "emailEditor->setPlaceholderText(\"name@example.com\");\n"
                "emailField->setEditor(\n"
                "    emailEditor, WidgetOwnership::Owned);\n"
                "\n"
                "auto* roleField = new Field(this);\n"
                "roleField->setLabelText(\"Role\");\n"
                "auto* roleEditor = new ComboBox;\n"
                "roleEditor->addItems({\"Designer\", \"Developer\", \"Researcher\"});\n"
                "roleField->setEditor(\n"
                "    roleEditor, WidgetOwnership::Owned);"),
            [](QWidget* parent) {
                auto* card = new Card(parent);
                card->setFixedSize(520, 220);
                auto* layout = new QVBoxLayout(card);
                layout->setContentsMargins(16, 14, 16, 14);
                layout->setSpacing(12);

                auto* emailField = new Field(card);
                emailField->setLabelText(QStringLiteral("Email"));
                emailField->setHelperText(QStringLiteral("Used only for account recovery."));
                auto* emailEditor = new LineEdit;
                emailEditor->setPlaceholderText(QStringLiteral("name@example.com"));
                emailField->setEditor(emailEditor, WidgetOwnership::Owned);
                layout->addWidget(emailField);

                auto* roleField = new Field(card);
                roleField->setLabelText(QStringLiteral("Role"));
                auto* roleEditor = new ComboBox;
                roleEditor->addItems(
                    {QStringLiteral("Designer"), QStringLiteral("Developer"), QStringLiteral("Researcher")});
                roleField->setEditor(roleEditor, WidgetOwnership::Owned);
                layout->addWidget(roleField);
                return card;
            }),
        makeSample(QStringLiteral("field-required-error"), QStringLiteral("Required with error"),
            QStringLiteral("Required fields show an indicator. Validation presentation "
                           "never writes the editor text."),
            QStringLiteral(
                "auto* field = new Field(this);\n"
                "field->setLabelText(\"Password\");\n"
                "field->setRequired(true);\n"
                "field->setValidationState(Field::ValidationState::Error);\n"
                "field->setValidationMessage(\n"
                "    \"Password must be at least 8 characters.\");\n"
                "\n"
                "auto* editor = new LineEdit;\n"
                "editor->setText(\"1234\");\n"
                "field->setEditor(editor, WidgetOwnership::Owned);"),
            [](QWidget* parent) {
                auto* card = new Card(parent);
                card->setFixedSize(520, 148);
                auto* layout = new QVBoxLayout(card);
                layout->setContentsMargins(16, 14, 16, 14);
                layout->setSpacing(0);

                auto* field = new Field(card);
                field->setLabelText(QStringLiteral("Password"));
                field->setRequired(true);
                field->setValidationState(Field::ValidationState::Error);
                field->setValidationMessage(QStringLiteral("Password must be at least 8 characters."));
                auto* editor = new LineEdit;
                editor->setText(QStringLiteral("1234"));
                field->setEditor(editor, WidgetOwnership::Owned);
                layout->addWidget(field);
                return card;
            }),
        makeSample(QStringLiteral("field-warning-success"), QStringLiteral("Warning and success"),
            QStringLiteral("Warning and success pair a compact semantic icon with status color "
                           "without changing the slotted editor."),
            QStringLiteral(
                "auto* warning = new Field(this);\n"
                "warning->setLabelText(\"Username\");\n"
                "warning->setValidationState(Field::ValidationState::Warning);\n"
                "warning->setValidationMessage(\"This name is already taken.\");\n"
                "auto* warningEditor = new LineEdit;\n"
                "warningEditor->setText(\"alex\");\n"
                "warning->setEditor(\n"
                "    warningEditor, WidgetOwnership::Owned);\n"
                "\n"
                "auto* success = new Field(this);\n"
                "success->setLabelText(\"Display name\");\n"
                "success->setValidationState(Field::ValidationState::Success);\n"
                "success->setValidationMessage(\"Looks good\");\n"
                "auto* successEditor = new LineEdit;\n"
                "successEditor->setText(\"Alex Chen\");\n"
                "success->setEditor(\n"
                "    successEditor, WidgetOwnership::Owned);"),
            [](QWidget* parent) {
                auto* card = new Card(parent);
                card->setFixedSize(520, 220);
                auto* layout = new QVBoxLayout(card);
                layout->setContentsMargins(16, 14, 16, 14);
                layout->setSpacing(16);

                auto* warning = new Field(card);
                warning->setLabelText(QStringLiteral("Username"));
                warning->setValidationState(Field::ValidationState::Warning);
                warning->setValidationMessage(QStringLiteral("This name is already taken."));
                auto* warningEditor = new LineEdit;
                warningEditor->setText(QStringLiteral("alex"));
                warning->setEditor(warningEditor, WidgetOwnership::Owned);
                layout->addWidget(warning);

                auto* success = new Field(card);
                success->setLabelText(QStringLiteral("Display name"));
                success->setValidationState(Field::ValidationState::Success);
                success->setValidationMessage(QStringLiteral("Looks good"));
                auto* successEditor = new LineEdit;
                successEditor->setText(QStringLiteral("Alex Chen"));
                success->setEditor(successEditor, WidgetOwnership::Owned);
                layout->addWidget(success);
                return card;
            })};
}

QVector<GallerySample> propertyPanelSamples()
{
    auto basic = makeSample(
        QStringLiteral("property-panel-basic"), QStringLiteral("Edit a document title"),
        QStringLiteral(
            "Change the title to update the preview. Clear it to show an untitled document, or reset the field."),
        QStringLiteral(R"(auto* document = new Card(this);
document->setMaximumWidth(480);
document->setBorderVisible(false);
auto* body = new QVBoxLayout(document);
body->setContentsMargins(16, 16, 16, 16);
body->setSpacing(12);
auto* identity = new QHBoxLayout;
identity->setSpacing(8);
auto* icon = new FontIcon(Typography::Icons::Document, document);
icon->setIconSize(20);
identity->addWidget(icon);
auto* preview = new Label("Quarterly report", document);
preview->setFluentTypography(Typography::FontRole::Body);
preview->setTextColorRole(Label::TextColorRole::Primary);
preview->setTextFormat(Qt::PlainText);
preview->setTextElideMode(Qt::ElideRight);
preview->setMinimumWidth(0);
preview->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
identity->addWidget(preview, 1);
auto* panel = new fluent::layout::PropertyPanel(document);
panel->setLayoutMode(fluent::layout::PropertyPanel::LayoutMode::Stacked);
fluent::layout::PropertyDefinition title;
title.key = "title";
title.label = "Title";
title.defaultValue = QStringLiteral("Quarterly report");
panel->setProperties({title});
panel->setFixedHeight(64);
body->addWidget(panel);
body->addLayout(identity);
connect(panel, &fluent::layout::PropertyPanel::valueEdited, preview,
    [preview](const QString&, const QVariant& value) {
        const QString title = value.toString().trimmed();
        preview->setText(title.isEmpty() ? QStringLiteral("Untitled document") : title);
    });)"),
        [](QWidget* parent) {
            auto* document = new Card(parent);
            document->setMaximumWidth(480);
            document->setBorderVisible(false);
            document->setObjectName(QStringLiteral("propertyDocumentSample"));
            auto* body = new QVBoxLayout(document);
            body->setContentsMargins(16, 16, 16, 16);
            body->setSpacing(12);
            auto* identity = new QHBoxLayout;
            identity->setSpacing(8);
            auto* icon = new FontIcon(Typography::Icons::Document, document);
            icon->setIconSize(20);
            identity->addWidget(icon);
            auto* preview = new Label("Quarterly report", document);
            preview->setObjectName(QStringLiteral("propertyDocumentTitle"));
            preview->setFluentTypography(Typography::FontRole::Body);
            preview->setTextColorRole(Label::TextColorRole::Primary);
            preview->setTextFormat(Qt::PlainText);
            preview->setTextElideMode(Qt::ElideRight);
            preview->setMinimumWidth(0);
            preview->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
            identity->addWidget(preview, 1);
            auto* panel = new fluent::layout::PropertyPanel(document);
            panel->setObjectName(QStringLiteral("documentProperties"));
            panel->setLayoutMode(fluent::layout::PropertyPanel::LayoutMode::Stacked);
            fluent::layout::PropertyDefinition title;
            title.key = "title";
            title.label = "Title";
            title.defaultValue = QStringLiteral("Quarterly report");
            panel->setProperties({title});
            panel->setFixedHeight(64);
            body->addWidget(panel);
            body->addLayout(identity);
            QObject::connect(panel, &fluent::layout::PropertyPanel::valueEdited, preview,
                [preview](const QString&, const QVariant& value) {
                    const QString title = value.toString().trimmed();
                    preview->setText(title.isEmpty() ? QStringLiteral("Untitled document") : title);
                });
            return document;
        },
        true);
    QFile workbenchSource(QStringLiteral(":/app/samples/ChartWorkbenchSample.h"));
    workbenchSource.open(QIODevice::ReadOnly);
    auto workbench = makeSample(
        QStringLiteral("property-panel-chart-workbench"), QStringLiteral("Chart configuration workbench"),
        QStringLiteral(
            "Edit presentation and axes, reset a property, then save or copy the chart and its original data."),
        QString::fromUtf8(workbenchSource.readAll()), [](QWidget* parent) { return new ChartWorkbenchSample(parent); },
        true);
    workbench.usageSnippet = QStringLiteral(
        "// The complete example defines five properties and their default values.\n"
        "properties->setProperties({title, type, legend, accent, maximum});\n"
        "connect(properties, &fluent::layout::PropertyPanel::valueEdited,\n"
        "    this, [this](const QString& key, const QVariant&) {\n"
        "        applyProperties();\n"
        "        properties->formController()->validateField(key);\n"
        "    });\n"
        "// Number properties support dragging, typing and keyboard steps.\n"
        "const QByteArray png = chart->exportPng(2);\n"
        "const QByteArray csv = chart->exportCsv(true);\n"
        "// The application chooses when and where to save the returned bytes.");
    workbench.sourceFiles = {{QStringLiteral("ChartWorkbenchSample.h"), QStringLiteral("cpp"), workbench.codeSnippet,
        workbench.usageSnippet}};
    return {basic, workbench};
}

QVector<GallerySample> dataGridToolBarSamples()
{
    QFile dataGridSource(QStringLiteral(":/app/samples/DataGridWorkspaceSample.h"));
    dataGridSource.open(QIODevice::ReadOnly);
    auto sample = makeSample(
        QStringLiteral("data-grid-tool-bar-basic"), QStringLiteral("Filter and arrange projects"),
        QStringLiteral(
            "Choose a saved view or enter a new name to save search, filters and column layout. "
            "Selections follow project IDs across views. Priority changes affect only visible selections "
            "unless you include hidden projects. Views stay in memory for this demo."),
        QString::fromUtf8(dataGridSource.readAll()),
        [](QWidget* parent) { return new DataGridWorkspaceSample(parent); }, true);
    sample.usageSnippet = QStringLiteral(
        "auto* grid = new fluent::collections::DataGrid(this);\n"
        "// Track filtered selections by ID independently of the saved views.\n"
        "connect(projectProxy, &QAbstractItemModel::rowsAboutToBeRemoved, this, rememberSelection);\n"
        "grid->setModel(projectProxy);\n"
        "connect(projectProxy, &QAbstractItemModel::rowsInserted, this, restoreSelection);\n"
        "auto* toolbar = new fluent::layout::DataGridToolBar(this);\n"
        "toolbar->setDataGrid(grid);\n"
        "toolbar->searchField()->setPlaceholderText(\"Search projects…\");\n"
        "toolbar->addFilter(\"status\", \"Status\", {\"Active\", \"Review\"});\n"
        "toolbar->addFilter(\"owner\", \"Owner\", {\"Maya\", \"Noah\", \"Priya\", \"Riley\"});\n"
        "// The application filters its own model.\n"
        "connect(toolbar, &fluent::layout::DataGridToolBar::searchTextChanged, this, applyFilters);\n"
        "connect(toolbar, &fluent::layout::DataGridToolBar::filtersChanged, this, applyFilters);\n"
        "toolbar->saveView(\"My view\");\n"
        "// Restore a saved view without changing the application model.\n"
        "toolbar->restoreView(\"My view\");\n"
        "// Applications can persist saveViews() and load it with restoreViews().");
    sample.sourceFiles = {
        {QStringLiteral("DataGridWorkspaceSample.h"), QStringLiteral("cpp"), sample.codeSnippet, sample.usageSnippet}};
    return {sample};
}

QVector<GallerySample> listDetailViewSamples()
{
    auto basic = makeSample(
        QStringLiteral("list-detail-basic"), QStringLiteral("One pane or two"),
        QStringLiteral(
            "Choose Narrow preview, open the meeting note and edit its text. Go back to the notes or "
            "switch to Wide preview: the same note keeps your changes."),
        QStringLiteral(
            "auto* panel = new QWidget(this);\n"
            "auto* body = new QVBoxLayout(panel);\n"
            "body->setContentsMargins(0, 0, 0, 0);\n"
            "body->setSpacing(12);\n"
            "auto* width = new ComboBox(panel);\n"
            "width->setAccessibleName(\"Preview width\");\n"
            "width->addItems({\"Wide preview\", \"Narrow preview\"});\n"
            "body->addWidget(width, 0, Qt::AlignLeft);\n"
            "auto* view = new fluent::layout::ListDetailView(panel);\n"
            "view->setCompactThreshold(520);\n"
            "view->setMaximumWidth(640);\n"
            "view->setFixedHeight(156);\n"
            "body->addWidget(view, 0, Qt::AlignLeft);\n"
            "auto* list = new QVBoxLayout(view->listPane());\n"
            "list->addWidget(new Label(\"Notes\", view->listPane()));\n"
            "auto* open = new Button(\"Open meeting note\", view->listPane());\n"
            "list->addWidget(open);\n"
            "list->addStretch();\n"
            "auto* detail = new QVBoxLayout(view->detailPane());\n"
            "auto* back = new Button(\"Back to notes\", view->detailPane());\n"
            "back->setFluentStyle(Button::Subtle);\n"
            "back->setVisible(view->isCompact());\n"
            "detail->addWidget(back, 0, Qt::AlignLeft);\n"
            "detail->addWidget(new Label(\"Meeting note\", view->detailPane()));\n"
            "auto* editor = new LineEdit(view->detailPane());\n"
            "editor->setAccessibleName(\"Note draft\");\n"
            "editor->setText(\"Discuss the next release\");\n"
            "detail->addWidget(editor);\n"
            "detail->addStretch();\n"
            "connect(open, &Button::clicked, view, &fluent::layout::ListDetailView::showDetail);\n"
            "connect(back, &Button::clicked, view, &fluent::layout::ListDetailView::showList);\n"
            "connect(view, &fluent::layout::ListDetailView::compactChanged, back, &QWidget::setVisible);\n"
            "connect(width, qOverload<int>(&ComboBox::currentIndexChanged), view, [view](int index) {\n"
            "    view->setMaximumWidth(index == 0 ? 640 : 360);\n"
            "});"),
        [](QWidget* parent) {
            auto* panel = new QWidget(parent);
            auto* body = new QVBoxLayout(panel);
            body->setContentsMargins(0, 0, 0, 0);
            body->setSpacing(12);
            auto* width = new ComboBox(panel);
            width->setObjectName(QStringLiteral("listDetailPreviewWidth"));
            width->setAccessibleName(QStringLiteral("Preview width"));
            width->addItems({QStringLiteral("Wide preview"), QStringLiteral("Narrow preview")});
            body->addWidget(width, 0, Qt::AlignLeft);
            auto* view = new fluent::layout::ListDetailView(panel);
            view->setObjectName(QStringLiteral("basicListDetailView"));
            view->setCompactThreshold(520);
            view->setMaximumWidth(640);
            view->setFixedHeight(156);
            body->addWidget(view, 0, Qt::AlignLeft);
            auto* list = new QVBoxLayout(view->listPane());
            list->addWidget(new Label(QStringLiteral("Notes"), view->listPane()));
            auto* open = new Button(QStringLiteral("Open meeting note"), view->listPane());
            list->addWidget(open);
            list->addStretch();
            auto* detail = new QVBoxLayout(view->detailPane());
            auto* back = new Button(QStringLiteral("Back to notes"), view->detailPane());
            back->setFluentStyle(Button::Subtle);
            back->setVisible(view->isCompact());
            detail->addWidget(back, 0, Qt::AlignLeft);
            detail->addWidget(new Label(QStringLiteral("Meeting note"), view->detailPane()));
            auto* editor = new LineEdit(view->detailPane());
            editor->setAccessibleName(QStringLiteral("Note draft"));
            editor->setText(QStringLiteral("Discuss the next release"));
            detail->addWidget(editor);
            detail->addStretch();
            QObject::connect(open, &Button::clicked, view, &fluent::layout::ListDetailView::showDetail);
            QObject::connect(back, &Button::clicked, view, &fluent::layout::ListDetailView::showList);
            QObject::connect(view, &fluent::layout::ListDetailView::compactChanged, back, &QWidget::setVisible);
            QObject::connect(width, qOverload<int>(&ComboBox::currentIndexChanged), view, [view](int index) {
                view->setMaximumWidth(index == 0 ? 640 : 360);
            });
            return panel;
        },
        true);
    QFile source(QStringLiteral(":/app/samples/FileBrowserSample.h"));
    source.open(QIODevice::ReadOnly);
    auto sample = makeSample(
        QStringLiteral("list-detail-file-browser"), QStringLiteral("File browser"),
        QStringLiteral(
            "Select a file and edit its contents. Resize the window or use Narrow preview, "
            "then return to Files. Selection, scrolling and drafts stay in place. "
            "These demo files are kept in memory."),
        QString::fromUtf8(source.readAll()), [](QWidget* parent) { return new FileBrowserSample(parent); }, true);
    sample.usageSnippet = QStringLiteral(
        "auto* view = new fluent::layout::ListDetailView(this);\n"
        "// Add your existing widgets and layouts to these persistent panes.\n"
        "auto* listLayout = new QVBoxLayout(view->listPane());\n"
        "auto* detailLayout = new QVBoxLayout(view->detailPane());\n"
        "view->setCompactThreshold(640);\n"
        "view->setListPaneWidth(320);\n"
        "// On selection: view->showDetail();\n"
        "// On back: view->showList();");
    sample.sourceFiles = {
        {QStringLiteral("FileBrowserSample.h"), QStringLiteral("cpp"), sample.codeSnippet, sample.usageSnippet}};
    return {basic, sample};
}

QVector<GallerySample> flexLayoutSamples()
{
    QFile source(QStringLiteral(":/app/samples/FlexLayoutSample.h"));
    source.open(QIODevice::ReadOnly);
    auto basic = makeSample(
        QStringLiteral("flex-layout-basic"), QStringLiteral("Responsive wrapping, justification, and flexGrow"),
        QStringLiteral(
            "Drag the container width slider or toggle wrapping and flexGrow weights to see how FlexLayout reflows "
            "child widgets across rows and distributes leftover main-axis space."),
        QString::fromUtf8(source.readAll()), [](QWidget* parent) { return new FlexLayoutSample(parent); }, true);
    return {basic};
}

QVector<GallerySample> settingCardSamples()
{
    auto basic = makeSample(
        QStringLiteral("setting-card-basic"), QStringLiteral("Action rows with and without icons"),
        QStringLiteral(
            "Host trailing controls inside single-row SettingCard surfaces. Rows without an icon align flush left."),
        QStringLiteral(
            "auto* toggleCard = new SettingCard(\n"
            "    Typography::Icons::Brush, \"Animations\", \"Play smooth Fluent transitions across views and overlays.\", this);\n"
            "auto* animations = new ToggleSwitch(toggleCard);\n"
            "animations->setIsOn(true);\n"
            "toggleCard->setActionWidget(animations, WidgetOwnership::Owned);\n"
            "\n"
            "auto* textOnlyCard = new SettingCard(\n"
            "    QString(), \"Startup workspace\", \"Text aligns flush left when iconGlyph is empty.\", this);\n"
            "textOnlyCard->setActionWidget(new Button(\"Reset\", textOnlyCard), WidgetOwnership::Owned);"),
        [](QWidget* parent) {
            QWidget* stack = verticalGroup(parent, 8);
            auto* layout = boxLayout(stack);

            auto* toggleCard = new SettingCard(Typography::Icons::Brush, QStringLiteral("Animations"),
                QStringLiteral("Play smooth Fluent transitions across views and overlays."), stack);
            auto* toggle = new ToggleSwitch(toggleCard);
            toggle->setIsOn(true);
            toggleCard->setActionWidget(toggle, WidgetOwnership::Owned);

            auto* choiceCard = new SettingCard(Typography::Icons::Volume, QStringLiteral("Sound output"),
                QStringLiteral("Select the default playback device for alerts."), stack);
            auto* outputBox = new ComboBox(choiceCard);
            outputBox->addItems({QStringLiteral("Studio Speakers"), QStringLiteral("Desk Headphones")});
            choiceCard->setActionWidget(outputBox, WidgetOwnership::Owned);

            auto* textOnlyCard = new SettingCard(QString(), QStringLiteral("Startup workspace"),
                QStringLiteral("Text aligns flush left when iconGlyph is empty."), stack);
            auto* reset = new Button(QStringLiteral("Reset"), textOnlyCard);
            textOnlyCard->setActionWidget(reset, WidgetOwnership::Owned);

            layout->addWidget(toggleCard);
            layout->addWidget(choiceCard);
            layout->addWidget(textOnlyCard);
            return stack;
        },
        true);

    auto clickable = makeSample(
        QStringLiteral("setting-card-clickable"), QStringLiteral("Clickable navigation cards"),
        QStringLiteral(
            "Enable clickable for full-card hover, press, keyboard activation, a trailing chevron, and clicked()."),
        QStringLiteral(
            "auto* nav = new SettingCard(\n"
            "    Typography::Icons::Accounts, \"Account & sync\", \"Review active sessions, passkeys, and cloud backup status.\", this);\n"
            "nav->setClickable(true);\n"
            "nav->setActionWidget(new Label(\"Signed in\", nav), WidgetOwnership::Owned);\n"
            "connect(nav, &SettingCard::clicked, this, [] { /* open sub-page */ });"),
        [](QWidget* parent) {
            QWidget* stack = verticalGroup(parent, 8);
            auto* layout = boxLayout(stack);

            auto* status = sampleLabel(stack, QStringLiteral("Click any enabled card or press Enter/Space."),
                Typography::FontRole::Caption, Label::TextColorRole::Secondary);

            auto* accountCard = new SettingCard(Typography::Icons::Accounts, QStringLiteral("Account & sync"),
                QStringLiteral("Review active sessions, passkeys, and cloud backup status."), stack);
            accountCard->setClickable(true);
            auto* signedInLabel = sampleLabel(accountCard, QStringLiteral("Signed in"), Typography::FontRole::Caption,
                Label::TextColorRole::Secondary);
            accountCard->setActionWidget(signedInLabel, WidgetOwnership::Owned);

            auto* docsCard = new SettingCard(Typography::Icons::Link, QStringLiteral("Release notes"),
                QStringLiteral("Uses a custom actionIconGlyph next to the summary label."), stack);
            docsCard->setClickable(true);
            docsCard->setActionIconGlyph(Typography::Icons::Forward);
            auto* versionLabel = sampleLabel(docsCard, QStringLiteral("v1.13"), Typography::FontRole::Caption,
                Label::TextColorRole::Secondary);
            docsCard->setActionWidget(versionLabel, WidgetOwnership::Owned);

            auto* disabledCard = new SettingCard(Typography::Icons::Shield, QStringLiteral("Organization policy"),
                QStringLiteral("Disabled clickable cards keep focus and pointer activation off."), stack);
            disabledCard->setClickable(true);
            disabledCard->setEnabled(false);

            QObject::connect(accountCard, &SettingCard::clicked, status, [status]() {
                status->setText(QStringLiteral("Activated: Account & sync"));
            });
            QObject::connect(docsCard, &SettingCard::clicked, status, [status]() {
                status->setText(QStringLiteral("Activated: Release notes"));
            });

            layout->addWidget(accountCard);
            layout->addWidget(docsCard);
            layout->addWidget(disabledCard);
            layout->addWidget(status);
            return stack;
        },
        true);

    auto responsive = makeSample(
        QStringLiteral("setting-card-responsive"), QStringLiteral("Responsive narrow-width stacking"),
        QStringLiteral(
            "In Automatic mode, the trailing action control moves below the description when width drops under stackThreshold."),
        QStringLiteral(
            "auto* card = new SettingCard(\n"
            "    Typography::Icons::Settings, \"Telemetry pipeline\", \"Route diagnostics to a local collector or secure regional relay.\", this);\n"
            "card->setStackThreshold(520);\n"
            "card->setLayoutMode(SettingCard::LayoutMode::Automatic);\n"
            "card->setActionWidget(new ComboBox(card), WidgetOwnership::Owned);"),
        [](QWidget* parent) {
            QWidget* root = verticalGroup(parent, 12);
            auto* rootLayout = boxLayout(root);

            QWidget* controls = horizontalGroup(root, 12);
            auto* controlsLayout = boxLayout(controls);
            auto* widthSlider = new Slider(Qt::Horizontal, controls);
            widthSlider->setRange(340, 680);
            widthSlider->setValue(580);
            widthSlider->setMaximumWidth(180);
            widthSlider->setAccessibleName(QStringLiteral("Maximum card width"));

            auto* modeBox = new ComboBox(controls);
            modeBox->addItems(
                {QStringLiteral("Automatic (< 520px)"), QStringLiteral("Inline"), QStringLiteral("Stacked")});

            auto* widthLabel = sampleLabel(controls, QString(), Typography::FontRole::Caption,
                Label::TextColorRole::Secondary);
            controlsLayout->addWidget(widthSlider);
            controlsLayout->addWidget(modeBox);
            controlsLayout->addWidget(widthLabel, 1);

            auto* frameHost = new QWidget(root);
            auto* frameLayout = new QVBoxLayout(frameHost);
            frameLayout->setContentsMargins(0, 0, 0, 0);
            auto* card = new SettingCard(Typography::Icons::Settings, QStringLiteral("Telemetry pipeline"),
                QStringLiteral("Route diagnostics to a local collector or secure regional relay."), frameHost);
            auto* collectorBox = new ComboBox(card);
            collectorBox->addItems({QStringLiteral("Local collector"), QStringLiteral("Regional relay")});
            card->setActionWidget(collectorBox, WidgetOwnership::Owned);
            frameLayout->addWidget(card);
            frameHost->setMaximumWidth(widthSlider->value());

            auto syncStatus = [card, widthLabel, widthSlider]() {
                widthLabel->setText(QStringLiteral("≤ %1 px · %2")
                        .arg(widthSlider->value())
                        .arg(card->isStacked() ? QStringLiteral("Stacked") : QStringLiteral("Inline")));
            };
            QObject::connect(widthSlider, &Slider::valueChanged, frameHost, [frameHost, syncStatus](int value) {
                frameHost->setMaximumWidth(value);
                syncStatus();
            });
            QObject::connect(modeBox, qOverload<int>(&ComboBox::currentIndexChanged), card,
                [card, syncStatus](int idx) {
                    const SettingCard::LayoutMode modes[] = {SettingCard::LayoutMode::Automatic,
                        SettingCard::LayoutMode::Inline, SettingCard::LayoutMode::Stacked};
                    card->setLayoutMode(modes[idx]);
                    syncStatus();
                });
            QObject::connect(card, &SettingCard::stackedChanged, widthLabel, [syncStatus](bool) { syncStatus(); });
            syncStatus();

            rootLayout->addWidget(controls);
            rootLayout->addWidget(frameHost);
            return root;
        },
        true);

    return {basic, clickable, responsive};
}

QVector<GallerySample> settingGroupSamples()
{
    auto basic = makeSample(
        QStringLiteral("setting-group-basic"), QStringLiteral("Separated Windows 11 settings sections"),
        QStringLiteral(
            "Group related SettingCard items beneath a section heading and description with 4px vertical card spacing."),
        QStringLiteral(
            "auto* appearance = new SettingGroup(\"Appearance\", \"Configure window chrome, surface contrast, and visual density.\", this);\n"
            "auto* compactCard = new SettingCard(Typography::Icons::Settings, \"Dense layout spacing\");\n"
            "compactCard->setActionWidget(new ToggleSwitch(compactCard), WidgetOwnership::Owned);\n"
            "appearance->addCard(compactCard, WidgetOwnership::Owned);"),
        [](QWidget* parent) {
            QWidget* stack = verticalGroup(parent, 18);
            auto* layout = boxLayout(stack);

            auto* appearance = new SettingGroup(QStringLiteral("Appearance"),
                QStringLiteral("Configure window chrome, surface contrast, and visual density."), stack);
            auto* colorCard = new SettingCard(Typography::Icons::Brush, QStringLiteral("App theme"),
                QStringLiteral("Follow system appearance or pin Light/Dark tokens."));
            auto* colorBox = new ComboBox(colorCard);
            colorBox->addItems({QStringLiteral("Use system setting"), QStringLiteral("Light"), QStringLiteral("Dark")});
            colorCard->setActionWidget(colorBox, WidgetOwnership::Owned);

            auto* compactCard = new SettingCard(Typography::Icons::Settings, QStringLiteral("Dense layout spacing"),
                QStringLiteral("Reduce row padding across high-density workspaces."));
            auto* compactToggle = new ToggleSwitch(compactCard);
            compactCard->setActionWidget(compactToggle, WidgetOwnership::Owned);

            appearance->addCard(colorCard, WidgetOwnership::Owned);
            appearance->addCard(compactCard, WidgetOwnership::Owned);

            auto* updates = new SettingGroup(QStringLiteral("Network & updates"),
                QStringLiteral("Choose how updates sync over metered connections."), stack);
            auto* meteredCard = new SettingCard(Typography::Icons::Download,
                QStringLiteral("Download over metered connections"));
            auto* meteredToggle = new ToggleSwitch(meteredCard);
            meteredToggle->setIsOn(true);
            meteredCard->setActionWidget(meteredToggle, WidgetOwnership::Owned);

            auto* checkCard = new SettingCard(Typography::Icons::Cloud, QStringLiteral("Check for updates"),
                QStringLiteral("Last checked today at 09:40"));
            checkCard->setClickable(true);

            updates->addCard(meteredCard, WidgetOwnership::Owned);
            updates->addCard(checkCard, WidgetOwnership::Owned);

            layout->addWidget(appearance);
            layout->addWidget(updates);
            return stack;
        },
        true);

    auto expanderSample = makeSample(
        QStringLiteral("setting-group-expander"), QStringLiteral("Mixing SettingCard and Expander with live ownership"),
        QStringLiteral(
            "SettingGroup accepts any QWidget* row so Expander sections sit naturally beside SettingCard items."),
        QStringLiteral(
            "auto* group = new SettingGroup(\"Connectivity\", \"Combine SettingCard rows and collapsible Expander details in one group.\", this);\n"
            "group->addCard(card, WidgetOwnership::Owned);\n"
            "group->addCard(expander, WidgetOwnership::Owned);\n"
            "group->setCardSpacing(4);"),
        [](QWidget* parent) {
            QWidget* stack = verticalGroup(parent, 12);
            auto* layout = boxLayout(stack);

            QWidget* toolbar = horizontalGroup(stack, 8);
            auto* toolbarLayout = boxLayout(toolbar);
            auto* spacingBox = new ComboBox(toolbar);
            spacingBox->addItems({QStringLiteral("Spacing: 4 px (Win11)"), QStringLiteral("Spacing: 8 px")});
            auto* addBtn = new Button(QStringLiteral("Add extra card"), toolbar);
            auto* releaseBtn = new Button(QStringLiteral("Release last"), toolbar);
            toolbarLayout->addWidget(spacingBox);
            toolbarLayout->addWidget(addBtn);
            toolbarLayout->addWidget(releaseBtn);

            auto* group = new SettingGroup(QStringLiteral("Connectivity"),
                QStringLiteral("Combine SettingCard rows and collapsible Expander details in one group."), stack);

            auto* syncCard = new SettingCard(Typography::Icons::Sync, QStringLiteral("Background sync"),
                QStringLiteral("Keep offline workspace caches fresh automatically."));
            auto* syncToggle = new ToggleSwitch(syncCard);
            syncToggle->setIsOn(true);
            syncCard->setActionWidget(syncToggle, WidgetOwnership::Owned);

            auto* proxyExpander = new Expander;
            proxyExpander->setHeaderText(QStringLiteral("Manual proxy setup"));
            auto* body = new QWidget;
            auto* bodyLayout = new QVBoxLayout(body);
            bodyLayout->setContentsMargins(16, 12, 16, 12);
            bodyLayout->addWidget(sampleLabel(body,
                QStringLiteral("Use PAC scripts or specify an HTTP/SOCKS gateway for outbound requests."),
                Typography::FontRole::Caption, Label::TextColorRole::Secondary));
            proxyExpander->setContentWidget(body, WidgetOwnership::Owned);

            group->addCard(syncCard, WidgetOwnership::Owned);
            group->addCard(proxyExpander, WidgetOwnership::Owned);

            auto updateButtons = [group, releaseBtn]() { releaseBtn->setEnabled(group->count() > 2); };
            updateButtons();

            QObject::connect(spacingBox, qOverload<int>(&ComboBox::currentIndexChanged), group, [group](int idx) {
                group->setCardSpacing(idx == 0 ? 4 : 8);
            });
            QObject::connect(addBtn, &Button::clicked, group, [group, updateButtons]() {
                const int number = group->count() - 1;
                auto* extra = new SettingCard(Typography::Icons::Info,
                    QStringLiteral("Diagnostic endpoint #%1").arg(number),
                    QStringLiteral("Managed via WidgetOwnership::Owned."));
                extra->setClickable(true);
                group->addCard(extra, WidgetOwnership::Owned);
                updateButtons();
            });
            QObject::connect(releaseBtn, &Button::clicked, group, [group, updateButtons]() {
                if (group->count() > 2)
                    group->releaseCard(group->count() - 1);
                updateButtons();
            });

            layout->addWidget(toolbar);
            layout->addWidget(group);
            return stack;
        },
        true);

    return {basic, expanderSample};
}

} // namespace

QVector<GallerySample> layoutSamples(const QString& routeId)
{
    if (routeId == QStringLiteral("setting-card"))
        return settingCardSamples();
    if (routeId == QStringLiteral("setting-group"))
        return settingGroupSamples();
    if (routeId == QStringLiteral("flex-layout"))
        return flexLayoutSamples();
    if (routeId == QStringLiteral("property-panel"))
        return propertyPanelSamples();
    if (routeId == QStringLiteral("data-grid-tool-bar"))
        return dataGridToolBarSamples();
    if (routeId == QStringLiteral("list-detail-view"))
        return listDetailViewSamples();
    if (routeId == QStringLiteral("accordion"))
        return accordionSamples();
    if (routeId == QStringLiteral("card"))
        return cardSamples();
    if (routeId == QStringLiteral("divider"))
        return dividerSamples();
    if (routeId == QStringLiteral("expander"))
        return expanderSamples();
    if (routeId == QStringLiteral("field"))
        return fieldSamples();
    return {};
}

} // namespace fluent::gallery
