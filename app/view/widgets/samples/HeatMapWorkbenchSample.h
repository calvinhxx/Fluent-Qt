#ifndef FLUENTQT_HEATMAPWORKBENCHSAMPLE_H
#define FLUENTQT_HEATMAPWORKBENCHSAMPLE_H

#include <FluentQt/FluentQt.h>
#include <QBoxLayout>
#include <QElapsedTimer>
#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

namespace fluent::gallery {

class HeatMapWorkbenchSample final : public QWidget {
public:
    explicit HeatMapWorkbenchSample(QWidget* parent = nullptr) : QWidget(parent)
    {
        auto* root = new QVBoxLayout(this);
        root->setContentsMargins(0, 0, 0, 0);
        root->setSpacing(10);

        auto* model = new charts::HeatMapModel(this);
        model->setName(QStringLiteral("Scalar field"));
        model->setDataSnapshot(waveData(18, 24, true));

        auto* chart = new charts::HeatMapChart(this);
        chart->setObjectName(QStringLiteral("heatMapInteractivePreview"));
        chart->setMinimumHeight(440);
        chart->setCoordinateMode(charts::HeatMapChart::Cartesian);
        chart->setColorScale(charts::HeatMapChart::Thermal);
        chart->setTitle(QStringLiteral("Interactive heat map"));
        chart->setSubtitle(QStringLiteral("Ctrl+Wheel to zoom · Escape to reset"));
        chart->setModel(model);

        auto* topBar = new layout::FlexLayout();
        topBar->setWrap(layout::FlexLayout::Wrap::Wrap);
        topBar->setAlignItems(layout::FlexLayout::AlignItems::Center);
        topBar->setColumnGap(10);
        topBar->setRowGap(8);

        auto* sizeCombo = new basicinput::ComboBox(this);
        sizeCombo->setObjectName(QStringLiteral("heatMapSizeCombo"));
        sizeCombo->setAccessibleName(QStringLiteral("Matrix size"));
        sizeCombo->addItems({QStringLiteral("8 x 6"), QStringLiteral("24 x 18"), QStringLiteral("128 x 128"),
            QStringLiteral("1000 x 1000")});
        sizeCombo->setCurrentIndex(1);

        auto* scaleCombo = new basicinput::ComboBox(this);
        scaleCombo->setObjectName(QStringLiteral("heatMapScaleCombo"));
        scaleCombo->setAccessibleName(QStringLiteral("Color scale"));
        scaleCombo->addItems({QStringLiteral("Thermal"), QStringLiteral("Viridis"), QStringLiteral("Accent"),
            QStringLiteral("CoolWarm")});

        auto* paddingGroup = new QWidget(this);
        auto* paddingLayout = new QHBoxLayout(paddingGroup);
        paddingLayout->setContentsMargins(0, 0, 0, 0);
        paddingLayout->setSpacing(6);
        auto* paddingLabel = new textfields::Label(QStringLiteral("Padding"), paddingGroup);
        auto* paddingSlider = new basicinput::Slider(Qt::Horizontal, paddingGroup);
        paddingSlider->setObjectName(QStringLiteral("heatMapPaddingSlider"));
        paddingSlider->setAccessibleName(QStringLiteral("Cell padding"));
        paddingSlider->setRange(0, 8);
        paddingSlider->setValue(0);
        paddingSlider->setFixedWidth(96);
        paddingLayout->addWidget(paddingLabel);
        paddingLayout->addWidget(paddingSlider);

        topBar->addWidget(sizeCombo);
        topBar->addWidget(scaleCombo);
        topBar->addWidget(paddingGroup);

        auto* toggleBar = new layout::FlexLayout();
        toggleBar->setWrap(layout::FlexLayout::Wrap::Wrap);
        toggleBar->setAlignItems(layout::FlexLayout::AlignItems::Center);
        toggleBar->setColumnGap(14);
        toggleBar->setRowGap(8);

        auto* cartesianSwitch = new basicinput::ToggleSwitch(this);
        cartesianSwitch->setObjectName(QStringLiteral("heatMapCartesianSwitch"));
        cartesianSwitch->setOnContent(QStringLiteral("Cartesian"));
        cartesianSwitch->setOffContent(QStringLiteral("Matrix"));
        cartesianSwitch->setIsOn(true);

        auto* colorBarSwitch = new basicinput::ToggleSwitch(this);
        colorBarSwitch->setObjectName(QStringLiteral("heatMapColorBarSwitch"));
        colorBarSwitch->setOnContent(QStringLiteral("Color bar"));
        colorBarSwitch->setOffContent(QStringLiteral("No bar"));
        colorBarSwitch->setIsOn(true);

        auto* gridSwitch = new basicinput::ToggleSwitch(this);
        gridSwitch->setObjectName(QStringLiteral("heatMapGridSwitch"));
        gridSwitch->setOnContent(QStringLiteral("Grid"));
        gridSwitch->setOffContent(QStringLiteral("No grid"));
        gridSwitch->setIsOn(true);

        auto* valuesSwitch = new basicinput::ToggleSwitch(this);
        valuesSwitch->setObjectName(QStringLiteral("heatMapValuesSwitch"));
        valuesSwitch->setOnContent(QStringLiteral("Values"));
        valuesSwitch->setOffContent(QStringLiteral("No values"));
        valuesSwitch->setIsOn(false);

        toggleBar->addWidget(cartesianSwitch);
        toggleBar->addWidget(colorBarSwitch);
        toggleBar->addWidget(gridSwitch);
        toggleBar->addWidget(valuesSwitch);

        auto* actionBar = new layout::FlexLayout();
        actionBar->setWrap(layout::FlexLayout::Wrap::Wrap);
        actionBar->setAlignItems(layout::FlexLayout::AlignItems::Center);
        actionBar->setColumnGap(8);
        actionBar->setRowGap(8);

        auto* resetZoomButton = new basicinput::Button(QStringLiteral("Reset zoom"), this);
        resetZoomButton->setObjectName(QStringLiteral("heatMapResetZoomButton"));
        auto* copyImageButton = new basicinput::Button(QStringLiteral("Copy image"), this);
        copyImageButton->setObjectName(QStringLiteral("heatMapCopyImageButton"));
        auto* copyCsvButton = new basicinput::Button(QStringLiteral("Copy CSV"), this);
        copyCsvButton->setObjectName(QStringLiteral("heatMapCopyCsvButton"));
        auto* statusLabel = new textfields::Label(QStringLiteral("24 x 18 (432 cells)"), this);
        statusLabel->setObjectName(QStringLiteral("heatMapStatusLabel"));
        statusLabel->setTextColorRole(textfields::Label::TextColorRole::Secondary);

        actionBar->addWidget(resetZoomButton);
        actionBar->addWidget(copyImageButton);
        actionBar->addWidget(copyCsvButton);
        actionBar->addWidget(statusLabel);

        root->addLayout(topBar);
        root->addLayout(toggleBar);
        root->addWidget(chart);
        root->addLayout(actionBar);

        QObject::connect(sizeCombo, qOverload<int>(&basicinput::ComboBox::currentIndexChanged), this,
            [model, chart, statusLabel](int index) {
                QElapsedTimer timer;
                timer.start();
                if (index == 0) {
                    model->setDataSnapshot(referenceData());
                    chart->setXBounds(0.0, 8.0);
                    chart->setYBounds(0.0, 6.0);
                } else if (index == 1) {
                    model->setDataSnapshot(waveData(18, 24, true));
                    chart->resetXBounds();
                    chart->resetYBounds();
                } else if (index == 2) {
                    model->setDataSnapshot(waveData(128, 128, false));
                    chart->resetXBounds();
                    chart->resetYBounds();
                } else {
                    model->setDataSnapshot(waveData(1000, 1000, false));
                    chart->resetXBounds();
                    chart->resetYBounds();
                }
                const qint64 ms = timer.elapsed();
                statusLabel->setText(QStringLiteral("%1 x %2 (%3 cells · %4 ms)")
                        .arg(model->columnCount())
                        .arg(model->rowCount())
                        .arg(model->dataSnapshot().cellCount())
                        .arg(ms));
            });
        QObject::connect(scaleCombo, qOverload<int>(&basicinput::ComboBox::currentIndexChanged), chart,
            [chart](int index) { chart->setColorScale(static_cast<charts::HeatMapChart::ColorScale>(index)); });
        QObject::connect(paddingSlider, &QSlider::valueChanged, chart, [chart](int px) {
            chart->setCellPadding(QSizeF(px, px));
        });
        QObject::connect(cartesianSwitch, &basicinput::ToggleSwitch::toggled, chart, [chart](bool on) {
            chart->setCoordinateMode(on ? charts::HeatMapChart::Cartesian : charts::HeatMapChart::Matrix);
        });
        QObject::connect(colorBarSwitch, &basicinput::ToggleSwitch::toggled, chart,
            &charts::HeatMapChart::setColorBarVisible);
        QObject::connect(gridSwitch, &basicinput::ToggleSwitch::toggled, chart,
            &charts::HeatMapChart::setGridLinesVisible);
        QObject::connect(valuesSwitch, &basicinput::ToggleSwitch::toggled, chart,
            &charts::HeatMapChart::setCellValuesVisible);
        QObject::connect(resetZoomButton, &basicinput::Button::clicked, chart,
            &charts::HeatMapChart::resetVisibleRegion);
        QObject::connect(copyImageButton, &basicinput::Button::clicked, chart, [chart] { chart->copyImage(2.0); });
        QObject::connect(copyCsvButton, &basicinput::Button::clicked, chart, [chart] { chart->copyData(); });

        const auto notify = [this](const QString& message, bool ok) {
            status_info::Toast::showOrUpdateToast(this, QStringLiteral("gallery.action-feedback"), message,
                ok ? status_info::Toast::Success : status_info::Toast::Warning, ok ? 2200 : 4500,
                status_info::Toast::Top, QMargins(16, 50, 16, 16));
        };
        QObject::connect(chart, &charts::HeatMapChart::imageCopied, this, [notify](bool ok) {
            notify(ok ? QStringLiteral("Image copied") : QStringLiteral("Could not copy image. Try again."), ok);
        });
        QObject::connect(chart, &charts::HeatMapChart::dataCopied, this, [notify](bool ok) {
            notify(ok ? QStringLiteral("CSV copied") : QStringLiteral("Could not copy CSV. Try again."), ok);
        });
    }

