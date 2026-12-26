"""File entry, caller-owned file models, and actionable feedback."""
from textwrap import dedent
from .native_samples import register_source_samples


def _script(body):
    return (
        "import fluentqt\n"
        "from PySide6.QtCore import QFileInfo, Qt\n"
        "from PySide6.QtGui import QAction, QStandardItem, QStandardItemModel\n"
        "from PySide6.QtWidgets import QFileDialog, QHBoxLayout, QVBoxLayout, QWidget\n\n"
        + dedent(body).strip() + "\n"
    )


def file_queue_source_files(result):
    from .native_source_files import complete_sample_source_files
    return complete_sample_source_files(result, result.sample_id.replace("-", "_") + ".py")


_MODEL = '''
panel = QWidget(globals().get("gallery_parent"))
panel.setMaximumWidth(720)
layout = QVBoxLayout(panel)
layout.setContentsMargins(0, 0, 0, 0)
layout.setSpacing(12)
model = QStandardItemModel(panel)
roles = fluentqt.FileListView.DataRole
states = fluentqt.FileListView.Status
'''

_VIEW = '''
files = fluentqt.FileListView(panel)
files.setBackgroundVisible(False)
files.setBorderVisible(False)
files.setProperty("fluentPreserveParentSurface", True)
files.viewport().setProperty("fluentPreserveParentSurface", True)
files.setModel(model)
layout.addWidget(files)
actions = fluentqt.FlexLayout()
actions.setWrap(fluentqt.FlexLayout.Wrap.Wrap)
actions.setColumnGap(10)
actions.setRowGap(8)
'''

