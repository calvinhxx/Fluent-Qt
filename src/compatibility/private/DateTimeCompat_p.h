#pragma once

#include <QDateTime>
#if QT_CONFIG(timezone) || QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
#include <QTimeZone>
#endif

namespace compatibility::detail {

inline QDateTime utcFromMilliseconds(qint64 milliseconds)
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
    return QDateTime::fromMSecsSinceEpoch(milliseconds, QTimeZone::UTC);
#else
    return QDateTime::fromMSecsSinceEpoch(milliseconds, Qt::UTC);
#endif
}

inline bool dateTimeZonesEqual(const QDateTime& left, const QDateTime& right)
{
#if QT_CONFIG(timezone)
    return left.timeZone() == right.timeZone();
#else
    return left.offsetFromUtc() == right.offsetFromUtc();
#endif
}

} // namespace compatibility::detail
