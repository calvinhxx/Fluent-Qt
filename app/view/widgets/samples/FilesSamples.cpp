#include "FilesSamples.h"
#include "FileQueueSample.h"
#include "FileTransferSample.h"
#include "SampleBuilders.h"
#include "platform/GalleryPlatform.h"
#include <QFile>

namespace fluent::gallery {
using basicinput::FileDropZone;
using samples::makeSample;

QVector<GallerySample> fileDropZoneSamples()
{
    QFile source(QStringLiteral(":/app/samples/FileQueueSample.h"));
    source.open(QIODevice::ReadOnly);
    auto queue = makeSample(
        QStringLiteral("file-drop-zone-workspace"), QStringLiteral("Add to your workspace"),
        QStringLiteral(
            "Try a mixed batch or choose your own files. A matching name and size marks a possible "
            "duplicate. Remove a file to free a slot, then retry waiting files. No uploads are made."),
        QString::fromUtf8(source.readAll()),
        [](QWidget* parent) { return new FileQueueSample(parent, platform::chooseFiles); }, true);
    queue.usageSnippet = QStringLiteral(
        "#include \"FileQueueSample.h\"\n\n"
        "// The host picker calls selected(name, bytes) for each file while its context is alive.\n"
        "auto* panel = new fluent::gallery::FileQueueSample(this, platform::chooseFiles);");
    queue.sourceFiles = {
        {QStringLiteral("FileQueueSample.h"), QStringLiteral("cpp"), queue.codeSnippet, queue.usageSnippet}};
    return {
        queue,
        makeSample(
            QStringLiteral("file-drop-zone-states"), QStringLiteral("Clear next steps"),
            QStringLiteral("Errors explain how to continue. File selection can be disabled without "
                           "changing its layout."),
            QStringLiteral(
                "auto* panel = new QWidget(this);\n"
                "auto* layout = new QVBoxLayout(panel);\n"
                "layout->setContentsMargins(0, 0, 0, 0);\n"
                "layout->setSpacing(24);\n"
                "auto* rejected = new FileDropZone(panel);\n"
                "rejected->setObjectName(\"rejectedDropZone\");\n"
                "rejected->setTitle(\"This file is too large\");\n"
                "rejected->setBrowseText(\"Reset example\");\n"
                "rejected->setErrorMessage(\"archive.zip is 28 MB. Choose a file under 20 MB.\");\n"
                "QObject::connect(rejected, &FileDropZone::browseRequested, rejected, [rejected]() "
                "{\n"
                "    rejected->clearError();\n"
                "    rejected->setTitle(\"Drop files here\");\n"
                "});\n"
                "layout->addWidget(rejected);\n"
                "auto* disabled = new FileDropZone(panel);\n"
                "disabled->setObjectName(\"disabledDropZone\");\n"
                "disabled->setTitle(\"File selection is unavailable\");\n"
                "disabled->setDescription(\"You need permission to add files to this "
                "workspace.\");\n"
                "disabled->setEnabled(false);\n"
                "layout->addWidget(disabled);"),
            [](QWidget* parent) {
                auto* panel = new QWidget(parent);
                auto* layout = new QVBoxLayout(panel);
                layout->setContentsMargins(0, 0, 0, 0);
                layout->setSpacing(24);
                auto* rejected = new FileDropZone(panel);
                rejected->setObjectName("rejectedDropZone");
                rejected->setTitle("This file is too large");
                rejected->setBrowseText("Reset example");
                rejected->setErrorMessage("archive.zip is 28 MB. Choose a file under 20 MB.");
                QObject::connect(rejected, &FileDropZone::browseRequested, rejected, [rejected]() {
                    rejected->clearError();
                    rejected->setTitle("Drop files here");
                });
                layout->addWidget(rejected);
                auto* disabled = new FileDropZone(panel);
                disabled->setObjectName("disabledDropZone");
                disabled->setTitle("File selection is unavailable");
                disabled->setDescription("You need permission to add files to this workspace.");
                disabled->setEnabled(false);
                layout->addWidget(disabled);
                return panel;
            },
            true),
    };
}
QVector<GallerySample> fileListViewSamples()
{
    QFile source(QStringLiteral(":/app/samples/FileTransferSample.h"));
    source.open(QIODevice::ReadOnly);
    auto sample = makeSample(QStringLiteral("file-list-view-basic"), QStringLiteral("Files and progress"),
        QStringLiteral(
            "Retry one failed transfer or all failed transfers. Advance the simulation to see progress "
            "without restarting successful transfers."),
        QString::fromUtf8(source.readAll()), createFileTransfers, true);
    sample.usageSnippet = QStringLiteral(
        "#include \"FileTransferSample.h\"\n\nauto* panel = fluent::gallery::createFileTransfers(this);");
    sample.sourceFiles = {
        {QStringLiteral("FileTransferSample.h"), QStringLiteral("cpp"), sample.codeSnippet, sample.usageSnippet}};
    return {sample};
}

} // namespace fluent::gallery
