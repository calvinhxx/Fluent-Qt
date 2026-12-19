#pragma once

#include <QString>

namespace fluent::charts {

/**
 * @brief Result of a chart update. Use error and path for decisions and message for diagnostics.
 * zh_CN: 图表更新结果。用错误码和字段路径做判断，错误消息用于诊断。
 */
struct ChartValidationResult {
    enum Error {
        NoError,
        InvalidType,
        FixedType,
        InvalidFormat,
        InvalidRange,
        InvalidColor,
        InvalidStops,
        InvalidData,
        RevisionConflict,
        WrongThread,
        Busy,
        ModelDestroyed
    };
    bool success = true;
    Error error = NoError;
    QString path;
    QString message;
};

} // namespace fluent::charts
