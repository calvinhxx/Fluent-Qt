#include "CollectionsSampleSupport.h"

#include <QColor>
#include <QFile>
#include <QHeaderView>
#include <QLayout>
#include <QModelIndex>
#include <QObject>
#include <QStandardItem>
#include <QStandardItemModel>
#include <QtGlobal>

#include "components/basicinput/Button.h"
#include "components/collections/TreeView.h"
#include "design/Spacing.h"
#include "design/Typography.h"
#include "CollectionSampleDelegates.h"
#include "ProjectTreeSample.h"
#include "TreeCopySample.h"
#include "SampleBuilders.h"

namespace fluent::gallery::detail {
namespace {

using fluent::basicinput::Button;
using fluent::collections::TreeView;
using samples::horizontalGroup;
using samples::makeSample;
using samples::verticalGroup;

// Build a QStandardItem carrying a FluentQt Icons glyph (drawn crisply by the
// TreeRowDelegate via TreeIconGlyphRole) plus an optional accent color, instead of a
// rasterized icon pixmap — matching the role-based model the TreeView UT exercises.
// zh_CN: 构造携带 FluentQt Icons 字形（由 TreeRowDelegate 经 TreeIconGlyphRole 清晰绘制）
// 及可选强调色的 QStandardItem，而非位图图标——与 TreeView UT 使用的 role 化模型一致。
QStandardItem* makeTreeItem(const QString& text, const QString& glyph, const QColor& color)
{
    auto* item = new QStandardItem(text);
    item->setEditable(false);
    item->setData(glyph, TreeIconGlyphRole);
    item->setData(color, TreeIconColorRole);
    return item;
}

/**
 * @brief Nested folder/file model shared by the basic and drag-reorder tree samples.
 * zh_CN: 基础树与拖拽换位树示例共用的嵌套文件夹/文件模型。
 */
QStandardItemModel* makeFolderTreeModel(QObject* owner, const QColor& folderColor, const QColor& fileColor)
{
    auto* model = new QStandardItemModel(owner);
    auto file = [&](const QString& text) { return makeTreeItem(text, Typography::Icons::Document, fileColor); };
    auto folder = [&](const QString& text) { return makeTreeItem(text, Typography::Icons::Folder, folderColor); };

    auto* work = folder(QStringLiteral("Work documents"));
    work->appendRow(file(QStringLiteral("Proposal.docx")));
    work->appendRow(file(QStringLiteral("Budget.xlsx")));
    auto* archive = folder(QStringLiteral("Archive"));
    archive->appendRow(file(QStringLiteral("Q1-review.pdf")));
    archive->appendRow(file(QStringLiteral("Q2-review.pdf")));
    work->appendRow(archive);
    model->appendRow(work);

    auto* photos = folder(QStringLiteral("Photos"));
    photos->appendRow(file(QStringLiteral("Trip.png")));
    photos->appendRow(file(QStringLiteral("Family.png")));
    model->appendRow(photos);

    auto* music = folder(QStringLiteral("Music"));
    music->appendRow(file(QStringLiteral("Playlist.m3u")));
    model->appendRow(music);
    return model;
}

} // namespace

QVector<GallerySample> treeViewSamples()
{
    const QColor folderColor(0xCA, 0x8A, 0x1A);
    const QColor fileColor(0x52, 0x8B, 0xC4);
    static constexpr int rowHeight = Spacing::ControlHeight::Standard + Spacing::Gap::Tight;

    return {
        makeSample(QStringLiteral("tree-view-basic"), QStringLiteral("Folder hierarchy"),
            QStringLiteral(
                "The essential tree: click a chevron to expand or collapse a folder, and selecting a row shows the accent indicator. A custom delegate paints the rotating chevron and per-row icon glyph."),
            QStringLiteral(
                "auto* tree = new TreeView(this);\n"
                "tree->setItemDelegate(new TreeRowDelegate(\n"
                "    themeHost, rowHeight, tree, tree));\n"
                "tree->setModel(model);\n"
                "tree->setAccessibleName(\"Folders\");\n"
                "tree->expandAll();"),
            [folderColor, fileColor](QWidget* parent) {
                auto* tree = flatPreviewSurface(new TreeView(parent));
                tree->setHeaderHidden(true);
                tree->setFixedHeight(252);
                tree->setAccessibleName(QStringLiteral("Folders"));
                tree->setItemDelegate(
                    new TreeRowDelegate(static_cast<fluent::FluentElement*>(tree), rowHeight, tree, tree));

                auto* model = makeFolderTreeModel(tree, folderColor, fileColor);
                tree->setModel(model);
                tree->expandAll();
                tree->setSelectedItem(model->index(0, 0));
                return tree;
            }),
        makeSample(
            QStringLiteral("tree-view-column-headers"), QStringLiteral("Column headers"),
            QStringLiteral("Resize the Name column or toggle the column headers. When they are hidden, "
                           "the first row sits directly below the external Files heading."),
            QStringLiteral(R"cpp(auto* group = new QWidget(this);
auto* layout = new QVBoxLayout(group);
layout->setContentsMargins(0, 0, 0, 0);
layout->setSpacing(0);
layout->setAlignment(Qt::AlignTop);
layout->addWidget(new Label("Files", group));
auto* tree = new TreeView(group);
tree->setBackgroundVisible(false);
tree->setBorderVisible(false);
tree->setHeaderlessTopInset(0);
tree->setHeaderHidden(false);
tree->setAccessibleName("Files with column headers");
tree->setFixedHeight(220);
auto* model = new QStandardItemModel(tree);
model->setHorizontalHeaderLabels({"Name", "Size"});
auto* folder = new QStandardItem("Documents");
folder->appendRow({new QStandardItem("Report.txt"), new QStandardItem("12 KB")});
folder->appendRow({new QStandardItem("Notes.txt"), new QStandardItem("8 KB")});
model->appendRow({folder, new QStandardItem("Folder")});
tree->setModel(model);
tree->header()->setStretchLastSection(true);
tree->expandAll();
tree->resizeColumnToContents(0);
auto* toggle = new Button("Toggle column headers", group);
QObject::connect(toggle, &Button::clicked, tree, [tree] {
    tree->setHeaderHidden(!tree->isHeaderHidden());
});
layout->addWidget(tree);
layout->addSpacing(8);
layout->addWidget(toggle, 0, Qt::AlignLeading);)cpp"),
            [](QWidget* parent) {
                auto* group = new QWidget(parent);
                auto* layout = new QVBoxLayout(group);
                layout->setContentsMargins(0, 0, 0, 0);
                layout->setSpacing(0);
                layout->setAlignment(Qt::AlignTop);
                auto* heading = new fluent::textfields::Label(QStringLiteral("Files"), group);
                heading->setObjectName(QStringLiteral("externalTreeHeader"));
                layout->addWidget(heading);
                auto* tree = flatPreviewSurface(new TreeView(group));
                tree->setObjectName(QStringLiteral("treeColumnHeaders"));
                tree->setHeaderlessTopInset(0);
                tree->setHeaderHidden(false);
                tree->setAccessibleName(QStringLiteral("Files with column headers"));
                tree->setFixedHeight(220);
                auto* model = new QStandardItemModel(tree);
                model->setHorizontalHeaderLabels({QStringLiteral("Name"), QStringLiteral("Size")});
                auto* folder = new QStandardItem(QStringLiteral("Documents"));
                folder->appendRow(
                    {new QStandardItem(QStringLiteral("Report.txt")), new QStandardItem(QStringLiteral("12 KB"))});
                folder->appendRow(
                    {new QStandardItem(QStringLiteral("Notes.txt")), new QStandardItem(QStringLiteral("8 KB"))});
                model->appendRow({folder, new QStandardItem(QStringLiteral("Folder"))});
                tree->setModel(model);
                tree->header()->setStretchLastSection(true);
                tree->expandAll();
                tree->resizeColumnToContents(0);
                auto* toggle = new Button(QStringLiteral("Toggle column headers"), group);
                QObject::connect(toggle, &Button::clicked, tree, [tree] {
                    tree->setHeaderHidden(!tree->isHeaderHidden());
                });
                layout->addWidget(tree);
                layout->addSpacing(Spacing::Gap::Normal);
                layout->addWidget(toggle, 0, Qt::AlignLeading);
                return group;
            },
            true),
        [] {
            QFile source(QStringLiteral(":/app/samples/ProjectTreeSample.h"));
            source.open(QIODevice::ReadOnly);
            auto projects = makeSample(
                QStringLiteral("tree-view-projects"), QStringLiteral("Project tasks"),
                QStringLiteral(
                    "Adjust row density, grid lines and alternating rows. Turn on Editable and double-click "
                    "an Owner or Status cell to edit it. Click a column header to sort siblings."),
                QString::fromUtf8(source.readAll()),
                [](QWidget* parent) {
                    auto* panel = createProjectTree(parent);
                    flatPreviewSurface(panel->findChild<TreeView*>());
                    return panel;
                },
                true);
            projects.usageSnippet = QStringLiteral(
                "#include \"ProjectTreeSample.h\"\n\n"
                "auto* panel = fluent::gallery::createProjectTree(this);");
            projects.sourceFiles = {{QStringLiteral("ProjectTreeSample.h"), QStringLiteral("cpp"), projects.codeSnippet,
                projects.usageSnippet}};

            return projects;
        }(),
        makeSample(QStringLiteral("tree-view-checkboxes"), QStringLiteral("Checkable items"),
            QStringLiteral(
                "The delegate's checkbox mode shows a tri-state box on every row: ticking a parent cascades to its children, and editing a child rolls the parent up to checked / unchecked / partial."),
            QStringLiteral(
                "auto* tree = new TreeView(this);\n"
                "auto* d = new TreeRowDelegate(\n"
                "    themeHost, rowHeight, tree, tree);\n"
                "d->setCheckBoxVisible(true);\n"
                "tree->setItemDelegate(d);\n"
                "tree->setAccessibleName(\"Sync settings\");\n"
                "// clicks cascade down + roll the tri-state up"),
            [folderColor](QWidget* parent) {
                auto* tree = flatPreviewSurface(new TreeView(parent));
                tree->setHeaderHidden(true);
                tree->setFixedHeight(258);
                tree->setAccessibleName(QStringLiteral("Sync settings"));
                auto* delegate = new TreeRowDelegate(static_cast<fluent::FluentElement*>(tree), rowHeight, tree, tree);
                delegate->setCheckBoxVisible(true);
                tree->setItemDelegate(delegate);

                auto* model = new QStandardItemModel(tree);
                auto leaf = [](const QString& text, Qt::CheckState state, const QString& glyph, const QColor& color) {
                    auto* item = makeTreeItem(text, glyph, color);
                    item->setCheckable(true);
                    item->setCheckState(state);
                    return item;
                };
                auto group = [&](const QString& text, Qt::CheckState state) {
                    auto* node = makeTreeItem(text, Typography::Icons::Folder, folderColor);
                    node->setCheckable(true);
                    node->setCheckState(state);
                    return node;
                };

                auto* sync = group(QStringLiteral("Sync these settings"), Qt::PartiallyChecked);
                sync->appendRow(
                    leaf(QStringLiteral("Passwords"), Qt::Checked, Typography::Icons::Pin, QColor(0x49, 0x82, 0x05)));
                sync->appendRow(leaf(QStringLiteral("Bookmarks"), Qt::Checked, Typography::Icons::FavoriteStar,
                    QColor(0xCA, 0x50, 0x10)));
                sync->appendRow(leaf(QStringLiteral("History"), Qt::Unchecked, Typography::Icons::Calendar,
                    QColor(0x87, 0x64, 0xB8)));
                model->appendRow(sync);

                auto* notify = group(QStringLiteral("Notifications"), Qt::Checked);
                notify->appendRow(
                    leaf(QStringLiteral("Email"), Qt::Checked, Typography::Icons::Mail, QColor(0x00, 0x78, 0xD4)));
                notify->appendRow(leaf(QStringLiteral("Messages"), Qt::Checked, Typography::Icons::Message,
                    QColor(0x03, 0x83, 0x87)));
                model->appendRow(notify);

                auto* privacy = group(QStringLiteral("Privacy"), Qt::Unchecked);
                privacy->appendRow(leaf(QStringLiteral("Location"), Qt::Unchecked, Typography::Icons::MapPin,
                    QColor(0xD8, 0x3B, 0x01)));
                privacy->appendRow(
                    leaf(QStringLiteral("Camera"), Qt::Unchecked, Typography::Icons::Camera, QColor(0x2D, 0x7D, 0x9A)));
                privacy->appendRow(leaf(QStringLiteral("Microphone"), Qt::Unchecked, Typography::Icons::Microphone,
                    QColor(0x5C, 0x2D, 0x91)));
                model->appendRow(privacy);

                tree->setModel(model);
                tree->expandAll();
                return tree;
            }),
        makeSample(QStringLiteral("tree-view-reorder"), QStringLiteral("Drag to reorder"),
            QStringLiteral(
                "With reordering enabled, drag a row to a new spot among its siblings; the model updates and itemReordered fires with the source and destination."),
            QStringLiteral(
                "tree->setCanReorderItems(true);\n"
                "QObject::connect(tree, &TreeView::itemReordered,\n"
                "    [](const QModelIndex& srcParent, int srcRow,\n"
                "       const QModelIndex& dstParent, int dstRow) { /* ... */ });"),
            [folderColor, fileColor](QWidget* parent) {
                auto* tree = flatPreviewSurface(new TreeView(parent));
                tree->setHeaderHidden(true);
                tree->setFixedHeight(252);
                tree->setCanReorderItems(true);
                tree->setItemDelegate(
                    new TreeRowDelegate(static_cast<fluent::FluentElement*>(tree), rowHeight, tree, tree));

                auto* model = makeFolderTreeModel(tree, folderColor, fileColor);
                tree->setModel(model);
                tree->expandAll();
                return tree;
            }),
        makeSample(QStringLiteral("tree-view-indicator-motion"), QStringLiteral("Selection indicator motion"),
            QStringLiteral(
                "Selecting rows at different depths updates the indicator direction and hierarchy transition."),
            QStringLiteral(
                "tree->setAccessibleName(\"Folders and documents\");\n"
                "tree->setSelectionIndicatorVisible(true);\n"
                "tree->setIndicatorMotionAnimationEnabled(true);\n"
                "\n"
                "const QModelIndex parentIndex = model->index(0, 0);\n"
                "const QModelIndex childIndex = model->index(0, 0, parentIndex);\n"
                "const QModelIndex siblingIndex = model->index(1, 0, parentIndex);\n"
                "tree->setSelectedItem(parentIndex);\n"
                "\n"
                "auto bindTarget = [tree](Button* button, const QModelIndex& index) {\n"
                "    QObject::connect(button, &Button::clicked, tree,\n"
                "                     [tree, index] { tree->setSelectedItem(index); });\n"
                "};\n"
                "bindTarget(parentButton, parentIndex);\n"
                "bindTarget(childButton, childIndex);\n"
                "bindTarget(siblingButton, siblingIndex);\n"
                "\n"
                "auto updateStatus = [tree, status] { /* refresh transition label */ };\n"
                "QObject::connect(tree, &TreeView::indicatorHierarchyTransitionChanged,\n"
                "                 status, updateStatus);"),
            [folderColor, fileColor](QWidget* parent) {
                QWidget* group = verticalGroup(parent, 10);
                auto* tree = flatPreviewSurface(new TreeView(group));
                tree->setHeaderHidden(true);
                tree->setFixedHeight(238);
                tree->setAccessibleName(QStringLiteral("Folders and documents"));
                tree->setSelectionIndicatorVisible(true);
                tree->setIndicatorMotionAnimationEnabled(true);
                tree->setItemDelegate(
                    new TreeRowDelegate(static_cast<fluent::FluentElement*>(tree), rowHeight, tree, tree));

                auto* model = makeFolderTreeModel(tree, folderColor, fileColor);
                tree->setModel(model);
                tree->expandAll();
                const QModelIndex parentIndex = model->index(0, 0);
                const QModelIndex childIndex = model->index(0, 0, parentIndex);
                // Keep all three targets in the initial viewport (Budget is a sibling of Proposal)
                // so testing same-level indicator motion does not trigger an auto-scroll jump.
                // zh_CN: 三个动画目标均保持在初始视口内（Budget 与 Proposal 同级），避免演示同级过渡时触发自动滚动。
                const QModelIndex siblingIndex = model->index(1, 0, parentIndex);
                tree->setSelectedItem(parentIndex);

                QWidget* controls = horizontalGroup(group, 8);
                auto* parentButton = new Button(QStringLiteral("Parent"), controls);
                auto* childButton = new Button(QStringLiteral("Child"), controls);
                auto* siblingButton = new Button(QStringLiteral("Sibling"), controls);
                auto* status = makeStatusLabel(controls, QStringLiteral("Transition: none"));
                // Reserve width for the longest transition text so toggling labels does not resize the tree group.
                // zh_CN: 预留最长状态文案宽度，避免切换标签长度时带动左侧控件组和 TreeView 跳动。
                status->setText(QStringLiteral("Transition: same level"));
                status->setMinimumWidth(qMax(status->minimumWidth(), status->sizeHint().width()));
                status->setText(QStringLiteral("Transition: none"));
                controls->layout()->addWidget(parentButton);
                controls->layout()->addWidget(childButton);
                controls->layout()->addWidget(siblingButton);
                controls->layout()->addWidget(status);

                const auto transitionText = [tree]() {
                    switch (tree->indicatorHierarchyTransition()) {
                    case TreeView::IndicatorHierarchyTransition::Inward:
                        return QStringLiteral("inward");
                    case TreeView::IndicatorHierarchyTransition::Outward:
                        return QStringLiteral("outward");
                    case TreeView::IndicatorHierarchyTransition::SameLevel:
                        return QStringLiteral("same level");
                    case TreeView::IndicatorHierarchyTransition::None:
                        return QStringLiteral("none");
                    }
                    return QStringLiteral("none");
                };
                const auto updateStatus = [status, transitionText]() {
                    status->setText(QStringLiteral("Transition: %1").arg(transitionText()));
                };
                QObject::connect(parentButton, &Button::clicked, tree, [tree, parentIndex]() {
                    tree->setSelectedItem(parentIndex);
                });
                QObject::connect(childButton, &Button::clicked, tree, [tree, childIndex]() {
                    tree->setSelectedItem(childIndex);
                });
                QObject::connect(siblingButton, &Button::clicked, tree, [tree, siblingIndex]() {
                    tree->setSelectedItem(siblingIndex);
                });
                QObject::connect(tree, &TreeView::indicatorHierarchyTransitionChanged, status, updateStatus);
                updateStatus();

                group->layout()->addWidget(tree);
                group->layout()->addWidget(controls);
                return group;
            }),
        makeSample(QStringLiteral("tree-view-scroll-bounce"), QStringLiteral("Sticky folders and contained scrolling"),
            QStringLiteral(
                "Scroll past a folder to pin its name. Activate the pinned folder to return without changing selection."),
            QStringLiteral(
                "auto* tree = new TreeView(this);\n"
                "tree->setScrollChainingEnabled(false);\n"
                "tree->setOverscrollEnabled(true);\n"
                "tree->setStickyParentEnabled(true);\n"
                "tree->setModel(model);\n"
                "tree->expandAll();"),
            [folderColor, fileColor](QWidget* parent) {
                auto* tree = flatPreviewSurface(new TreeView(parent));
                tree->setHeaderHidden(true);
                tree->setFixedHeight(258);
                tree->setScrollChainingEnabled(false);
                tree->setOverscrollEnabled(true);
                tree->setAccessibleName(QStringLiteral("Folders and documents"));
                tree->setStickyParentEnabled(true);
                tree->setItemDelegate(
                    new TreeRowDelegate(static_cast<fluent::FluentElement*>(tree), rowHeight, tree, tree));

                auto* model = new QStandardItemModel(tree);
                for (int folderIndex = 0; folderIndex < 9; ++folderIndex) {
                    auto* folder = makeTreeItem(QStringLiteral("Folder %1").arg(folderIndex + 1),
                        Typography::Icons::Folder, folderColor);
                    for (int fileIndex = 0; fileIndex < 3; ++fileIndex) {
                        folder->appendRow(
                            makeTreeItem(QStringLiteral("Document %1.%2").arg(folderIndex + 1).arg(fileIndex + 1),
                                Typography::Icons::Document, fileColor));
                    }
                    model->appendRow(folder);
                }
                tree->setModel(model);
                tree->expandAll();
                tree->setSelectedItem(model->index(0, 0));
                return tree;
            }),
        [] {
            QFile copySource(QStringLiteral(":/app/samples/TreeCopySample.h"));
            copySource.open(QIODevice::ReadOnly);
            auto copy = makeSample(
                QStringLiteral("tree-view-copy"), QStringLiteral("Copy nested rows"),
                QStringLiteral(
                    "Shift-click to select rows across the tree. Right-click a cell to copy just its value "
                    "or the entire row. Copy with headers includes the column names."),
                QString::fromUtf8(copySource.readAll()),
                [](QWidget* parent) {
                    auto* panel = createTreeCopySample(parent);
                    flatPreviewSurface(panel->findChild<TreeView*>());
                    return panel;
                },
                true);
            copy.usageSnippet = QStringLiteral(
                "tree->setHeaderHidden(false);\n"
                "tree->setSelectionMode(fluent::collections::SelectionMode::Extended);\n"
                "tree->setCopyMenuEnabled(true);\n"
                "connect(copy, &QAbstractButton::clicked, tree, [tree] { tree->copySelection(true); });\n"
                "connect(tree, &fluent::collections::TreeView::copyCompleted, this, showCopyResult);");
            copy.sourceFiles = {
                {QStringLiteral("TreeCopySample.h"), QStringLiteral("cpp"), copy.codeSnippet, copy.usageSnippet}};
            return copy;
        }()};
}

} // namespace fluent::gallery::detail
