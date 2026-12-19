#pragma once

#include "ChartValidation.h"
#include <QPointer>
#include <QThread>

namespace fluent::charts::detail {

// Check thread affinity before reading any mutable model state.
template <class Model, class Data>
ChartValidationResult publishIfCurrent(Model* model, const Data& snapshot, quint64 expected, const bool& writing)
{
    using Result = ChartValidationResult;
    if (QThread::currentThread() != model->thread())
        return {false, Result::WrongThread, QStringLiteral("/model"), Model::tr("Publish on the model thread.")};
    if (writing)
        return {false, Result::Busy, QStringLiteral("/model"), Model::tr("A model update is in progress.")};
    if (model->revision() != expected)
        return {false, Result::RevisionConflict, QStringLiteral("/revision"),
            Model::tr("A newer snapshot has been published.")};
    if (!snapshot.isValid())
        return {false, Result::InvalidData, QStringLiteral("/data"), snapshot.errorString()};
    if (!model->setDataSnapshot(snapshot))
        return {false, Result::ModelDestroyed, QStringLiteral("/model"),
            Model::tr("The model was destroyed during publication.")};
    return {};
}

} // namespace fluent::charts::detail
