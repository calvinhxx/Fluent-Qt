"""Source-driven date/time range cards matching the native Gallery."""

from textwrap import dedent

from .native_samples import register_source_samples


def reporting_periods_source_files(result):
    from .native_source_files import complete_sample_source_files
    return complete_sample_source_files(result, "reporting_periods.py")


_BASE = '''import fluentqt
from PySide6.QtCore import QDate, QDateTime, QTime

picker = fluentqt.DateTimeRangePicker()
picker.setStartLabelText("Start")
picker.setEndLabelText("End")
'''

register_source_samples(
    "date-time-range-picker",
    ("DateTimeRangePicker",),
    {
        "date-time-range-dates": (
            "picker",
            _BASE + '''picker.setTimeEnabled(False)
picker.setRange(
    QDateTime(QDate(2025, 10, 1), QTime(0, 0)),
    QDateTime(QDate(2025, 11, 1), QTime(0, 0)),
)
''',
        ),
        "date-time-range-time": (
            "picker",
            _BASE + '''picker.setRange(
    QDateTime(QDate(2025, 10, 1), QTime(10, 10)),
    QDateTime(QDate(2025, 10, 3), QTime(15, 10)),
)
''',
        ),
        "date-time-range-open-ended": (
            "picker",
            '''import fluentqt
from PySide6.QtCore import QDate, QDateTime, QTime

picker = fluentqt.DateTimeRangePicker()
picker.setStartLabelText("Since")
picker.setEndLabelText("Until")
picker.startDatePicker().setPlaceholderText("No lower bound")
picker.endDatePicker().setPlaceholderText("No upper bound")
picker.endTimePicker().setPlaceholderText(fluentqt.TimePicker.TimeField.Hour, "hh")
picker.endTimePicker().setPlaceholderText(fluentqt.TimePicker.TimeField.Minute, "mm")
picker.setStartDateTime(QDateTime(QDate(2025, 10, 1), QTime(10, 10)))
picker.rangeChanged.connect(lambda start, end: None)  # Build the query here.
''',
        ),
        "date-time-range-reporting-periods": (
            "panel",
            '''import fluentqt
from PySide6.QtCore import QDate, QDateTime, QLocale, QTime, Qt
from PySide6.QtWidgets import QHBoxLayout, QVBoxLayout, QWidget

panel = QWidget(globals().get("gallery_parent"))
panel.setObjectName("reportRangePanel")
panel.setMaximumWidth(680)
layout = QVBoxLayout(panel)
layout.setContentsMargins(0, 0, 0, 0)
layout.setSpacing(10)
filters = QHBoxLayout()
filters.setSpacing(8)
locale_box = fluentqt.ComboBox(panel)
locale_box.setObjectName("reportWeekLocale")
locale_box.setAccessibleName("Week start locale")
locale_box.addItems(["Monday first (de_DE)", "Sunday first (en_US)"])
ref_box = fluentqt.ComboBox(panel)
ref_box.setObjectName("reportReferenceDate")
ref_box.setAccessibleName("Reference date")
ref_box.addItems(["Wed · 2025-10-15", "Wed · 2025-01-01", "Wed · 2025-12-31"])
filters.addWidget(locale_box, 1)
filters.addWidget(ref_box, 1)
layout.addLayout(filters)
periods = QHBoxLayout()
periods.setSpacing(6)
this_week = fluentqt.Button("This week", panel)
this_week.setObjectName("reportThisWeek")
last_week = fluentqt.Button("Last week", panel)
last_week.setObjectName("reportLastWeek")
q1 = fluentqt.Button("Q1", panel)
q2 = fluentqt.Button("Q2", panel)
q3 = fluentqt.Button("Q3", panel)
q4 = fluentqt.Button("Q4", panel)
periods.addWidget(this_week)
periods.addWidget(last_week)
for quarter, btn in enumerate((q1, q2, q3, q4), 1):
    btn.setObjectName(f"reportQuarter{quarter}")
    periods.addWidget(btn)
periods.addStretch(1)
layout.addLayout(periods)
picker = fluentqt.DateTimeRangePicker(panel)
picker.setObjectName("reportRangePicker")
picker.setStartLabelText("Start")
picker.setEndLabelText("End")
picker.setTimeEnabled(False)
layout.addWidget(picker)
summary = fluentqt.Label(panel)
summary.setObjectName("reportRangeSummary")
summary.setFluentTypography(fluentqt.FontRole.Caption)
summary.setTextColorRole(fluentqt.Label.TextColorRole.Secondary)
summary.setWordWrap(True)
layout.addWidget(summary)
def apply_mode(mode):
    panel.setProperty("reportMode", mode)
    code = "en_US" if locale_box.currentIndex() == 1 else "de_DE"
    picker.setLocale(QLocale(code))
    refs = (QDate(2025, 10, 15), QDate(2025, 1, 1), QDate(2025, 12, 31))
    date = refs[max(0, min(2, ref_box.currentIndex()))]
    anchor = QDateTime(date, QTime(12, 0))
    if mode == 0:
        picker.applyPreset(fluentqt.DateTimeRangePicker.Preset.ThisWeek, anchor)
    elif mode == -1:
        picker.applyPreset(fluentqt.DateTimeRangePicker.Preset.LastWeek, anchor)
    else:
        picker.setCalendarQuarter(date.year(), mode)
def update_summary(*_):
    start, end = picker.startDateTime().date(), picker.endDateTime().date()
    iso = Qt.DateFormat.ISODate
    if not start.isValid() and not end.isValid():
        msg = "Any date"
    elif not end.isValid():
        msg = f"From {start.toString(iso)}"
    elif not start.isValid():
        msg = f"Through {end.toString(iso)}"
    elif end < start:
        msg = "End precedes start"
    else:
        days = start.daysTo(end) + 1
        unit = "day" if days == 1 else "days"
        msg = f"Range: {start.toString(iso)} to {end.toString(iso)} ({days} {unit})"
    weekday = picker.calendarView().firstDayOfWeek()
    day = QLocale.c().dayName(getattr(weekday, "value", weekday))
    summary.setText(f"{msg} · Week starts {day}")
def reapply(_i):
    apply_mode(panel.property("reportMode"))
picker.rangeChanged.connect(update_summary)
picker.localeChanged.connect(update_summary)
locale_box.currentIndexChanged.connect(reapply)
ref_box.currentIndexChanged.connect(reapply)
this_week.clicked.connect(lambda: apply_mode(0))
last_week.clicked.connect(lambda: apply_mode(-1))
for q, btn in enumerate((q1, q2, q3, q4), 1):
    btn.clicked.connect(lambda _c=False, quarter=q: apply_mode(quarter))
apply_mode(0)
''',
        ),
    },
)