register_source_samples("file-drop-zone", ("FileDropZone", "FileListView", "Label"), {
    "file-drop-zone-workspace": ("panel", _script(_MODEL + '''
drop = fluentqt.FileDropZone(panel)
drop.setObjectName("fileDropZone")
drop.setDescription("Add documents, images or a ZIP archive.")
drop.setHintText("PDF, PNG, JPG, ZIP · Up to 20 MB each · 5 files")
layout.addWidget(drop)
summary = fluentqt.Label(panel)
summary.setObjectName("fileQueueSummary")
summary.setFluentTypography(fluentqt.FontRole.BodyStrong)
summary.setWordWrap(True)
layout.addWidget(summary)
''' + _VIEW + '''
files.setObjectName("selectedFiles")
files.setAccessibleName("Selected files")
files.setMinimumHeight(260)
demo = fluentqt.Button("Add sample batch", panel)
demo.setObjectName("fileQueueDemo")
retry = fluentqt.Button("Retry waiting", panel)
retry.setObjectName("fileQueueRetry")
remove = fluentqt.Button("Remove rejected", panel)
remove.setObjectName("fileQueueRemove")
remove.setFluentStyle(fluentqt.Button.ButtonStyle.Subtle)
for button in (demo, retry, remove):
    actions.addWidget(button)
layout.addLayout(actions)
size_role = Qt.ItemDataRole.UserRole + 100
capacity = 5
mib = 1024 * 1024
accepted = 0
waiting = 0

def refresh():
    rejected = model.rowCount() - accepted
    text = f"{accepted} accepted · {capacity - accepted} slots left · {rejected} rejected"
    summary.setText(text + (f" ({waiting} waiting)" if waiting else ""))
    retry.setEnabled(waiting > 0 and accepted < capacity)
    remove.setEnabled(rejected > 0)
    if not rejected:
        drop.clearError()
    elif waiting and accepted == capacity:
        drop.setErrorMessage("Remove an accepted file before retrying.")
    else:
        drop.setErrorMessage("Some files need attention. Check the list below.")

def accept(item):
    global accepted
    size = int(item.data(size_role))
    detail = f"{size / mib:.1f} MB"
    # Matching names and sizes are a hint. Keep both files.
    for row in range(model.rowCount()):
        other = model.item(row)
        if (other.data(roles.StatusRole) != states.Rejected
                and other.text() == item.text() and other.data(size_role) == size):
            detail += " · Possible duplicate"
            break
    item.setData(detail, roles.MetadataRole)
    item.setData(states.Ready, roles.StatusRole)
    item.setData(False, roles.RetryableRole)
    item.setData(1.0, roles.ProgressRole)
    accepted += 1

def add_file(name, size):
    global waiting
    item = QStandardItem(name)
    item.setData(size, size_role)
    reason = ""
    if QFileInfo(name).suffix().lower() not in ("pdf", "png", "jpg", "jpeg", "zip"):
        reason = "Unsupported file type"
    elif size > 20 * mib:
        reason = "File exceeds 20 MB"
    elif accepted == capacity:
        reason = "Remove an accepted file, then retry"
        item.setData(True, roles.RetryableRole)
        waiting += 1
    if reason:
        item.setData(reason, roles.MetadataRole)
        item.setData(states.Rejected, roles.StatusRole)
        item.setData(0.0, roles.ProgressRole)
    else:
        accept(item)
    model.appendRow(item)
    refresh()

def remove_file(index):
    global accepted, waiting
    if not index.isValid() or index.model() is not model:
        return
    if index.data(roles.StatusRole) != states.Rejected:
        accepted -= 1
    elif bool(index.data(roles.RetryableRole)):
        waiting -= 1
    model.removeRow(index.row())
    refresh()

def retry_file(index):
    global waiting
    if index.model() is model and index.data(roles.RetryableRole) and accepted < capacity:
        waiting -= 1
        accept(model.item(index.row()))
        refresh()

def retry_waiting():
    for row in range(model.rowCount()):
        if accepted == capacity:
            break
        retry_file(model.index(row, 0))

def remove_rejected():
    global waiting
    for row in reversed(range(model.rowCount())):
        if model.item(row).data(roles.StatusRole) == states.Rejected:
            model.removeRow(row)
    waiting = 0
    refresh()

def add_batch():
    add_file("brief.pdf", 2 * mib)
    add_file("notes.txt", 128)
    add_file("brief.pdf", 2 * mib)
    add_file("profile.jpg", mib)
    add_file("report.zip", 4 * mib)
    files.scrollToBottom()

def add_paths(paths):
    for path in paths:
        file = QFileInfo(path)
        if file.isFile():
            add_file(file.fileName(), file.size())

def browse():
    dialog = QFileDialog(panel, "Choose files")
    dialog.setAttribute(Qt.WidgetAttribute.WA_DeleteOnClose)
    dialog.setFileMode(QFileDialog.FileMode.ExistingFiles)
    dialog.setNameFilter("Documents (*.pdf *.png *.jpg *.jpeg *.zip)")
    dialog.filesSelected.connect(add_paths)
    dialog.open()
    panel._file_dialog = dialog

add_file("brand-guidelines.pdf", round(2.4 * mib))
add_file("product-shot.png", round(5.8 * mib))
upload = model.item(1)
upload.setData(states.Uploading, roles.StatusRole)
upload.setData("3.6 / 5.8 MB · Uploading", roles.MetadataRole)
upload.setData(0.62, roles.ProgressRole)
add_file("archive.zip", 28 * mib)
drop.clearError()
demo.clicked.connect(add_batch)
retry.clicked.connect(retry_waiting)
remove.clicked.connect(remove_rejected)
files.removeRequested.connect(remove_file)
files.retryRequested.connect(retry_file)
drop.filesDropped.connect(lambda urls: add_paths(url.toLocalFile() for url in urls))
drop.browseRequested.connect(browse)
''')),
    "file-drop-zone-states": ("panel", _script('''
        panel = QWidget()
        layout = QVBoxLayout(panel)
        layout.setContentsMargins(0, 0, 0, 0)
        layout.setSpacing(24)
        rejected = fluentqt.FileDropZone(panel)
        rejected.setObjectName("rejectedDropZone")
        rejected.setTitle("This file is too large")
        rejected.setBrowseText("Reset example")
        rejected.setErrorMessage("archive.zip is 28 MB. Choose a file under 20 MB.")
        def reset():
            rejected.clearError()
            rejected.setTitle("Drop files here")
        rejected.browseRequested.connect(reset)
        layout.addWidget(rejected)
        disabled = fluentqt.FileDropZone(panel)
        disabled.setObjectName("disabledDropZone")
        disabled.setTitle("File selection is unavailable")
        disabled.setDescription("You need permission to add files to this workspace.")
        disabled.setEnabled(False)
        layout.addWidget(disabled)
    ''')),
})

