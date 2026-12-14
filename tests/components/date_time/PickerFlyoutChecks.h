#pragma once

#include <gtest/gtest.h>
#include <QImage>
#include <QWidget>

namespace {

// Compare against the popup's own painted frame, independent of the theme and shadow.
void expectPickerFrameAndSelection(QWidget& popup, QWidget& panel, QWidget& middleColumn)
{
    const QPoint origin = panel.mapTo(&popup, QPoint());
    for (qreal scale : {1.0, 1.6, 2.0, 2.5}) {
        SCOPED_TRACE(scale);
        const auto render = [&](QWidget::RenderFlags flags) {
            QImage image(popup.size() * scale, QImage::Format_ARGB32_Premultiplied);
            image.setDevicePixelRatio(scale);
            image.fill(Qt::transparent);
            popup.render(&image, QPoint(), QRegion(), flags);
            return image;
        };
        const auto frame = render(QWidget::DrawWindowBackground);
        const auto opened = render(QWidget::DrawWindowBackground | QWidget::DrawChildren);
        for (int x : {qRound(origin.x() * scale), qRound((origin.x() + panel.width()) * scale) - 1}) {
            SCOPED_TRACE(x);
            const QRect edge(x, 0, 1, opened.height());
            EXPECT_EQ(opened.copy(edge), frame.copy(edge));
        }

        const int y = qRound((origin.y() + middleColumn.geometry().center().y()) * scale);
        for (int join : {middleColumn.x(), middleColumn.x() + middleColumn.width()}) {
            SCOPED_TRACE(join);
            const int x = qRound((origin.x() + join) * scale);
            const auto accent = opened.pixel(x - qRound(4 * scale), y);
            EXPECT_NE(accent, frame.pixel(x, y));
            for (int offset = -qRound(2 * scale); offset <= qRound(2 * scale); ++offset)
                ASSERT_EQ(opened.pixel(x + offset, y), accent);
        }
    }
}

} // namespace
