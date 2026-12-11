#pragma once

#include <FluentQt/Charts.h>
#include <FluentQt/Collections.h>
#include <FluentQt/Navigation.h>
#include <FluentQt/StatusInfo.h>
#include <FluentQt/TextFields.h>
#include <QMetaEnum>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardItemModel>
#include <QStringListModel>
#include <QVector>
#include <cmath>
#include <limits>

namespace fluentqt_designer {

inline void setFormModeOptions(fluent::textfields::PromptComposer* composer, const QString& data)
{
    const auto doc = QJsonDocument::fromJson(data.toUtf8());
    if (!data.isEmpty() && !doc.isArray())
        return;
    QStringList modes;
    for (const auto value : doc.array()) {
        if (!value.isString())
            return;
        modes.append(value.toString());
    }
    composer->setModeOptions(modes);
}

inline bool setFormAttachments(fluent::textfields::PromptComposer* composer, const QString& data)
{
    const auto doc = QJsonDocument::fromJson(data.toUtf8());
    if (!data.isEmpty() && !doc.isArray())
        return false;
    QVector<fluent::textfields::PromptAttachment> attachments;
    for (const auto value : doc.array()) {
        const auto item = value.toObject();
        const auto label = item.value(QStringLiteral("label"));
        const auto badge = item.value(QStringLiteral("badgeText"));
        const auto detail = item.value(QStringLiteral("detail"));
        const auto id = item.value(QStringLiteral("id"));
        if (!label.isString() || !badge.isString() || !detail.isString() || !id.isString())
            return false;
        attachments.append(
            fluent::textfields::PromptAttachment(label.toString(), badge.toString(), detail.toString(), id.toString()));
    }
    composer->setAttachments(attachments);
    return true;
}

inline bool setFormSteps(fluent::status_info::ThoughtChain* chain, const QString& data)
{
    using namespace fluent::status_info;
    QJsonDocument doc = QJsonDocument::fromJson(data.toUtf8());
    if (!data.isEmpty() && !doc.isArray())
        return false;
    QVector<ThoughtStep> steps;
    const auto statuses = QMetaEnum::fromType<ThoughtChain::StepStatus>();
    for (const auto value : doc.array()) {
        const auto item = value.toObject();
        bool ok = false;
        const int status = statuses.keyToValue(item.value(QStringLiteral("status")).toString().toLatin1().constData(),
            &ok);
        const auto duration = item.value(QStringLiteral("durationMs"));
        if (!ok || !item.value(QStringLiteral("title")).isString() || !item.value(QStringLiteral("id")).isString()
            || !item.value(QStringLiteral("badgeText")).isString() || duration.toInt(-2) < -1)
            return false;
        ThoughtStep step(item.value(QStringLiteral("title")).toString(), static_cast<ThoughtChain::StepStatus>(status));
        step.id = item.value(QStringLiteral("id")).toString();
        step.durationMs = duration.toInt();
        step.badgeText = item.value(QStringLiteral("badgeText")).toString();
        steps.append(step);
    }
    chain->setSteps(steps);
    return true;
}

inline void setFormItems(fluent::navigation::Breadcrumb* control, const QStringList& items)
{
    control->setItems(items);
}

inline void setFormItems(fluent::collections::ListView* control, const QStringList& items)
{
    auto* model = control->findChild<QStringListModel*>(QStringLiteral("designerListData"), Qt::FindDirectChildrenOnly);
    if (!model) {
        model = new QStringListModel(control);
        model->setObjectName(QStringLiteral("designerListData"));
    }
    model->setStringList(items);
    control->setModel(model);
}

// Form-owned sample data. Applications can replace it with their own borrowed model.
inline bool setFormTable(fluent::collections::DataGrid* grid, const QString& data)
{
    QStringList headers;
    QList<QStringList> rows;
    if (!data.isEmpty()) {
        const auto table = QJsonDocument::fromJson(data.toUtf8()).object();
        if (!table.value("headers").isArray() || !table.value("rows").isArray())
            return false;
        for (const auto& label : table.value("headers").toArray()) {
            if (!label.isString())
                return false;
            headers.append(label.toString());
        }
        for (const auto& row : table.value("rows").toArray()) {
            if (!row.isArray())
                return false;
            QStringList cells;
            for (const auto& cell : row.toArray()) {
                if (!cell.isString())
                    return false;
                cells.append(cell.toString());
            }
            rows.append(cells);
        }
    }

    auto* model = grid->findChild<QStandardItemModel*>(QStringLiteral("designerTableData"), Qt::FindDirectChildrenOnly);
    if (!model) {
        model = new QStandardItemModel(grid);
        model->setObjectName(QStringLiteral("designerTableData"));
    }
    model->clear();
    model->setHorizontalHeaderLabels(headers);
    for (const auto& row : rows) {
        QList<QStandardItem*> items;
        for (const auto& cell : row)
            items.append(new QStandardItem(cell));
        model->appendRow(items);
    }
    grid->setModel(model);
    return true;
}

template <typename T> void setNavigationItems(T* control, const QStringList& items)
{
    control->clearItems();
    for (const auto& label : items)
        control->addItem(label);
}

inline void setFormSeries(fluent::charts::ChartView* chart, const QStringList& series)
{
    using namespace fluent::charts;
    auto* model = chart->findChild<ChartModel*>(QStringLiteral("designerChartData"), Qt::FindDirectChildrenOnly);
    if (!model) {
        model = new ChartModel(chart);
        model->setObjectName(QStringLiteral("designerChartData"));
    }
    QVector<QPointF> points;
    for (int i = 1; i < series.size(); ++i)
        points.append(QPointF(i, series.at(i).toDouble()));
    model->setName(series.value(0));
    model->setDataSnapshot(ChartData::fromPoints(points));
    chart->setModel(model);
}

inline bool setFormMatrix(fluent::charts::HeatMapChart* chart, const QString& data)
{
    using namespace fluent::charts;
    auto findOrCreateModel = [chart]() {
        auto* model = chart->findChild<HeatMapModel*>(QStringLiteral("designerHeatMapData"),
            Qt::FindDirectChildrenOnly);
        if (!model) {
            model = new HeatMapModel(chart);
            model->setObjectName(QStringLiteral("designerHeatMapData"));
        }
        return model;
    };
    if (data.isEmpty()) {
        auto* model = findOrCreateModel();
        model->clear();
        chart->setModel(model);
        return true;
    }
    const QJsonDocument doc = QJsonDocument::fromJson(data.toUtf8());
    if (!doc.isArray())
        return false;
    const QJsonArray rows = doc.array();
    int cols = 0;
    QVector<double> flatValues;
    for (const auto& rowVal : rows) {
        if (!rowVal.isArray())
            return false;
        const QJsonArray row = rowVal.toArray();
        if (row.isEmpty())
            return false;
        if (cols == 0) {
            cols = row.size();
        } else if (row.size() != cols) {
            return false;
        }
        for (const auto& cell : row) {
            if (cell.isNull()) {
                flatValues.append(std::numeric_limits<double>::quiet_NaN());
            } else if (cell.isDouble()) {
                const double value = cell.toDouble();
                if (!std::isfinite(value))
                    return false;
                flatValues.append(value);
            } else {
                return false;
            }
        }
    }
    const HeatMapData snapshot = HeatMapData::fromValues(rows.size(), cols, flatValues);
    if (!snapshot.isValid())
        return false;
    auto* model = findOrCreateModel();
    if (!model->setDataSnapshot(snapshot))
        return false;
    chart->setModel(model);
    return true;
}

} // namespace fluentqt_designer
