#pragma once

#include <FluentQt/FluentQt.h>
#include <QHBoxLayout>
#include <QVBoxLayout>

namespace fluent::gallery {

inline QWidget* createReportingPeriods(QWidget* parent)
{
    using date_time::DateTimeRangePicker;
    auto* panel = new QWidget(parent);
    panel->setObjectName(QStringLiteral("reportRangePanel"));
    panel->setMaximumWidth(680);
    auto* layout = new QVBoxLayout(panel);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(10);
    auto* filters = new QHBoxLayout;
    filters->setSpacing(8);
    auto* localeBox = new basicinput::ComboBox(panel);
    localeBox->setObjectName(QStringLiteral("reportWeekLocale"));
    localeBox->setAccessibleName(QStringLiteral("Week start locale"));
    localeBox->addItems({QStringLiteral("Monday first (de_DE)"), QStringLiteral("Sunday first (en_US)")});
    auto* refBox = new basicinput::ComboBox(panel);
    refBox->setObjectName(QStringLiteral("reportReferenceDate"));
    refBox->setAccessibleName(QStringLiteral("Reference date"));
    refBox->addItems(
        {QStringLiteral("Wed · 2025-10-15"), QStringLiteral("Wed · 2025-01-01"), QStringLiteral("Wed · 2025-12-31")});
    filters->addWidget(localeBox, 1);
    filters->addWidget(refBox, 1);
    layout->addLayout(filters);
    auto* periods = new QHBoxLayout;
    periods->setSpacing(6);
    auto* thisWeek = new basicinput::Button(QStringLiteral("This week"), panel);
    thisWeek->setObjectName(QStringLiteral("reportThisWeek"));
    auto* lastWeek = new basicinput::Button(QStringLiteral("Last week"), panel);
    lastWeek->setObjectName(QStringLiteral("reportLastWeek"));
    auto* q1 = new basicinput::Button(QStringLiteral("Q1"), panel);
    q1->setObjectName(QStringLiteral("reportQuarter1"));
    auto* q2 = new basicinput::Button(QStringLiteral("Q2"), panel);
    q2->setObjectName(QStringLiteral("reportQuarter2"));
    auto* q3 = new basicinput::Button(QStringLiteral("Q3"), panel);
    q3->setObjectName(QStringLiteral("reportQuarter3"));
    auto* q4 = new basicinput::Button(QStringLiteral("Q4"), panel);
    q4->setObjectName(QStringLiteral("reportQuarter4"));
    periods->addWidget(thisWeek);
    periods->addWidget(lastWeek);
    for (auto* btn : {q1, q2, q3, q4})
        periods->addWidget(btn);
    periods->addStretch(1);
    layout->addLayout(periods);
    auto* picker = new DateTimeRangePicker(panel);
    picker->setObjectName(QStringLiteral("reportRangePicker"));
    picker->setStartLabelText(QStringLiteral("Start"));
    picker->setEndLabelText(QStringLiteral("End"));
    picker->setTimeEnabled(false);
    layout->addWidget(picker);
    auto* summary = new textfields::Label(panel);
    summary->setObjectName(QStringLiteral("reportRangeSummary"));
    summary->setFluentTypography(Typography::FontRole::Caption);
    summary->setTextColorRole(textfields::Label::TextColorRole::Secondary);
    summary->setWordWrap(true);
    layout->addWidget(summary);
    const auto refDate = [refBox] {
        static const QDate dates[] = {QDate(2025, 10, 15), QDate(2025, 1, 1), QDate(2025, 12, 31)};
        return dates[qBound(0, refBox->currentIndex(), 2)];
    };
    const auto applyMode = [panel, picker, localeBox, refDate](int mode) {
        panel->setProperty("reportMode", mode);
        picker->setLocale(localeBox->currentIndex() == 1
                ? QLocale(QLocale::English, QLocale::UnitedStates)
                : QLocale(QLocale::German, QLocale::Germany));
        const QDate date = refDate();
        if (mode == 0)
            picker->applyPreset(DateTimeRangePicker::Preset::ThisWeek, QDateTime(date, QTime(12, 0)));
        else if (mode == -1)
            picker->applyPreset(DateTimeRangePicker::Preset::LastWeek, QDateTime(date, QTime(12, 0)));
        else
            picker->setCalendarQuarter(date.year(), mode);
    };
    const auto updateSummary = [picker, summary] {
        const QDate start = picker->startDateTime().date();
        const QDate end = picker->endDateTime().date();
        QString range;
        if (!start.isValid() && !end.isValid())
            range = QStringLiteral("Any date");
        else if (!end.isValid())
            range = QStringLiteral("From %1").arg(start.toString(Qt::ISODate));
        else if (!start.isValid())
            range = QStringLiteral("Through %1").arg(end.toString(Qt::ISODate));
        else if (end < start)
            range = QStringLiteral("End precedes start");
        else {
            const qint64 days = start.daysTo(end) + 1;
            range =
                QStringLiteral("Range: %1 to %2 (%3 %4)")
                    .arg(start.toString(Qt::ISODate), end.toString(Qt::ISODate))
                    .arg(days)
                    .arg(days == 1 ? QStringLiteral("day") : QStringLiteral("days"));
        }
        const QString weekday = QLocale::c().dayName(picker->calendarView()->firstDayOfWeek());
        summary->setText(QStringLiteral("%1 · Week starts %2").arg(range, weekday));
    };
    QObject::connect(picker, &DateTimeRangePicker::rangeChanged, summary, updateSummary);
    QObject::connect(picker, &DateTimeRangePicker::localeChanged, summary, updateSummary);
    QObject::connect(localeBox, qOverload<int>(&basicinput::ComboBox::currentIndexChanged), panel,
        [panel, applyMode](int) { applyMode(panel->property("reportMode").toInt()); });
    QObject::connect(refBox, qOverload<int>(&basicinput::ComboBox::currentIndexChanged), panel,
        [panel, applyMode](int) { applyMode(panel->property("reportMode").toInt()); });
    QObject::connect(thisWeek, &basicinput::Button::clicked, panel, [applyMode] { applyMode(0); });
    QObject::connect(lastWeek, &basicinput::Button::clicked, panel, [applyMode] { applyMode(-1); });
    QObject::connect(q1, &basicinput::Button::clicked, panel, [applyMode] { applyMode(1); });
    QObject::connect(q2, &basicinput::Button::clicked, panel, [applyMode] { applyMode(2); });
    QObject::connect(q3, &basicinput::Button::clicked, panel, [applyMode] { applyMode(3); });
    QObject::connect(q4, &basicinput::Button::clicked, panel, [applyMode] { applyMode(4); });
    applyMode(0);
    return panel;
}

} // namespace fluent::gallery
