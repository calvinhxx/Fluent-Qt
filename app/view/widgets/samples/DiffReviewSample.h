#pragma once

#include <FluentQt/FluentQt.h>
#include <QVBoxLayout>

namespace fluent::gallery {

class DiffReviewSample final : public QWidget {
public:
    explicit DiffReviewSample(QWidget* parent = nullptr) : QWidget(parent)
    {
        using textfields::DiffView;
        using State = DiffView::ReviewState;
        auto* body = new QVBoxLayout(this);
        body->setContentsMargins(0, 0, 0, 0);
        body->setSpacing(10);
        auto* diff = new DiffView(this);
        diff->setObjectName("reviewDiff");
        diff->setOriginalTitle("Current");
        diff->setModifiedTitle("Proposed");
        diff->setOriginalText("timeout = 30\nretry = 3\ncache = true\nport = 80\n");
        diff->setModifiedText("timeout = 60\nretry = 3\ncache = true\nport = 443\n");
        diff->setViewMode(DiffView::ViewMode::Unified);
        diff->setLineAnnotation(1, "Check latency");
        diff->setLineAnnotation(4, "TLS required");
        diff->setFixedHeight(240);
        body->addWidget(diff);
        auto* bar = new layout::FlexLayout;
        bar->setWrap(layout::FlexLayout::Wrap::Wrap);
        bar->setColumnGap(8);
        bar->setRowGap(8);
        body->addLayout(bar);
        const auto action = [&](const QString& text, const QString& id) {
            auto* button = new basicinput::Button(text, this);
            button->setObjectName(id);
            bar->addWidget(button);
            return button;
        };
        auto* accept = action("Accept", "reviewAccept");
        auto* reject = action("Reject", "reviewReject");
        auto* mark = action("Mark reviewed", "reviewMark");
        auto* copy = action("Copy change", "reviewCopy");
        auto* comment = new textfields::LineEdit(this);
        comment->setAccessibleName("Modified line note");
        comment->setObjectName("reviewNote");
        comment->setPlaceholderText("Comment on this change");
        body->addWidget(comment);

        // The application confirms each request. Neither text is rewritten.
        connect(diff, &DiffView::hunkDecisionRequested, this, [=](int index, bool accepted) {
            diff->setHunkReviewState(index, accepted ? State::Accepted : State::Rejected);
        });
        connect(accept, &basicinput::Button::clicked, this, [=] {
            diff->requestHunkDecision(diff->currentHunkIndex(), true);
        });
        connect(reject, &basicinput::Button::clicked, this, [=] {
            diff->requestHunkDecision(diff->currentHunkIndex(), false);
        });
        connect(mark, &basicinput::Button::clicked, this, [=] {
            const int index = diff->currentHunkIndex();
            diff->setHunkReviewState(index,
                diff->hunkReviewState(index) == State::Unreviewed ? State::Reviewed : State::Unreviewed);
        });
        connect(copy, &basicinput::Button::clicked, this, [=] { diff->copyHunk(diff->currentHunkIndex()); });
        connect(diff, &DiffView::copyFinished, this, [=](bool ok) {
            status_info::Toast::showOrUpdateToast(this, "gallery.action-feedback", ok ? "Patch copied" : "Copy failed",
                ok ? status_info::Toast::Success : status_info::Toast::Warning, ok ? 2200 : 4500,
                status_info::Toast::Top, QMargins(16, 50, 16, 16));
        });
        const auto line = [diff] { return diff->currentHunkIndex() == 0 ? 1 : 4; };
        const auto sync = [=] {
            mark->setText(diff->hunkReviewState(diff->currentHunkIndex()) == State::Unreviewed
                    ? "Mark reviewed"
                    : "Mark unreviewed");
            comment->setText(diff->lineAnnotation(line()));
        };
        connect(diff, &DiffView::currentHunkChanged, this, sync);
        connect(diff, &DiffView::hunkReviewStateChanged, this, sync);
        connect(comment, &textfields::LineEdit::textEdited, this, [=](const QString& text) {
            diff->setLineAnnotation(line(), text);
        });
        sync();
    }
};

} // namespace fluent::gallery