    static charts::HeatMapData referenceData()
    {
        const std::vector<std::vector<double>> matrix = {
            {12, 18, 26, 39, 54, 48, 31, 16},
            {20, 35, 52, 74, 83, 66, 44, 24},
            {32, 58, 86, 98, 92, 77, 51, 29},
            {28, 49, 76, 88, 79, 64, 42, 22},
            {19, 34, 48, 57, 51, 38, 25, 14},
            {10, 15, 22, 27, 24, 19, 13, 8},
        };
        return charts::HeatMapData::fromStdMatrix(matrix);
    }

private:
    static charts::HeatMapData waveData(int rows, int cols, bool withHole)
    {
        QVector<double> values(qint64(rows) * cols);
        for (int r = 0; r < rows; ++r) {
            const double nr = rows > 1 ? double(r) / double(rows - 1) : 0.5;
            for (int c = 0; c < cols; ++c) {
                const double nc = cols > 1 ? double(c) / double(cols - 1) : 0.5;
                const double dx = nc - 0.34;
                const double dy = nr - 0.62;
                const double dx2 = nc - 0.76;
                const double dy2 = nr - 0.28;
                values[r * cols + c] = 42.0 * std::exp(-(dx * dx + dy * dy) * 14.0)
                    + 28.0 * std::exp(-(dx2 * dx2 + dy2 * dy2) * 20.0) + 6.0 * std::sin(nc * 9.0) * std::cos(nr * 7.0)
                    + 18.0;
            }
        }
        if (withHole && rows >= 6 && cols >= 6) {
            const double gap = std::numeric_limits<double>::quiet_NaN();
            for (int r = rows / 3; r < rows / 3 + std::max(1, rows / 10); ++r) {
                for (int c = cols / 2; c < cols / 2 + std::max(1, cols / 10); ++c)
                    values[r * cols + c] = gap;
            }
        }
        return charts::HeatMapData::fromValues(rows, cols, values);
    }
};

} // namespace fluent::gallery
#endif