register_source_samples(
    "calendar-date-picker",
    ("CalendarDatePicker",),
    {
        "calendar-date-picker-basic": ("picker", dedent('''\
            import fluentqt

            picker = fluentqt.CalendarDatePicker()
            picker.setPlaceholderText("Pick a date")
            picker.dateChanged.connect(lambda date: print(date.toString()))
        ''')),
    },
)


register_source_samples(
    "calendar-view",
    ("CalendarView",),
    {
        "calendar-view-basic": ("calendar", dedent('''\
            import fluentqt
            from PySide6.QtCore import QDate

            calendar = fluentqt.CalendarView()
            calendar.setSelectedDate(QDate.currentDate())
        ''')),
    },
)


register_source_samples(
    "date-picker",
    ("DatePicker",),
    {
        "date-picker-basic": ("picker", dedent('''\
            import fluentqt
            from PySide6.QtCore import QDate

            picker = fluentqt.DatePicker()
            picker.setPlaceholderText(fluentqt.DatePicker.DateField.Month, "month")
            picker.setPlaceholderText(fluentqt.DatePicker.DateField.Day, "day")
            picker.setPlaceholderText(fluentqt.DatePicker.DateField.Year, "year")
            picker.setConfirmButtonAccessibleName("Accept date")
            picker.setCancelButtonAccessibleName("Cancel date")
            picker.setDate(QDate.currentDate())
        ''')),
    },
)


register_source_samples(
    "time-picker",
    ("TimePicker",),
    {
        "time-picker-basic": ("picker", dedent('''\
            import fluentqt
            from PySide6.QtCore import QTime

            picker = fluentqt.TimePicker()
            picker.setPlaceholderText(fluentqt.TimePicker.TimeField.Hour, "hour")
            picker.setPlaceholderText(fluentqt.TimePicker.TimeField.Minute, "minute")
            picker.setPlaceholderText(fluentqt.TimePicker.TimeField.Period, "AM/PM")
            picker.setConfirmButtonAccessibleName("Accept time")
            picker.setCancelButtonAccessibleName("Cancel time")
            picker.setTime(QTime(9, 30))
            picker.setMinuteIncrement(5)
        ''')),
    },
)