register_source_samples("file-list-view", ("FileListView", "Button"), {
    "file-list-view-basic": ("panel", _script(_MODEL + '''
def add_file(name, detail, state, progress):
    item = QStandardItem(name)
    item.setData(detail, roles.MetadataRole)
    item.setData(state, roles.StatusRole)
    item.setData(progress, roles.ProgressRole)
    item.setData(state == states.Rejected, roles.RetryableRole)
    model.appendRow(item)

add_file("brand-guidelines.pdf", "2.4 MB · Ready to use", states.Ready, 1.0)
add_file("product-shot.png", "3.6 / 5.8 MB · Uploading", states.Uploading, 0.62)
add_file("research-notes-for-the-autumn-product-release-and-accessibility-review.pdf",
         "Connection lost · Retry when you are ready", states.Rejected, 0.0)
add_file("icons.zip", "Timed out · Retry when you are ready", states.Rejected, 0.0)
''' + _VIEW + '''
files.setObjectName("fileList")
files.setAccessibleName("Transfer examples")
files.setMinimumHeight(288)
summary = fluentqt.Label(panel)
summary.setObjectName("transferSummary")
summary.setWordWrap(True)
layout.addWidget(summary)
retry_failed = fluentqt.Button("Retry failed", panel)
retry_failed.setObjectName("retryFailedTransfers")
actions.addWidget(retry_failed)
advance = fluentqt.Button("Advance example transfers", panel)
advance.setObjectName("advanceTransfer")
advance.setFluentStyle(fluentqt.Button.ButtonStyle.Subtle)
actions.addWidget(advance)
layout.addLayout(actions)

def refresh():
    uploading = failed = 0
    for row in range(model.rowCount()):
        item = model.item(row)
        uploading += item.data(roles.StatusRole) == states.Uploading
        failed += bool(item.data(roles.RetryableRole))
    retry_failed.setEnabled(failed > 0)
    advance.setEnabled(uploading > 0)
    summary.setText(f"{model.rowCount() - uploading - failed} ready · {uploading} uploading · {failed} failed")

def retry(index):
    if not index.data(roles.RetryableRole):
        return
    model.setData(index, states.Uploading, roles.StatusRole)
    model.setData(index, False, roles.RetryableRole)
    model.setData(index, "Reconnected · Uploading", roles.MetadataRole)
    model.setData(index, 0.0, roles.ProgressRole)

def retry_all():
    for row in range(model.rowCount()):
        retry(model.index(row, 0))
    refresh()

def advance_transfers():
    for row in range(model.rowCount()):
        index = model.index(row, 0)
        if index.data(roles.StatusRole) != states.Uploading:
            continue
        progress = min(1.0, float(index.data(roles.ProgressRole)) + 0.19)
        model.setData(index, progress, roles.ProgressRole)
        model.setData(index, "Ready to use" if progress >= 1 else "Uploading", roles.MetadataRole)
        if progress >= 1:
            model.setData(index, states.Ready, roles.StatusRole)
    refresh()

files.removeRequested.connect(lambda index: model.removeRow(index.row()))
model.rowsRemoved.connect(refresh)
files.retryRequested.connect(retry)
files.retryRequested.connect(refresh)
retry_failed.clicked.connect(retry_all)
advance.clicked.connect(advance_transfers)
refresh()
''')),
})

register_source_samples("toast", ("Toast", "Button", "Card"), {
    "toast-feedback": ("panel", _script('''
        panel = QWidget()
        layout = QVBoxLayout(panel)
        layout.setContentsMargins(0, 0, 0, 0)
        layout.setSpacing(12)
        retry = QAction("Try again", panel)
        retry.triggered.connect(lambda: fluentqt.Toast.showToast(
            panel, "Ready to retry", fluentqt.Toast.Severity.Success, 2200,
            fluentqt.Toast.Placement.TopEnd))
        review = QAction("Review file", panel)
        review.triggered.connect(lambda: fluentqt.Toast.showToast(
            panel, "Choose a file under 20 MB", fluentqt.Toast.Severity.Informational,
            3500, fluentqt.Toast.Placement.TopEnd))
        card = fluentqt.Card(panel)
        card.setAppearance(fluentqt.Card.Appearance.Canvas)
        buttons = QHBoxLayout(card)
        buttons.setContentsMargins(16, 14, 16, 14)
        buttons.setSpacing(8)
        panel._feedback_toast = None
        severity = fluentqt.Toast.Severity

        def show_feedback(kind):
            if panel._feedback_toast is not None:
                panel._feedback_toast.dismiss()
            toast = fluentqt.Toast(panel)
            toast.setObjectName("feedbackToast")
            toast.setDuration(5500)
            toast.setPlacement(fluentqt.Toast.Placement.TopEnd)
            toast.setClosable(True)
            toast.setPauseOnHoverEnabled(True)
            if kind in (0, 1):
                toast.setSeverity(severity.Success if kind == 0 else severity.Informational)
                toast.setMessage("Changes saved" if kind == 0 else "Link copied")
            elif kind == 2:
                toast.setSeverity(fluentqt.Toast.Severity.Warning)
                toast.setTitle("One file needs attention")
                toast.setMessage("archive.zip exceeds the 20 MB limit. The other files can continue.")
                toast.setAction(review)
            else:
                toast.setSeverity(fluentqt.Toast.Severity.Error)
                toast.setTitle("Upload interrupted")
                toast.setMessage("Your connection was lost. Try again to resume product-shot.png.")
                toast.setAction(retry)
            def dismissed():
                if panel._feedback_toast is toast:
                    panel._feedback_toast = None
                toast.deleteLater()
            toast.dismissed.connect(dismissed)
            panel.destroyed.connect(toast.deleteLater)
            toast.present(panel)
            panel._feedback_toast = toast

        for i, label in enumerate(("Saved", "Copied", "Warning", "Error")):
            button = fluentqt.Button(label, card)
            button.setObjectName(f"feedback{i}")
            button.clicked.connect(lambda checked=False, i=i: show_feedback(i))
            buttons.addWidget(button)
        layout.addWidget(card, 0, Qt.AlignmentFlag.AlignCenter)
    ''')),
})
