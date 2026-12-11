#include <FluentQt/Charts.h>
#include <FluentQt/Collections.h>
#include <FluentQt/DateTime.h>
#include <FluentQt/Layout.h>
#include <FluentQt/StatusInfo.h>
#include <FluentQt/TextFields.h>
#include <FluentQt/FluentQt.h>
#include <FluentQt/Foundation.h>
#include <QApplication>
#include <QCheckBox>
#include <QLayout>
#include <QWidget>
#include <cmath>
#include <cstdio>
#include <memory>

QWidget* createStudioPage(QWidget* parent);

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    if ((argc != 2 && argc != 3) || !fluent::initializeResources())
        return 1;
    bool validCount = false;
    const int expectedWidgets = QString::fromLatin1(argv[1]).toInt(&validCount);
    if (!validCount || expectedWidgets < 0)
        return 1;
    QWidget host;
    const QColor hostAccent(QStringLiteral("#AA3366"));
    fluent::UserTheme::applyAccentOverride(hostAccent);
    std::unique_ptr<QWidget> page(createStudioPage(&host));
    if (fluent::ThemeRegistry::instance().colors(fluent::FluentElement::Light).accentDefault != hostAccent) {
        std::fprintf(stderr, "Creating the exported page changed the host accent.\n");
        return 1;
    }
    if (!page)
        return 1;
    host.show();
    page->show();
    app.processEvents();
    const auto* layout = page->layout();
    if (!page->isVisible() || !layout)
        return 1;

    if (argc == 3 && QString::fromLatin1(argv[2]) == QStringLiteral("device-monitor")) {
        auto* grid = page->findChild<fluent::collections::DataGrid*>();
        const auto* model = grid ? grid->model() : nullptr;
        if (!model || model->rowCount() != 4 || model->columnCount() != 4
            || model->headerData(3, Qt::Horizontal).toString() != QStringLiteral("Status")
            || model->index(0, 0).data().toString() != QStringLiteral("plc-edge-01")) {
            std::fprintf(stderr, "Exported device table does not match the sample.\n");
            return 1;
        }
    }

    if (argc == 3 && QString::fromLatin1(argv[2]) == QStringLiteral("accordion-pickers")) {
        auto* accordion = page->findChild<fluent::layout::Accordion*>();
        const auto dates = page->findChildren<fluent::date_time::DatePicker*>();
        const auto times = page->findChildren<fluent::date_time::TimePicker*>();
        if (!accordion || accordion->count() != 2
            || accordion->itemAt(0)->headerText() != QStringLiteral("Release Notes")
            || !accordion->itemAt(0)->findChild<fluent::textfields::Label*>()
            || accordion->itemAt(1)->headerText() != QStringLiteral("Details") || dates.size() != 2 || times.size() != 2
            || dates[0]->selectedDate().isValid() || times[0]->selectedTime().isValid()
            || dates[1]->selectedDate() != QDate(2031, 3, 14) || times[1]->selectedTime() != QTime(16, 12)) {
            std::fprintf(stderr, "Exported Accordion sections or picker selections differ from the document.\n");
            return 1;
        }
    }

    if (argc == 3 && QString::fromLatin1(argv[2]) == QStringLiteral("batch-checks")) {
        const auto boxes = page->findChildren<QCheckBox*>();
        if (boxes.size() != 3 || boxes[0]->checkState() != Qt::Checked || boxes[1]->checkState() != Qt::Checked
            || boxes[2]->checkState() != Qt::PartiallyChecked || !boxes[2]->isTristate()) {
            std::fprintf(stderr, "Exported checkbox states differ from the document.\n");
            return 1;
        }
    }
    if (argc == 3 && QString::fromLatin1(argv[2]) == QStringLiteral("zoned-range")) {
        auto* picker = page->findChild<fluent::date_time::DateTimeRangePicker*>();
        if (!picker || picker->startDateTime().toString(Qt::ISODate) != QStringLiteral("2031-03-14T22:10:00+05:30")
            || picker->endDateTime().toString(Qt::ISODate) != QStringLiteral("2031-03-15T10:20:00Z")) {
            std::fprintf(stderr, "Exported range endpoints lost their UTC offsets.\n");
            return 1;
        }
    }

    if (argc == 3 && QString::fromLatin1(argv[2]) == QStringLiteral("prompt-input")) {
        using fluent::textfields::PromptComposer;
        const auto composers = page->findChildren<PromptComposer*>();
        if (composers.size() != 3)
            return 1;
        const auto* custom = composers.at(0);
        const auto first = custom->attachmentAt(0);
        const auto second = custom->attachmentAt(1);
        if (custom->attachmentCount() != 2 || first.id != QStringLiteral("att_1")
            || first.label != QStringLiteral("plan.md") || first.badgeText != QStringLiteral("MD")
            || first.detail != QStringLiteral("Draft <&>") || second.id != QStringLiteral("att_3")
            || second.label != QStringLiteral("settings.py") || second.badgeText != QStringLiteral("Code")
            || !second.detail.isEmpty()
            || custom->modeOptions() != QStringList{QStringLiteral("Local"), QStringLiteral("Review")}
            || custom->submitBehavior() != PromptComposer::SubmitBehavior::CtrlEnterSubmits
            || composers.at(1)->attachmentCount() || !composers.at(1)->modeOptions().isEmpty()
            || composers.at(2)->attachmentCount() != 2 || composers.at(2)->modeOptions().size() != 3) {
            std::fprintf(stderr, "Prompt attachments, modes or submission settings differ from the document.\n");
            return 1;
        }
    }
    if (argc == 3 && QString::fromLatin1(argv[2]) == QStringLiteral("markdown-steps")) {
        using fluent::status_info::ThoughtChain;
        const auto chains = page->findChildren<ThoughtChain*>();
        auto* notes = page->findChild<fluent::textfields::MarkdownView*>();
        if (chains.size() != 2 || !notes || notes->markdown() != QStringLiteral("## Release notes\n\nReady.")
            || !chains.at(0)->isCompact() || chains.at(0)->stepCount() != 2 || chains.at(1)->stepCount() != 0)
            return 1;
        const auto read = chains.at(0)->stepAt(0);
        const auto check = chains.at(0)->stepAt(1);
        if (read.id != QStringLiteral("step_1") || read.title != QStringLiteral("Read")
            || read.status != ThoughtChain::StepStatus::Completed || read.durationMs != 120
            || read.badgeText != QStringLiteral("Input") || check.id != QStringLiteral("step_2")
            || check.title != QStringLiteral("Check") || check.status != ThoughtChain::StepStatus::Running
            || check.durationMs != 250 || check.badgeText != QStringLiteral("Test"))
            return 1;
    }
    if (argc == 3 && QString::fromLatin1(argv[2]) == QStringLiteral("diff-line-endings")) {
        const auto* view = page->findChild<fluent::textfields::DiffView*>();
        if (!view || !view->isUnified() || view->originalText() != QStringLiteral("\ralpha\r\nbeta\rgamma\n")
            || view->modifiedText() != QStringLiteral("alpha\r\n\u96ea<&>\r\rgamma\r")) {
            std::fprintf(stderr, "Exported DiffView source text changed during the round trip.\n");
            return 1;
        }
    }

    if (argc == 3 && QString::fromLatin1(argv[2]) == QStringLiteral("flex-wrap")) {
        auto* flex = qobject_cast<fluent::layout::FlexLayout*>(page->layout());
        if (!flex || flex->count() != 2 || flex->columnGap() != 17 || flex->rowGap() != 13)
            return 1;
        for (int width : {550, 210}) {
            page->resize(width, 170);
            flex->setGeometry(page->rect());
            const QRect first = flex->itemAt(0)->geometry();
            const QRect second = flex->itemAt(1)->geometry();
            if (width == 550 ? first.x() <= second.x() || first.y() != second.y()
                             : first.bottom() + flex->rowGap() >= second.y())
                return 1;
        }
    }
    if (argc == 3 && QString::fromLatin1(argv[2]) == QStringLiteral("heat-map-export-edges")) {
        const auto* chart = page->findChild<fluent::charts::HeatMapChart*>();
        const auto* model = chart ? chart->model() : nullptr;
        if (!model || model->rowCount() != 1 || model->columnCount() != 5 || model->valueAt(0, 0) != 1e20
            || model->valueAt(0, 1) != -1e20 || model->valueAt(0, 2) != 5e-309 || model->valueAt(0, 3) != 2147483648.0
            || model->valueAt(0, 4) != -2147483649.0)
            return 1;
    }
    if (argc == 3 && QString::fromLatin1(argv[2]) == QStringLiteral("heat-map")) {
        const auto* chart = page->findChild<fluent::charts::HeatMapChart*>();
        const auto* model = chart ? chart->model() : nullptr;
        if (!chart || chart->coordinateMode() != fluent::charts::HeatMapChart::Cartesian
            || chart->colorScale() != fluent::charts::HeatMapChart::Viridis || !chart->isCellValuesVisible()
            || chart->isColorBarVisible() || !model || model->rowCount() != 2 || model->columnCount() != 3
            || !std::isnan(model->valueAt(1, 1)) || model->valueAt(0, 2) != 24.0) {
            std::fprintf(stderr, "Exported HeatMapChart state or matrix differs from the document.\n");
            return 1;
        }
    }
    int widgetCount = 0;
    for (int i = 0; i < layout->count(); ++i) {
        if (layout->itemAt(i)->widget())
            ++widgetCount;
    }
    if (widgetCount != expectedWidgets) {
        std::fprintf(stderr, "Expected %d direct widgets in the root layout, found %d\n", expectedWidgets, widgetCount);
        return 1;
    }
    return 0;
}
