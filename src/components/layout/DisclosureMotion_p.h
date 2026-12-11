#ifndef FLUENTQT_COMPONENTS_LAYOUT_DISCLOSUREMOTION_P_H
#define FLUENTQT_COMPONENTS_LAYOUT_DISCLOSUREMOTION_P_H

#include "components/foundation/FluentElement.h"
#include "design/Spacing.h"

namespace fluent::layout::detail {

inline int disclosureDuration(const FluentElement::Animation& motion, int contentHeight, qreal remainingFraction)
{
    // A single compact row uses the control-toggle timing. A reversal travels only the remaining distance.
    const int duration = contentHeight <= Spacing::XXLarge ? motion.fast : motion.normal;
    return qRound(duration * remainingFraction);
}

} // namespace fluent::layout::detail

#endif
