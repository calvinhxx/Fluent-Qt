"""Standalone Gallery ports for native collection controls."""

from __future__ import annotations

from textwrap import dedent

from .native_samples import _source, register_source_samples
from .native_samples_overlays import overlay_effects_source


def transfer_source_files(result):
    from .native_source_files import complete_sample_source_files
    return complete_sample_source_files(result, "member_transfer.py", root_name="root")


def data_grid_source_files(result):
    from .native_source_files import complete_sample_source_files
    return complete_sample_source_files(result, "data_grid_workspace.py", root_name="workspace")


def project_tree_source_files(result):
    from .native_source_files import complete_sample_source_files
    return complete_sample_source_files(result, "project_tree.py")


def collection_copy_source_files(result):
    from .native_source_files import complete_sample_source_files
    return complete_sample_source_files(result, result.sample_id.replace("-", "_") + ".py")


def data_grid_custom_cells_source_files(result):
    from .native_source_files import complete_sample_source_files
    return complete_sample_source_files(result, "data_grid_custom_cells.py", root_name="grid")


def data_grid_hierarchy_source_files(result):
    from .native_source_files import complete_sample_source_files
    return complete_sample_source_files(result, "data_grid_hierarchy.py")


def data_grid_options_source_files(result):
    from .native_source_files import complete_sample_source_files
    return complete_sample_source_files(result, "data_grid_options.py")


def data_grid_batch_source_files(result):
    from .native_source_files import complete_sample_source_files
    return complete_sample_source_files(result, "data_grid_batch.py")


def data_grid_order_totals_source_files(result):
    from .native_source_files import complete_sample_source_files
    return complete_sample_source_files(result, "data_grid_order_totals.py")


def _script(body: str, imports: str = "") -> str:
    prefix = "import fluentqt\n"
    if imports:
        prefix += imports.strip() + "\n"
    return prefix + "\n" + dedent(body).strip() + "\n"


class _SourceHelper(str):
    """Dedent the sample body appended to a reusable source helper."""

    def __add__(self, other: str) -> str:
        return super().__add__(dedent(other))


_WIDGETS = "from PySide6.QtWidgets import QHBoxLayout, QVBoxLayout, QWidget"
_MODEL_IMPORTS = (
    "from PySide6.QtCore import (QEvent, QItemSelectionModel, QMargins, "
    "QPersistentModelIndex, QRectF, QSize, QSizeF, Qt, QUrl, QUrlQuery)\n"
    "from PySide6.QtGui import (QColor, QFont, QFontMetricsF, QGuiApplication, "
    "QLinearGradient, QPainter, QPainterPath, QPen, QPixmap, QPixmapCache, QStandardItem, "
    "QStandardItemModel)\n"
    "from PySide6.QtNetwork import (QNetworkAccessManager, QNetworkReply, "
    "QNetworkRequest)\n"
    "from PySide6.QtWidgets import (QApplication, QHBoxLayout, QStyle, "
    "QStyledItemDelegate, QSizePolicy, QVBoxLayout, QWidget)\n"
    "from fluentqt_gallery.foundation_pages import (_theme_snapshot, _theme_tokens)"
)

_PAGE_HELPER = _SourceHelper(dedent(
    """
    def make_page(title, detail):
        page = QWidget()
        page_layout = QVBoxLayout(page)
        page_layout.setContentsMargins(18, 16, 18, 16)
        page_layout.addWidget(fluentqt.Label(title, page))
        description = fluentqt.Label(detail, page)
        description.setWordWrap(True)
        page_layout.addWidget(description)
        page_layout.addStretch()
        return page
    """
))

_GRADIENT_PANE_HELPER = _SourceHelper(dedent(
    """
    class GradientPane(QWidget):
        def __init__(self, caption, from_color, to_color, parent=None):
            super().__init__(parent)
            self._caption = caption
            self._from = QColor(from_color)
            self._to = QColor(to_color)
            self.setSizePolicy(
                QSizePolicy.Policy.Expanding,
                QSizePolicy.Policy.Expanding,
            )
            self.setMinimumSize(64, 48)

        def paintEvent(self, event):
            del event
            painter = QPainter(self)
            painter.setRenderHint(QPainter.RenderHint.Antialiasing)
            painter.setRenderHint(QPainter.RenderHint.TextAntialiasing)
            surface = QRectF(self.rect()).adjusted(0.5, 0.5, -0.5, -0.5)
            gradient = QLinearGradient(surface.topLeft(), surface.bottomRight())
            gradient.setColorAt(0.0, self._from)
            gradient.setColorAt(1.0, self._to)
            path = QPainterPath()
            path.addRoundedRect(surface, 8.0, 8.0)
            painter.fillPath(path, gradient)

            font = QFont()
            font.setPixelSize(15)
            font.setWeight(QFont.Weight.DemiBold)
            painter.setFont(font)
            painter.setPen(QColor(255, 255, 255, 235))
            painter.drawText(surface, Qt.AlignmentFlag.AlignCenter, self._caption)


    def make_gradient_pane(caption, from_color, to_color, parent=None):
        return GradientPane(caption, from_color, to_color, parent)
    """
))

_GRADIENT_PHOTO_HELPER = _SourceHelper(dedent(
    """
    def make_canvas(size):
        screen = QGuiApplication.primaryScreen()
        dpr = max(1.0, float(screen.devicePixelRatio()) if screen else 1.0)
        pixel_size = QSize(
            max(1, int(size.width() * dpr + 0.5)),
            max(1, int(size.height() * dpr + 0.5)),
        )
        pixmap = QPixmap(pixel_size)
        pixmap.setDevicePixelRatio(dpr)
        pixmap.fill(Qt.GlobalColor.transparent)
        return pixmap


    def make_gradient_photo(size, from_color, to_color, caption):
        pixmap = make_canvas(size)
        painter = QPainter(pixmap)
        painter.setRenderHint(QPainter.RenderHint.Antialiasing)
        painter.setRenderHint(QPainter.RenderHint.TextAntialiasing)
        surface = QRectF(0.0, 0.0, size.width(), size.height())
        gradient = QLinearGradient(surface.topLeft(), surface.bottomRight())
        gradient.setColorAt(0.0, QColor(from_color))
        gradient.setColorAt(1.0, QColor(to_color))
        path = QPainterPath()
        path.addRoundedRect(surface, 8.0, 8.0)
        painter.fillPath(path, gradient)
        if caption:
            font = QFont()
            font.setPixelSize(15)
            font.setWeight(QFont.Weight.DemiBold)
            painter.setFont(font)
            painter.setPen(QColor(255, 255, 255, 230))
            painter.drawText(
                surface.adjusted(16.0, 12.0, -16.0, -12.0),
                Qt.AlignmentFlag.AlignLeft | Qt.AlignmentFlag.AlignBottom,
                caption,
            )
        painter.end()
        return pixmap
    """
))

_GRADIENT_IMPORTS = (
    "from PySide6.QtCore import QRectF, Qt\n"
    "from PySide6.QtGui import QColor, QFont, QLinearGradient, QPainter, QPainterPath\n"
    "from PySide6.QtWidgets import QHBoxLayout, QSizePolicy, QVBoxLayout, QWidget"
)
_GRADIENT_PHOTO_IMPORTS = (
    "from PySide6.QtCore import QRectF, QSize, Qt\n"
    "from PySide6.QtGui import (QColor, QFont, QGuiApplication, QLinearGradient, "
    "QPainter, QPainterPath, QPixmap)\n"
    "from PySide6.QtWidgets import QLabel"
)

_FLAT_MODEL_HELPER = _SourceHelper(dedent(
    """
    def make_model(labels, parent=None):
        model = QStandardItemModel(parent)
        for text in labels:
            item = QStandardItem(text)
            item.setEditable(False)
            model.appendRow(item)
        return model
    """
))

_DATA_GRID_IMPORTS = (
    "from PySide6.QtCore import (QAbstractTableModel, QItemSelectionModel, "
    "QModelIndex, QRectF, Qt)\n"
    "from PySide6.QtGui import QFont, QFontDatabase, QPainter, QPen, QStandardItem, QStandardItemModel\n"
    "from PySide6.QtWidgets import QAbstractItemView, QStyledItemDelegate\n"
    "from fluentqt_gallery.foundation_pages import _theme_snapshot, _theme_tokens"
)
_DATA_GRID_TEMPLATE_IMPORTS = (
    "from math import cos, pi, sin\n"
    "from PySide6.QtCore import (QEvent, QModelIndex, QPointF, QRect, QRectF, QSize, "
    "QSortFilterProxyModel, Qt)\n"
    "from PySide6.QtGui import (QFont, QFontMetrics, QPainter, QPainterPath, "
    "QPen, QStandardItem, QStandardItemModel)\n"
    "from PySide6.QtWidgets import QAbstractItemView, QStyledItemDelegate"
)
_DATA_GRID_ADVANCED_IMPORTS = (
    "from PySide6.QtCore import QAbstractTableModel, QModelIndex, Qt\n"
    "from PySide6.QtWidgets import QAbstractItemView, QHBoxLayout, QVBoxLayout, QWidget"
)
_DATA_GRID_ORDER_TOTALS_IMPORTS = (
    "from math import isfinite\n"
    "from PySide6.QtCore import QAbstractTableModel, QModelIndex, QSortFilterProxyModel, Qt\n"
    "from PySide6.QtGui import QFontDatabase\n"
    "from PySide6.QtWidgets import QAbstractItemView, QHBoxLayout, QVBoxLayout, QWidget"
)

_DATA_GRID_MODEL_HELPER = _SourceHelper(dedent(
    """
    class LargeDataGridModel(QAbstractTableModel):
        def __init__(self, parent):
            super().__init__(parent)
            self.number_font = QFontDatabase.systemFont(QFontDatabase.SystemFont.FixedFont)
            self.number_font.setPixelSize(parent.font().pixelSize())
            self.number_font.setStyleHint(QFont.StyleHint.Monospace)
            self.number_font.setFixedPitch(True)

        def rowCount(self, parent=QModelIndex()):
            return 0 if parent.isValid() else 100_000

        def columnCount(self, parent=QModelIndex()):
            return 0 if parent.isValid() else 5

        def data(self, index, role=Qt.ItemDataRole.DisplayRole):
            if not index.isValid():
                return None
            if (
                role == Qt.ItemDataRole.TextAlignmentRole
                and index.column() >= 3
            ):
                return Qt.AlignmentFlag.AlignRight | Qt.AlignmentFlag.AlignVCenter
            if role == Qt.ItemDataRole.FontRole and index.column() >= 3:
                return self.number_font
            if role != Qt.ItemDataRole.DisplayRole:
                return None
            row = index.row()
            values = (
                "Build {0:06d}".format(row + 1),
                "Runner {0}".format(row % 24 + 1),
                "Queued" if row % 7 == 0 else "Complete",
                "{0} s".format(18 + row % 83),
                "{0} MB".format(42 + row % 900),
            )
            return values[index.column()]

        def headerData(self, section, orientation, role):
            if (role == Qt.ItemDataRole.TextAlignmentRole
                    and orientation == Qt.Orientation.Horizontal and section >= 3):
                return Qt.AlignmentFlag.AlignRight | Qt.AlignmentFlag.AlignVCenter
            if role != Qt.ItemDataRole.DisplayRole:
                return None
            if orientation == Qt.Orientation.Vertical:
                return section + 1
            headers = ("Build", "Runner", "Status", "Duration", "Artifacts")
            return headers[section] if 0 <= section < len(headers) else None

        def flags(self, index):
            if not index.isValid():
                return Qt.ItemFlag.NoItemFlags
            return Qt.ItemFlag.ItemIsEnabled | Qt.ItemFlag.ItemIsSelectable


    def make_project_data_grid_model(parent, editable):
        model = QStandardItemModel(parent)
        model.setHorizontalHeaderLabels(
            ("Project", "Owner", "Status", "Priority")
        )
        model.setHeaderData(3, Qt.Orientation.Horizontal,
            int(Qt.AlignmentFlag.AlignRight | Qt.AlignmentFlag.AlignVCenter), Qt.ItemDataRole.TextAlignmentRole)
        projects = (
            "Aurora", "Beacon", "Canvas", "Delta",
            "Ember", "Fjord", "Grove", "Harbor",
        )
        owners = ("Maya", "Noah", "Priya", "Riley")
        for row, project in enumerate(projects):
            items = [
                QStandardItem(project),
                QStandardItem(owners[row % len(owners)]),
                QStandardItem("Review" if row % 3 == 0 else "Active"),
                QStandardItem(str(row % 4 + 1)),
            ]
            for item in items:
                item.setEditable(editable)
            items[-1].setTextAlignment(
                Qt.AlignmentFlag.AlignRight | Qt.AlignmentFlag.AlignVCenter
            )
            model.appendRow(items)
        return model
    """
))

_DATA_GRID_VALIDATION_HELPER = _SourceHelper(dedent(
    """
    DATA_GRID_VALIDATION_MESSAGE_ROLE = int(Qt.ItemDataRole.UserRole) + 420


    class ValidatingDataGridModel(QStandardItemModel):
        def setData(self, index, value, role=Qt.ItemDataRole.EditRole):
            if (
                role == Qt.ItemDataRole.EditRole
                and len(str(value).strip()) < 3
            ):
                QStandardItemModel.setData(
                    self,
                    index,
                    "Use at least 3 characters",
                    DATA_GRID_VALIDATION_MESSAGE_ROLE,
                )
                return False
            if role == Qt.ItemDataRole.EditRole:
                QStandardItemModel.setData(
                    self,
                    index,
                    None,
                    DATA_GRID_VALIDATION_MESSAGE_ROLE,
                )
            return QStandardItemModel.setData(self, index, value, role)


    class DataGridValidationDelegate(QStyledItemDelegate):
        def __init__(self, grid):
            super().__init__(grid)
            self._base_delegate = grid.itemDelegate()

        def createEditor(self, parent, option, index):
            return self._base_delegate.createEditor(parent, option, index)

        def updateEditorGeometry(self, editor, option, index):
            self._base_delegate.updateEditorGeometry(editor, option, index)

        def setEditorData(self, editor, index):
            self._base_delegate.setEditorData(editor, index)

        def setModelData(self, editor, model, index):
            self._base_delegate.setModelData(editor, model, index)

        def paint(self, painter, option, index):
            if self._base_delegate is not None:
                self._base_delegate.paint(painter, option, index)
            else:
                super().paint(painter, option, index)
            if not index.data(DATA_GRID_VALIDATION_MESSAGE_ROLE):
                return
            painter.save()
            painter.setRenderHint(QPainter.RenderHint.Antialiasing)
            painter.setBrush(Qt.BrushStyle.NoBrush)
            tokens = _theme_snapshot(self)
            painter.setPen(QPen(tokens["colors"]["systemCritical"], 1.5))
            line = QRectF(option.rect).adjusted(4.5, 2.5, -4.5, -2.5)
            painter.drawLine(line.bottomLeft(), line.bottomRight())
            painter.restore()
    """
))

_DATA_GRID_TEMPLATE_HELPER = _SourceHelper(dedent(
    """
    class TemplateDataGridModel(QStandardItemModel):
        SORT_ROLE = int(Qt.ItemDataRole.UserRole) + 430
        SUBTITLE_ROLE = int(Qt.ItemDataRole.UserRole) + 431
        INITIALS_ROLE = int(Qt.ItemDataRole.UserRole) + 432
        STATUS_ROLE = int(Qt.ItemDataRole.UserRole) + 433
        VALUE_ROLE = int(Qt.ItemDataRole.UserRole) + 434
        RATING_ROLE = int(Qt.ItemDataRole.UserRole) + 435

        def __init__(self, parent=None):
            super().__init__(parent)
            self.setHorizontalHeaderLabels(("ID", "Item", "Status", "Value", "Rating"))
            entries = (
                (1, "Item 1", "Alpha", "I1", "Active", 25, 1),
                (2, "Item 2", "Beta", "I2", "Paused", 80, 2),
                (3, "Item 3", "Gamma", "I3", "Active", 50, 3),
                (4, "Item 4", "Alpha", "I4", "Paused", 100, 4),
                (5, "Item 5", "Beta", "I5", "Active", 10, 5),
            )
            for row_id, title, subtitle, initials, status, value, rating in entries:
                id_item = QStandardItem(str(row_id))
                id_item.setData(row_id, self.SORT_ROLE)
                id_item.setTextAlignment(
                    Qt.AlignmentFlag.AlignRight | Qt.AlignmentFlag.AlignVCenter
                )
                id_item.setEditable(False)

                item_cell = QStandardItem()
                item_cell.setData(title, self.SORT_ROLE)
                item_cell.setData(subtitle, self.SUBTITLE_ROLE)
                item_cell.setData(initials, self.INITIALS_ROLE)
                item_cell.setData(
                    f"{title}, {subtitle}", Qt.ItemDataRole.AccessibleTextRole
                )
                item_cell.setEditable(False)

                status_cell = QStandardItem()
                status_cell.setData(status, self.SORT_ROLE)
                status_cell.setData(status, self.STATUS_ROLE)
                status_cell.setData(status, Qt.ItemDataRole.AccessibleTextRole)
                status_cell.setEditable(False)

                value_cell = QStandardItem()
                value_cell.setData(value, self.SORT_ROLE)
                value_cell.setData(value, self.VALUE_ROLE)
                value_cell.setData(f"{value}%", Qt.ItemDataRole.AccessibleTextRole)
                value_cell.setEditable(False)

                rating_cell = QStandardItem()
                rating_cell.setData(rating, self.SORT_ROLE)
                rating_cell.setData(rating, self.RATING_ROLE)
                rating_cell.setData(
                    f"{rating} of 5 stars", Qt.ItemDataRole.AccessibleTextRole
                )
                rating_cell.setEditable(False)

                self.appendRow([id_item, item_cell, status_cell, value_cell, rating_cell])


    class DataGridTemplateDelegate(QStyledItemDelegate):
        def __init__(self, grid):
            super().__init__(grid)
            self._grid = grid
            self._base_delegate = grid.itemDelegate()
            self._colors = None
            self._viewport = grid.viewport()
            self._viewport.installEventFilter(self)
            self._star = QPainterPath()
            for point in range(10):
                radius = 6.5 if point % 2 == 0 else 2.8
                angle = -pi / 2.0 + point * pi / 5.0
                pos = QPointF(radius * cos(angle), radius * sin(angle))
                if point == 0:
                    self._star.moveTo(pos)
                else:
                    self._star.lineTo(pos)
            self._star.closeSubpath()

        def eventFilter(self, watched, event):
            if watched is self._viewport:
                if event.type() == QEvent.Type.Paint:
                    self._colors = None
                return False
            return super().eventFilter(watched, event)

        def sizeHint(self, option, index):
            hint = (
                self._base_delegate.sizeHint(option, index)
                if self._base_delegate is not None
                else super().sizeHint(option, index)
            )
            hint.setHeight(max(hint.height(), 48))
            return hint

        def paint(self, painter, option, index):
            if self._base_delegate is not None:
                self._base_delegate.paint(painter, option, index)
            else:
                super().paint(painter, option, index)
            if not index.isValid() or index.column() == 0:
                return
            if self._colors is None:
                self._colors = fluentqt.widget_theme_tokens(self._grid).colors
                self._body = fluentqt.font_for_role(fluentqt.FontRole.Body, self._grid)
                self._caption = fluentqt.font_for_role(fluentqt.FontRole.Caption, self._grid)
                self._title = QFont(self._body)
                self._title.setWeight(QFont.Weight.DemiBold)
                self._initials = QFont(self._caption)
                self._initials.setWeight(QFont.Weight.DemiBold)
            colors = self._colors
            rect = option.rect.adjusted(10, 4, -10, -4)
            painter.save()
            painter.setRenderHint(QPainter.RenderHint.Antialiasing, True)
            painter.setRenderHint(QPainter.RenderHint.TextAntialiasing, True)
            col = index.column()
            if col == 1:
                title = str(index.data(TemplateDataGridModel.SORT_ROLE) or "")
                subtitle = str(index.data(TemplateDataGridModel.SUBTITLE_ROLE) or "")
                initials = str(index.data(TemplateDataGridModel.INITIALS_ROLE) or "")
                avatar = QRectF(rect.left(), rect.center().y() - 14.0, 28.0, 28.0)
                painter.setBrush(colors["controlSecondary"])
                painter.setPen(QPen(colors["strokeDefault"], 1.0))
                painter.drawEllipse(avatar)
                painter.setFont(self._initials)
                painter.setPen(colors["textPrimary"])
                painter.drawText(avatar, Qt.AlignmentFlag.AlignCenter, initials)
                text_x = rect.left() + 38
                text_w = max(0, rect.right() - text_x + 1)
                painter.setFont(self._title)
                painter.drawText(
                    QRect(text_x, rect.top() + 2, text_w, 18),
                    Qt.AlignmentFlag.AlignLeft | Qt.AlignmentFlag.AlignBottom,
                    QFontMetrics(self._title).elidedText(
                        title, Qt.TextElideMode.ElideRight, text_w
                    ),
                )
                painter.setFont(self._caption)
                painter.setPen(colors["textSecondary"])
                painter.drawText(
                    QRect(text_x, rect.top() + 20, text_w, 16),
                    Qt.AlignmentFlag.AlignLeft | Qt.AlignmentFlag.AlignTop,
                    QFontMetrics(self._caption).elidedText(
                        subtitle, Qt.TextElideMode.ElideRight, text_w
                    ),
                )
            elif col == 2:
                status = str(index.data(TemplateDataGridModel.STATUS_ROLE) or "")
                badge = QRectF(rect.left(), option.rect.center().y() - 11.0, 62.0, 22.0)
                painter.setBrush(colors["controlSecondary"])
                painter.setPen(QPen(colors["strokeDefault"], 1.0))
                painter.drawRoundedRect(badge, 4.0, 4.0)
                painter.setFont(self._caption)
                painter.setPen(colors["textPrimary"])
                painter.drawText(badge, Qt.AlignmentFlag.AlignCenter, status)
            elif col == 3:
                value = max(0, min(100, int(index.data(TemplateDataGridModel.VALUE_ROLE) or 0)))
                track_w = max(40, rect.width() - 36)
                track_y = option.rect.center().y() - 2.0
                painter.setPen(Qt.PenStyle.NoPen)
                painter.setBrush(colors["strokeDivider"])
                painter.drawRoundedRect(QRectF(rect.left(), track_y, track_w, 4.0), 2.0, 2.0)
                if value > 0:
                    painter.setBrush(colors["accentDefault"])
                    painter.drawRoundedRect(
                        QRectF(rect.left(), track_y, track_w * value / 100.0, 4.0), 2.0, 2.0
                    )
                painter.setFont(self._body)
                painter.setPen(colors["textPrimary"])
                painter.drawText(
                    QRect(rect.right() - 30, rect.top(), 30, rect.height()),
                    Qt.AlignmentFlag.AlignRight | Qt.AlignmentFlag.AlignVCenter,
                    str(value),
                )
            elif col == 4:
                rating = max(0, min(5, int(index.data(TemplateDataGridModel.RATING_ROLE) or 0)))
                painter.translate(rect.left() + 7.0, option.rect.center().y())
                for idx in range(5):
                    if idx < rating:
                        painter.setPen(Qt.PenStyle.NoPen)
                        painter.setBrush(colors["accentDefault"])
                    else:
                        painter.setPen(
                            QPen(
                                colors["textTertiary"],
                                1.2,
                                Qt.PenStyle.SolidLine,
                                Qt.PenCapStyle.RoundCap,
                                Qt.PenJoinStyle.RoundJoin,
                            )
                        )
                        painter.setBrush(Qt.BrushStyle.NoBrush)
                    painter.drawPath(self._star)
                    painter.translate(18.0, 0)
            painter.restore()
    """
))

_DATA_GRID_ADVANCED_MODEL_HELPER = _SourceHelper(dedent(
    """
    class AdvancedDataGridModel(QAbstractTableModel):
        _CATEGORIES = ("Alpha", "Beta", "Gamma")
        _VALUES = (25, 80, 50, 100, 10)
        _HEADERS = ("ID", "Name", "Category", "Value")

        def __init__(self, parent=None):
            super().__init__(parent)
            self._empty = False
            self._overrides = {}

        def rowCount(self, parent=QModelIndex()):
            return 0 if parent.isValid() or self._empty else 1000

        def columnCount(self, parent=QModelIndex()):
            return 0 if parent.isValid() else 4

        def flags(self, index):
            if not index.isValid():
                return Qt.ItemFlag.NoItemFlags
            base = Qt.ItemFlag.ItemIsEnabled | Qt.ItemFlag.ItemIsSelectable
            if index.column() in (1, 2):
                base |= Qt.ItemFlag.ItemIsEditable
            return base

        def data(self, index, role=Qt.ItemDataRole.DisplayRole):
            if not index.isValid() or self._empty or not (0 <= index.row() < 1000):
                return None
            if role == Qt.ItemDataRole.TextAlignmentRole and index.column() in (0, 3):
                return int(Qt.AlignmentFlag.AlignRight | Qt.AlignmentFlag.AlignVCenter)
            if role not in (Qt.ItemDataRole.DisplayRole, Qt.ItemDataRole.EditRole):
                return None
            key = (index.row(), index.column())
            if key in self._overrides:
                return self._overrides[key]
            if index.column() == 0:
                return str(index.row() + 1)
            if index.column() == 1:
                return f"Item {index.row() + 1}"
            if index.column() == 2:
                return self._CATEGORIES[index.row() % 3]
            return self._VALUES[index.row() % 5]

        def setData(self, index, value, role=Qt.ItemDataRole.EditRole):
            if (
                not index.isValid()
                or role != Qt.ItemDataRole.EditRole
                or index.column() not in (1, 2)
            ):
                return False
            self._overrides[(index.row(), index.column())] = str(value)
            self.dataChanged.emit(
                index,
                index,
                [Qt.ItemDataRole.DisplayRole, Qt.ItemDataRole.EditRole],
            )
            return True

        def headerData(self, section, orientation, role=Qt.ItemDataRole.DisplayRole):
            if role != Qt.ItemDataRole.DisplayRole:
                return None
            if orientation == Qt.Orientation.Horizontal:
                return self._HEADERS[section] if 0 <= section < 4 else None
            return str(section + 1)

        def setEmpty(self, empty):
            empty = bool(empty)
            if self._empty == empty:
                return
            self.beginResetModel()
            self._empty = empty
            self.endResetModel()
    """
))

_DATA_GRID_ORDER_TOTALS_HELPER = _SourceHelper(dedent(
    """
    class OrderLinesModel(QAbstractTableModel):
        SORT_ROLE = int(Qt.ItemDataRole.UserRole) + 1
        MAX_CENTS = (1 << 63) - 1
        _HEADERS = ("Item", "Unit Price", "Quantity", "Amount")

        def __init__(self, parent=None):
            super().__init__(parent)
            self._rows = []
            self.reset_defaults()

        def rowCount(self, parent=QModelIndex()):
            return 0 if parent.isValid() else len(self._rows)

        def columnCount(self, parent=QModelIndex()):
            return 0 if parent.isValid() else 4

        def flags(self, index):
            if not index.isValid():
                return Qt.ItemFlag.NoItemFlags
            base = Qt.ItemFlag.ItemIsEnabled | Qt.ItemFlag.ItemIsSelectable
            if index.column() < 3:
                base |= Qt.ItemFlag.ItemIsEditable
            return base

        def data(self, index, role=Qt.ItemDataRole.DisplayRole):
            if not index.isValid() or not (0 <= index.row() < len(self._rows)):
                return None
            item, cents, quantity = self._rows[index.row()]
            amount = self.amount_cents(cents, quantity)
            col = index.column()
            if role == Qt.ItemDataRole.TextAlignmentRole and col >= 1:
                return int(Qt.AlignmentFlag.AlignRight | Qt.AlignmentFlag.AlignVCenter)
            if role == Qt.ItemDataRole.FontRole and col >= 1:
                return QFontDatabase.systemFont(QFontDatabase.SystemFont.FixedFont)
            if role == self.SORT_ROLE:
                return (item, cents, quantity, amount)[col]
            if role == Qt.ItemDataRole.EditRole:
                return (item, cents / 100, quantity)[col] if col < 3 else None
            if role == Qt.ItemDataRole.DisplayRole:
                if col == 0:
                    return item
                if col == 1:
                    return self._dollars(cents)
                if col == 2:
                    return quantity
                if col == 3:
                    return self._dollars(amount)
            return None

        def setData(self, index, value, role=Qt.ItemDataRole.EditRole):
            if not index.isValid() or role != Qt.ItemDataRole.EditRole:
                return False
            row = index.row()
            col = index.column()
            if not (0 <= row < len(self._rows)):
                return False
            item, cents, quantity = self._rows[row]
            if col == 0:
                text = str(value).strip()
                if not text or text == item:
                    return False
                self._rows[row][0] = text
                self.dataChanged.emit(index, index, [Qt.ItemDataRole.DisplayRole, Qt.ItemDataRole.EditRole, self.SORT_ROLE])
                return True
            try:
                number = float(value)
            except (TypeError, ValueError, OverflowError):
                return False
            if not isfinite(number) or number < 0:
                return False
            other_lines = self._total_cents - self.amount_cents(cents, quantity)
            if col == 1:
                price = f"{number:.2f}"
                if float(price) != number:
                    return False
                next_cents = int(price.replace(".", ""))
                if next_cents > self.MAX_CENTS or next_cents == cents:
                    return False
                cents = next_cents
            elif col == 2:
                if not number.is_integer() or number > (1 << 31) - 1 or number == quantity:
                    return False
                quantity = int(number)
            else:
                return False
            total = other_lines + self.amount_cents(cents, quantity)
            if total > self.MAX_CENTS:
                return False
            self._rows[row] = [item, cents, quantity]
            self._total_cents = total
            self.dataChanged.emit(index, self.index(row, 3), [Qt.ItemDataRole.DisplayRole, Qt.ItemDataRole.EditRole, self.SORT_ROLE])
            return True

        def headerData(self, section, orientation, role=Qt.ItemDataRole.DisplayRole):
            if orientation == Qt.Orientation.Horizontal and role == Qt.ItemDataRole.TextAlignmentRole and section >= 1:
                return int(Qt.AlignmentFlag.AlignRight | Qt.AlignmentFlag.AlignVCenter)
            if role != Qt.ItemDataRole.DisplayRole:
                return None
            if orientation == Qt.Orientation.Horizontal:
                return self._HEADERS[section] if 0 <= section < 4 else None
            return str(section + 1)

        def ensure_row_count(self, required_rows):
            if required_rows <= len(self._rows):
                return
            first = len(self._rows)
            last = required_rows - 1
            self.beginInsertRows(QModelIndex(), first, last)
            for row in range(first, last + 1):
                self._rows.append([f"Item {row + 1}", 0, 0])
            self.endInsertRows()

        def reset_defaults(self):
            self.beginResetModel()
            self._rows = [
                ["USB-C Dock", 14900, 1],
                ["Mechanical Keyboard", 12900, 2],
                ["Monitor Stand", 8900, 2],
                ["Braided Cable Kit", 1950, 4],
                ["Webcam Privacy Shield", 950, 5],
            ]
            self._total_cents = sum(self.amount_cents(cents, qty) for _, cents, qty in self._rows)
            self.endResetModel()

        @staticmethod
        def amount_cents(unit_cents, quantity):
            return unit_cents * quantity

        @staticmethod
        def _dollars(cents):
            return f"${cents // 100}.{cents % 100:02d}"

        def formatted_total(self):
            return self._dollars(self._total_cents)
    """
))

_PHOTO_MODEL_HELPER = _SourceHelper(dedent(
    """
    PHOTO_IMAGE_ROLE = int(Qt.ItemDataRole.UserRole) + 701
    PHOTO_SUBTITLE_ROLE = int(Qt.ItemDataRole.UserRole) + 702
    PHOTO_FROM_ROLE = int(Qt.ItemDataRole.UserRole) + 703
    PHOTO_TO_ROLE = int(Qt.ItemDataRole.UserRole) + 704


    class PhotoDelegate(QStyledItemDelegate):
        def __init__(self, parent=None, fixed_size=None, multiple=False):
            super().__init__(parent)
            self._grid_view = (
                parent if isinstance(parent, fluentqt.GridView) else None
            )
            self._fixed_size = fixed_size
            self._multiple = multiple

        def sizeHint(self, option, index):
            del option
            if self._grid_view is not None:
                return self._grid_view.gridSize()
            if self._fixed_size is not None:
                return self._fixed_size
            value = index.data(Qt.ItemDataRole.SizeHintRole)
            return value if isinstance(value, QSize) else QSize(160, 118)

        def paint(self, painter, option, index):
            if not index.isValid():
                return
            painter.save()
            painter.setRenderHint(QPainter.RenderHint.Antialiasing)
            painter.setRenderHint(QPainter.RenderHint.SmoothPixmapTransform)
            painter.setRenderHint(QPainter.RenderHint.TextAntialiasing)
            snapshot = _theme_snapshot(self)
            colors = snapshot["colors"]
            selected = bool(option.state & QStyle.StateFlag.State_Selected)
            hovered = bool(option.state & QStyle.StateFlag.State_MouseOver)
            enabled = bool(option.state & QStyle.StateFlag.State_Enabled)

            card = QRectF(option.rect).adjusted(2.0, 2.0, -2.0, -2.0)
            clip = QPainterPath()
            clip.addRoundedRect(card, 4.0, 4.0)
            painter.fillPath(clip, colors["bgLayerAlt"])

            pixmap = index.data(PHOTO_IMAGE_ROLE)
            if isinstance(pixmap, QPixmap) and not pixmap.isNull():
                painter.setClipPath(clip)
                source_dpr = max(1.0e-6, pixmap.devicePixelRatioF())
                source_size = QSizeF(pixmap.size()) / source_dpr
                scale = max(
                    card.width() / source_size.width(),
                    card.height() / source_size.height(),
                )
                visible = QSizeF(card.width() / scale, card.height() / scale)
                crop = QRectF(
                    (source_size.width() - visible.width()) * 0.5 * source_dpr,
                    (source_size.height() - visible.height()) * 0.5 * source_dpr,
                    visible.width() * source_dpr,
                    visible.height() * source_dpr,
                )
                painter.drawPixmap(card, pixmap, crop)
                if hovered:
                    painter.fillRect(card, QColor(255, 255, 255, 24))

                title = str(index.data(Qt.ItemDataRole.DisplayRole) or "")
                subtitle = str(index.data(PHOTO_SUBTITLE_ROLE) or "")
                title_font = QFont(option.font)
                title_font.setWeight(QFont.Weight.DemiBold)
                subtitle_font = QFont(option.font)
                if subtitle_font.pixelSize() > 0:
                    subtitle_font.setPixelSize(max(11, subtitle_font.pixelSize() - 2))
                elif subtitle_font.pointSizeF() > 0.0:
                    subtitle_font.setPointSizeF(max(8.0, subtitle_font.pointSizeF() - 1.0))
                title_metrics = QFontMetricsF(title_font)
                subtitle_metrics = QFontMetricsF(subtitle_font)
                gap = 0.0 if not subtitle else 1.0
                text_height = title_metrics.height()
                if subtitle:
                    text_height += subtitle_metrics.height() + gap
                bar_height = min(card.height(), max(48.0, text_height + 10.0))
                label_bar = QRectF(
                    card.left(), card.bottom() - bar_height, card.width(), bar_height
                )
                scrim = QLinearGradient(label_bar.topLeft(), label_bar.bottomLeft())
                scrim.setColorAt(0.0, QColor(0, 0, 0, 20))
                scrim.setColorAt(1.0, QColor(0, 0, 0, 150))
                painter.fillRect(label_bar, scrim)

                text_top = label_bar.top() + (label_bar.height() - text_height) / 2.0
                title_rect = QRectF(
                    label_bar.left() + 10.0,
                    text_top,
                    max(0.0, label_bar.width() - 20.0),
                    title_metrics.height(),
                )
                painter.setFont(title_font)
                painter.setPen(QColor(255, 255, 255, 240))
                painter.drawText(
                    title_rect,
                    Qt.AlignmentFlag.AlignLeft
                    | Qt.AlignmentFlag.AlignVCenter
                    | Qt.TextFlag.TextSingleLine,
                    title_metrics.elidedText(
                        title, Qt.TextElideMode.ElideRight, round(title_rect.width())
                    ),
                )
                if subtitle:
                    subtitle_rect = QRectF(
                        title_rect.left(),
                        title_rect.bottom() + gap,
                        title_rect.width(),
                        subtitle_metrics.height(),
                    )
                    painter.setFont(subtitle_font)
                    painter.setPen(QColor(255, 255, 255, 205))
                    painter.drawText(
                        subtitle_rect,
                        Qt.AlignmentFlag.AlignLeft
                        | Qt.AlignmentFlag.AlignVCenter
                        | Qt.TextFlag.TextSingleLine,
                        subtitle_metrics.elidedText(
                            subtitle,
                            Qt.TextElideMode.ElideRight,
                            round(subtitle_rect.width()),
                        ),
                    )
                painter.setClipping(False)

            painter.setBrush(Qt.BrushStyle.NoBrush)
            painter.setPen(
                QPen(
                    colors["accentDefault"] if selected else colors["strokeDefault"],
                    2.0 if selected else 1.0,
                )
            )
            painter.drawPath(clip)
            if self._grid_view is None and hovered and not selected:
                painter.setPen(QPen(colors["subtleSecondary"], 1.0))
                painter.drawPath(clip)
            if self._multiple:
                check = QRectF(card.right() - 29.0, card.top() + 7.0, 22.0, 22.0)
                if selected and enabled:
                    painter.setPen(Qt.PenStyle.NoPen)
                    painter.setBrush(colors["accentDefault"])
                    painter.drawEllipse(check)
                    check_font = QFont("FluentQt Icons")
                    check_font.setPixelSize(12)
                    painter.setFont(check_font)
                    painter.setPen(QColor("white"))
                    painter.drawText(check, Qt.AlignmentFlag.AlignCenter, "\ue73e")
                else:
                    painter.setPen(QPen(QColor(255, 255, 255, 200), 1.5))
                    painter.setBrush(QColor(0, 0, 0, 60))
                    painter.drawEllipse(check.adjusted(0.75, 0.75, -0.75, -0.75))
            painter.restore()


    def make_gradient_pixmap(size, from_color, to_color):
        screen = QGuiApplication.primaryScreen()
        dpr = max(1.0, screen.devicePixelRatio() if screen is not None else 1.0)
        physical_size = QSize(
            max(1, int(size.width() * dpr + 0.5)),
            max(1, int(size.height() * dpr + 0.5)),
        )
        pixmap = QPixmap(physical_size)
        pixmap.setDevicePixelRatio(dpr)
        pixmap.fill(Qt.GlobalColor.transparent)
        painter = QPainter(pixmap)
        painter.setRenderHint(QPainter.RenderHint.Antialiasing)
        painter.setRenderHint(QPainter.RenderHint.TextAntialiasing)
        gradient = QLinearGradient(0.0, 0.0, size.width(), size.height())
        gradient.setColorAt(0.0, QColor(from_color))
        gradient.setColorAt(1.0, QColor(to_color))
        path = QPainterPath()
        path.addRoundedRect(
            QRectF(0.0, 0.0, float(size.width()), float(size.height())),
            8.0,
            8.0,
        )
        painter.fillPath(path, gradient)
        painter.end()
        return pixmap


    def photo_url(photo, row):
        image_ids = (
            "photo-1500530855697-b586d89ba3ee",
            "photo-1470770841072-f978cf4d019e",
            "photo-1441974231531-c6227db76b6e",
            "photo-1470252649378-9c29740c9fa8",
            "photo-1506744038136-46273834b3fb",
            "photo-1472214103451-9374bd1c798e",
            "photo-1469474968028-56623f02e42e",
            "photo-1511818966892-d7d671e672a2",
            "photo-1497366754035-f200968a6e72",
        )
        size = photo[4]
        url = QUrl("https://images.unsplash.com/" + image_ids[row % len(image_ids)])
        query = QUrlQuery()
        query.addQueryItem("fm", "jpg")
        query.addQueryItem("fit", "crop")
        query.addQueryItem("w", str(size.width() * 2))
        query.addQueryItem("h", str(size.height() * 2))
        query.addQueryItem("q", "82")
        url.setQuery(query)
        return url


    def load_photo_network_images(model, photos, owner):
        manager = QNetworkAccessManager(owner)
        owner._gallery_photo_network_manager = manager
        owner._gallery_photo_network_pending = 0
        owner._gallery_photo_network_replies = []
        application = QApplication.instance()
        if (
            application is not None
            and application.property("fluentqtGalleryAutomated")
        ):
            return
        owner._gallery_photo_network_pending = len(photos)
        for row, photo in enumerate(photos):
            index = QPersistentModelIndex(model.index(row, 0))
            request = QNetworkRequest(photo_url(photo, row))
            request.setAttribute(
                QNetworkRequest.Attribute.RedirectPolicyAttribute,
                QNetworkRequest.RedirectPolicy.NoLessSafeRedirectPolicy,
            )
            request.setTransferTimeout(10000)
            request.setHeader(
                QNetworkRequest.KnownHeaders.UserAgentHeader,
                "Fluent-Qt Gallery/1.0",
            )
            reply = manager.get(request)
            owner._gallery_photo_network_replies.append(reply)

            def finished(current_reply=reply, current_index=index):
                try:
                    if (
                        current_reply.error()
                        != QNetworkReply.NetworkError.NoError
                        or not current_index.isValid()
                    ):
                        return
                    model.setData(current_index, current_reply.readAll(), PHOTO_IMAGE_ROLE)
                finally:
                    owner._gallery_photo_network_pending = max(
                        0, owner._gallery_photo_network_pending - 1
                    )
                    if current_reply in owner._gallery_photo_network_replies:
                        owner._gallery_photo_network_replies.remove(
                            current_reply
                        )
                    current_reply.deleteLater()

            reply.finished.connect(finished)


    class PhotoItem(QStandardItem):
        def __init__(self, title, size, first, last):
            super().__init__(title)
            self._size = QSize(size.width() * 2, size.height() * 2)
            self._colors = (first, last)
            self._fallback = f"fluentqt.gallery.gradient/{self._size.width()}/{self._size.height()}/{first}/{last}"
            self._cache_key = QPixmapCache.Key()
            self._decode_failed = False

        def data(self, role=Qt.ItemDataRole.UserRole + 1):
            if role != PHOTO_IMAGE_ROLE:
                return super().data(role)
            pixmap = QPixmap()
            if QPixmapCache.find(self._cache_key, pixmap):
                return pixmap
            source = super().data(role)
            if isinstance(source, QPixmap):
                return source
            if source and not self._decode_failed:
                if pixmap.loadFromData(source):
                    self._cache_key = QPixmapCache.insert(pixmap)
                    return pixmap
                self._decode_failed = True
            if not QPixmapCache.find(self._fallback, pixmap):
                pixmap = make_gradient_pixmap(self._size, *self._colors)
                QPixmapCache.insert(self._fallback, pixmap)
            return pixmap

        def setData(self, value, role=Qt.ItemDataRole.UserRole + 1):
            if role == PHOTO_IMAGE_ROLE:
                QPixmapCache.remove(self._cache_key)
                self._decode_failed = False
            super().setData(value, role)


    def make_photo_model(photos, parent=None, load_network=False):
        photos = tuple(photos)
        model = QStandardItemModel(parent)
        for title, subtitle, from_color, to_color, size in photos:
            item = PhotoItem(title, size, from_color, to_color)
            item.setEditable(False)
            item.setData(subtitle, PHOTO_SUBTITLE_ROLE)
            item.setData(QColor(from_color), PHOTO_FROM_ROLE)
            item.setData(QColor(to_color), PHOTO_TO_ROLE)
            item.setData(size, Qt.ItemDataRole.SizeHintRole)
            model.appendRow(item)
        if load_network and parent is not None:
            load_photo_network_images(model, photos, parent)
        return model
    """
))

_TREE_MODEL_HELPER = _SourceHelper(dedent(
    """
    TREE_ICON_GLYPH_ROLE = int(Qt.ItemDataRole.UserRole) + 720
    TREE_ICON_COLOR_ROLE = int(Qt.ItemDataRole.UserRole) + 721


    def make_tree_item(text, glyph, color):
        item = QStandardItem(text)
        item.setEditable(False)
        item.setData(glyph, TREE_ICON_GLYPH_ROLE)
        item.setData(QColor(color), TREE_ICON_COLOR_ROLE)
        return item


    def make_tree_model(parent=None):
        model = QStandardItemModel(parent)
        def folder(text):
            return make_tree_item(text, "\ue838", "#CA8A1A")

        def file(text):
            return make_tree_item(text, "\ue8a5", "#528BC4")

        work = folder("Work documents")
        work.appendRow(file("Proposal.docx"))
        work.appendRow(file("Budget.xlsx"))
        archive = folder("Archive")
        archive.appendRow(file("Q1-review.pdf"))
        archive.appendRow(file("Q2-review.pdf"))
        work.appendRow(archive)
        model.appendRow(work)

        photos = folder("Photos")
        photos.appendRow(file("Trip.png"))
        photos.appendRow(file("Family.png"))
        model.appendRow(photos)

        music = folder("Music")
        music.appendRow(file("Playlist.m3u"))
        model.appendRow(music)
        return model
    """
))

_TREE_DELEGATE_HELPER = _SourceHelper(dedent(
    """
    class TreeRowDelegate(QStyledItemDelegate):
        def __init__(self, view, row_height=36):
            super().__init__(view)
            self._view = view
            self._row_height = row_height
            self._check_box_visible = False

        def setCheckBoxVisible(self, visible):
            self._check_box_visible = bool(visible)

        def sizeHint(self, option, index):
            del option, index
            return QSize(0, self._row_height)

        def _background_rect(self, option):
            viewport_width = self._view.viewport().width()
            top = option.rect.top() + 2.0
            height = option.rect.height() - 4.0
            if option.direction == Qt.LayoutDirection.RightToLeft:
                right = option.rect.x() + option.rect.width() - 2.0
                return QRectF(2.0, top, max(0.0, right - 2.0), height)
            left = option.rect.left() + 2.0
            return QRectF(
                left,
                top,
                max(0.0, viewport_width - 2.0 - left),
                height,
            )

        def _check_box_rect(self, option):
            if not self._check_box_visible:
                return QRectF()
            background = self._background_rect(option)
            rtl = option.direction == Qt.LayoutDirection.RightToLeft
            leading = option.rect.x() + option.rect.width() if rtl else option.rect.x()
            x = leading - 12.0 - 22.0 if rtl else leading + 12.0
            return QRectF(x, background.top(), 22.0, background.height())

        def paint(self, painter, option, index):
            if not index.isValid():
                return
            snapshot = _theme_snapshot(self)
            colors = snapshot["colors"]
            painter.save()
            painter.setRenderHint(QPainter.RenderHint.Antialiasing)
            painter.setRenderHint(QPainter.RenderHint.TextAntialiasing)
            selected = bool(option.state & QStyle.StateFlag.State_Selected)
            enabled = bool(option.state & QStyle.StateFlag.State_Enabled)
            hovered = bool(option.state & QStyle.StateFlag.State_MouseOver)
            pressed = bool(option.state & QStyle.StateFlag.State_Sunken) and hovered
            background = QColor(Qt.GlobalColor.transparent)
            if enabled:
                if pressed:
                    background = colors["subtleTertiary"]
                elif selected or hovered:
                    background = colors["subtleSecondary"]

            background_rect = self._background_rect(option)
            if background.alpha() > 0:
                path = QPainterPath()
                path.addRoundedRect(background_rect, 4.0, 4.0)
                painter.setPen(Qt.PenStyle.NoPen)
                painter.setBrush(background)
                painter.drawPath(path)

            text_color = colors["textPrimary"]
            if not enabled:
                text_color = colors["textDisabled"]

            if (
                selected
                and enabled
                and not self._check_box_visible
                and not self._view.selectionIndicatorVisible()
            ):
                progress = max(
                    0.0,
                    min(
                        float(self._view.selectedIndicatorProgress(index)),
                        1.0,
                    ),
                )
                motion_active = self._view.isIndicatorMotionActiveForIndex(
                    index
                )
                direction = (
                    self._view.indicatorMotionDirection()
                    if motion_active
                    else fluentqt.TreeView.IndicatorVerticalDirection.None_
                )
                hierarchy = (
                    self._view.indicatorHierarchyTransition()
                    if motion_active
                    else fluentqt.TreeView.IndicatorHierarchyTransition.None_
                )
                indicator_width = 3.0
                full_height = 16.0
                indicator_height = full_height * (0.35 + 0.65 * progress)
                rtl = option.direction == Qt.LayoutDirection.RightToLeft
                settled_x = (
                    option.rect.x()
                    + option.rect.width()
                    - 4.0
                    - indicator_width
                    if rtl
                    else option.rect.left() + 4.0
                )
                settled_y = background_rect.center().y() - full_height / 2.0
                remaining = 1.0 - progress
                indicator_x = settled_x
                if (
                    hierarchy
                    == fluentqt.TreeView.IndicatorHierarchyTransition.Inward
                ):
                    indicator_x += (-1.0 if rtl else 1.0) * remaining * 4.0
                elif (
                    hierarchy
                    == fluentqt.TreeView.IndicatorHierarchyTransition.Outward
                ):
                    indicator_x += (1.0 if rtl else -1.0) * remaining * 3.0
                indicator_y = (
                    background_rect.center().y() - indicator_height / 2.0
                )
                if (
                    direction
                    == fluentqt.TreeView.IndicatorVerticalDirection.Down
                ):
                    indicator_y = settled_y - remaining * 6.0
                elif (
                    direction
                    == fluentqt.TreeView.IndicatorVerticalDirection.Up
                ):
                    indicator_y = (
                        settled_y
                        + full_height
                        - indicator_height
                        + remaining * 6.0
                    )
                indicator = QRectF(
                    indicator_x,
                    indicator_y,
                    indicator_width,
                    indicator_height,
                )
                painter.setPen(Qt.PenStyle.NoPen)
                accent = QColor(colors["accentDefault"])
                accent.setAlphaF(accent.alphaF() * progress)
                painter.setBrush(accent)
                painter.drawRoundedRect(indicator, 1.5, 1.5)

            rtl = option.direction == Qt.LayoutDirection.RightToLeft
            cursor_x = (
                option.rect.x() + option.rect.width() - 12.0
                if rtl
                else option.rect.x() + 12.0
            )

            def take_leading_rect(width):
                nonlocal cursor_x
                x = cursor_x - width if rtl else cursor_x
                rect = QRectF(x, background_rect.top(), width, background_rect.height())
                cursor_x += (-1.0 if rtl else 1.0) * (width + 4.0)
                return rect

            if self._check_box_visible:
                check_area = take_leading_rect(22.0)
                state = index.data(Qt.ItemDataRole.CheckStateRole)
                if state is None:
                    state = Qt.CheckState.Unchecked
                state = Qt.CheckState(state)
                box = QRectF(
                    check_area.center().x() - 9.0,
                    check_area.center().y() - 9.0,
                    18.0,
                    18.0,
                )
                box_path = QPainterPath()
                box_path.addRoundedRect(box, 3.0, 3.0)
                if state in (
                    Qt.CheckState.Checked,
                    Qt.CheckState.PartiallyChecked,
                ):
                    painter.setPen(Qt.PenStyle.NoPen)
                    painter.setBrush(colors["accentDefault"])
                    painter.drawPath(box_path)
                    check_font = QFont("FluentQt Icons")
                    check_font.setPixelSize(12)
                    painter.setFont(check_font)
                    painter.setPen(Qt.GlobalColor.white)
                    painter.drawText(
                        box,
                        Qt.AlignmentFlag.AlignCenter,
                        "\ue73e"
                        if state == Qt.CheckState.Checked
                        else "\ue738",
                    )
                else:
                    painter.setPen(QPen(colors["strokeDefault"], 1.5))
                    painter.setBrush(Qt.BrushStyle.NoBrush)
                    painter.drawPath(box_path)

            chevron_rect = take_leading_rect(20.0)
            if index.model().hasChildren(index):
                icon_font = QFont("FluentQt Icons")
                icon_font.setPixelSize(12)
                painter.setFont(icon_font)
                painter.setPen(text_color)
                painter.save()
                painter.translate(chevron_rect.center())
                rotation = self._view.chevronRotation(index)
                painter.rotate((-1.0 if rtl else 1.0) * rotation * 90.0)
                painter.translate(-chevron_rect.center())
                painter.drawText(
                    chevron_rect,
                    Qt.AlignmentFlag.AlignCenter,
                    "\ue973" if rtl else "\ue974",
                )
                painter.restore()

            glyph = str(index.data(TREE_ICON_GLYPH_ROLE) or "")
            if glyph:
                glyph_color = text_color
                color_value = index.data(TREE_ICON_COLOR_ROLE)
                if isinstance(color_value, QColor) and color_value.isValid():
                    glyph_color = color_value
                icon_font = QFont("FluentQt Icons")
                icon_font.setPixelSize(16)
                painter.setFont(icon_font)
                painter.setPen(glyph_color)
                painter.drawText(
                    take_leading_rect(22.0),
                    Qt.AlignmentFlag.AlignCenter,
                    glyph,
                )

            if rtl:
                text_rect = QRectF(
                    background_rect.left() + 8.0,
                    background_rect.top(),
                    max(0.0, cursor_x - background_rect.left() - 8.0),
                    background_rect.height(),
                )
            else:
                text_rect = QRectF(
                    cursor_x,
                    background_rect.top(),
                    max(0.0, background_rect.right() - cursor_x - 8.0),
                    background_rect.height(),
                )
            painter.setPen(text_color)
            painter.setFont(option.font)
            text = str(index.data(Qt.ItemDataRole.DisplayRole) or "")
            painter.drawText(
                text_rect,
                (Qt.AlignmentFlag.AlignRight if rtl else Qt.AlignmentFlag.AlignLeft)
                | Qt.AlignmentFlag.AlignVCenter,
                painter.fontMetrics().elidedText(
                    text,
                    Qt.TextElideMode.ElideLeft if rtl else Qt.TextElideMode.ElideRight,
                    int(text_rect.width()),
                ),
            )
            painter.restore()

        def editorEvent(self, event, model, option, index):
            if event.type() == QEvent.Type.MouseButtonPress and self._check_box_visible:
                if self._check_box_rect(option).contains(event.position()):
                    return True
            if event.type() == QEvent.Type.MouseButtonRelease:
                position = event.position()
                if self._check_box_visible and self._check_box_rect(option).contains(position):
                    current = index.data(Qt.ItemDataRole.CheckStateRole)
                    current = (
                        Qt.CheckState(current)
                        if current is not None
                        else Qt.CheckState.Unchecked
                    )
                    next_state = (
                        Qt.CheckState.Unchecked
                        if current == Qt.CheckState.Checked
                        else Qt.CheckState.Checked
                    )
                    model.setData(index, next_state, Qt.ItemDataRole.CheckStateRole)

                    def cascade(parent_index):
                        for row in range(model.rowCount(parent_index)):
                            child = model.index(row, 0, parent_index)
                            model.setData(
                                child,
                                next_state,
                                Qt.ItemDataRole.CheckStateRole,
                            )
                            cascade(child)

                    def roll_up(child_index):
                        parent_index = child_index.parent()
                        if not parent_index.isValid():
                            return
                        states = [
                            Qt.CheckState(
                                model.index(row, 0, parent_index).data(
                                    Qt.ItemDataRole.CheckStateRole
                                )
                            )
                            for row in range(model.rowCount(parent_index))
                        ]
                        if all(state == Qt.CheckState.Checked for state in states):
                            parent_state = Qt.CheckState.Checked
                        elif all(state == Qt.CheckState.Unchecked for state in states):
                            parent_state = Qt.CheckState.Unchecked
                        else:
                            parent_state = Qt.CheckState.PartiallyChecked
                        model.setData(
                            parent_index,
                            parent_state,
                            Qt.ItemDataRole.CheckStateRole,
                        )
                        roll_up(parent_index)

                    cascade(index)
                    roll_up(index)
                    return True
                if (
                    model.hasChildren(index)
                    and self._background_rect(option).contains(position)
                ):
                    self._view.toggleExpanded(index)
                    return True
            return super().editorEvent(event, model, option, index)
    """
))

_DRAWER_HELPER = _SourceHelper(dedent(
    """
    class SampleSurface(QWidget):
        def __init__(self, parent=None):
            super().__init__(parent)
            self.setAutoFillBackground(False)

        def paintEvent(self, event):
            del event
            colors = _theme_tokens(self)
            painter = QPainter(self)
            painter.setRenderHint(QPainter.RenderHint.Antialiasing)
            surface = QRectF(self.rect()).adjusted(0.5, 0.5, -0.5, -0.5)
            path = QPainterPath()
            path.addRoundedRect(surface, 8.0, 8.0)
            painter.fillPath(path, colors["bgLayerAlt"])
            painter.setPen(QPen(colors["strokeDefault"], 1.0))
            painter.drawPath(path)


    class DrawerGradientPane(QWidget):
        def __init__(self, caption, from_color, to_color, edge, parent=None):
            super().__init__(parent)
            self._caption = caption
            self._from = QColor(from_color)
            self._to = QColor(to_color)
            self._edge = edge
            self.setAutoFillBackground(False)
            self.setAttribute(Qt.WidgetAttribute.WA_TranslucentBackground, True)
            self.setSizePolicy(
                QSizePolicy.Policy.Expanding,
                QSizePolicy.Policy.Expanding,
            )

        def set_edge(self, edge):
            if self._edge != edge:
                self._edge = edge
                self.update()

        def _surface_path(self, rect, radius=8.0):
            left, top = rect.left(), rect.top()
            right, bottom = rect.right(), rect.bottom()
            Edge = fluentqt.DrawerView.DrawerEdge
            round_tl = self._edge in (Edge.Right, Edge.Bottom)
            round_tr = self._edge in (Edge.Left, Edge.Bottom)
            round_br = self._edge in (Edge.Left, Edge.Top)
            round_bl = self._edge in (Edge.Right, Edge.Top)
            path = QPainterPath()
            path.moveTo(left + radius if round_tl else left, top)
            path.lineTo(right - radius if round_tr else right, top)
            if round_tr:
                path.quadTo(right, top, right, top + radius)
            path.lineTo(right, bottom - radius if round_br else bottom)
            if round_br:
                path.quadTo(right, bottom, right - radius, bottom)
            path.lineTo(left + radius if round_bl else left, bottom)
            if round_bl:
                path.quadTo(left, bottom, left, bottom - radius)
            path.lineTo(left, top + radius if round_tl else top)
            if round_tl:
                path.quadTo(left, top, left + radius, top)
            path.closeSubpath()
            return path

        def paintEvent(self, event):
            del event
            painter = QPainter(self)
            painter.setRenderHint(QPainter.RenderHint.Antialiasing)
            painter.setRenderHint(QPainter.RenderHint.TextAntialiasing)
            surface = QRectF(self.rect())
            gradient = QLinearGradient(surface.topLeft(), surface.bottomRight())
            gradient.setColorAt(0.0, self._from)
            gradient.setColorAt(1.0, self._to)
            painter.setClipPath(self._surface_path(surface))
            painter.fillRect(self.rect(), gradient)
            painter.setClipping(False)
            font = QFont()
            font.setPixelSize(15)
            font.setWeight(QFont.Weight.DemiBold)
            painter.setFont(font)
            painter.setPen(QColor(255, 255, 255, 235))
            painter.drawText(
                surface, Qt.AlignmentFlag.AlignCenter, self._caption
            )


    def horizontal_group(parent, spacing=8):
        group = QWidget(parent)
        layout = QHBoxLayout(group)
        layout.setContentsMargins(0, 0, 0, 0)
        layout.setSpacing(spacing)
        layout.setAlignment(
            Qt.AlignmentFlag.AlignLeft | Qt.AlignmentFlag.AlignVCenter
        )
        return group


    def make_status_label(parent, text):
        label = fluentqt.Label(text, parent)
        label.setFluentTypography(fluentqt.FontRole.Body)
        label.setTextColorRole(fluentqt.Label.TextColorRole.Primary)
        return label


    class DrawerNavigationItem(QWidget):
        def __init__(self, text, glyph, icon_color, selected=False, parent=None):
            super().__init__(parent)
            self._text = text
            self._glyph = glyph
            self._icon_color = QColor(icon_color)
            self._selected = selected
            self._hovered = False
            self._pressed = False
            self.on_activated = None
            self.setCursor(Qt.CursorShape.PointingHandCursor)
            self.setMouseTracking(True)
            self.setSizePolicy(
                QSizePolicy.Policy.Expanding,
                QSizePolicy.Policy.Fixed,
            )

        def sizeHint(self):
            return QSize(210, 40)

        def minimumSizeHint(self):
            return QSize(160, 36)

        def set_selected(self, selected):
            if self._selected != selected:
                self._selected = selected
                self.update()

        def enterEvent(self, event):
            super().enterEvent(event)
            self._hovered = True
            self.update()

        def leaveEvent(self, event):
            super().leaveEvent(event)
            self._hovered = False
            self._pressed = False
            self.update()

        def mousePressEvent(self, event):
            if event.button() == Qt.MouseButton.LeftButton:
                self._pressed = True
                self.update()
            super().mousePressEvent(event)

        def mouseReleaseEvent(self, event):
            activate = (
                self._pressed
                and event.button() == Qt.MouseButton.LeftButton
                and self.rect().contains(event.position().toPoint())
            )
            self._pressed = False
            self.update()
            if activate and self.on_activated is not None:
                self.on_activated()
            super().mouseReleaseEvent(event)

        def paintEvent(self, event):
            del event
            colors = _theme_tokens(self)
            painter = QPainter(self)
            painter.setRenderHint(QPainter.RenderHint.Antialiasing)
            painter.setRenderHint(QPainter.RenderHint.TextAntialiasing)
            row_rect = QRectF(self.rect()).adjusted(0.0, 2.0, 0.0, -2.0)
            if self._pressed or self._hovered or self._selected:
                background = (
                    colors["subtleTertiary"]
                    if self._pressed
                    else colors["subtleSecondary"]
                )
                path = QPainterPath()
                path.addRoundedRect(row_rect, 6.0, 6.0)
                painter.fillPath(path, background)
            if self._selected:
                indicator = QRectF(
                    row_rect.left() + 5.0,
                    row_rect.center().y() - 7.0,
                    3.0,
                    14.0,
                )
                painter.setPen(Qt.PenStyle.NoPen)
                painter.setBrush(colors["accentDefault"])
                painter.drawRoundedRect(indicator, 1.5, 1.5)
            icon_rect = QRectF(
                row_rect.left() + 26.0,
                row_rect.center().y() - 14.0,
                28.0,
                28.0,
            )
            painter.setPen(Qt.PenStyle.NoPen)
            painter.setBrush(self._icon_color)
            painter.drawRoundedRect(icon_rect, 7.0, 7.0)
            icon_font = QFont("FluentQt Icons")
            icon_font.setPixelSize(16)
            painter.setFont(icon_font)
            painter.setPen(Qt.GlobalColor.white)
            painter.drawText(
                icon_rect, Qt.AlignmentFlag.AlignCenter, self._glyph
            )
            painter.setFont(
                fluentqt.font_for_role(
                    fluentqt.FontRole.BodyStrong
                    if self._selected
                    else fluentqt.FontRole.Body
                )
            )
            painter.setPen(
                colors["textPrimary"]
                if self.isEnabled()
                else colors["textDisabled"]
            )
            text_rect = QRectF(
                icon_rect.right() + 14.0,
                row_rect.top(),
                row_rect.right() - icon_rect.right() - 22.0,
                row_rect.height(),
            )
            painter.drawText(
                text_rect,
                Qt.AlignmentFlag.AlignLeft | Qt.AlignmentFlag.AlignVCenter,
                painter.fontMetrics().elidedText(
                    self._text,
                    Qt.TextElideMode.ElideRight,
                    round(text_rect.width()),
                ),
            )
    """
))


register_source_samples(
    "drawer-view",
    ("DrawerView",),
    {
        "drawer-view-backdrop-effects": (
            "root", overlay_effects_source("DrawerView", "Gallery.Drawer", "Preview background effects"),
        ),
        "drawer-view-basic": (
            "host",
            _script(
                _DRAWER_HELPER
                + """
                host = QWidget(globals().get("gallery_parent"))
                host.setFixedSize(420, 240)
                host.setStyleSheet(
                    "background: rgba(128, 128, 128, 18); border-radius: 8px;"
                )

                drawer = fluentqt.DrawerView(host)
                drawer.setEdge(fluentqt.DrawerView.DrawerEdge.Right)
                drawer.setDrawerLength(260)
                panel = QWidget()
                panel_layout = QVBoxLayout(panel)
                panel_layout.setContentsMargins(14, 18, 14, 18)
                panel_layout.setSpacing(6)
                title = fluentqt.Label("Navigation", panel)
                title.setFluentTypography(fluentqt.FontRole.BodyStrong)
                title.setTextColorRole(fluentqt.Label.TextColorRole.Primary)
                panel_layout.addWidget(title)
                rows = (
                    ("Home", "\ue80f", "#0078D4"),
                    ("Music", "\ue8d6", "#038387"),
                    ("Downloads", "\ue896", "#CA5010"),
                    ("Settings", "\ue713", "#8764B8"),
                )
                nav_items = []
                for index, (text, glyph, color) in enumerate(rows):
                    item = DrawerNavigationItem(
                        text, glyph, color, index == 0, panel
                    )
                    nav_items.append(item)
                    panel_layout.addWidget(item)
                for item in nav_items:
                    item.on_activated = (
                        lambda selected=item: [
                            nav_item.set_selected(nav_item is selected)
                            for nav_item in nav_items
                        ]
                    )
                panel_layout.addStretch(1)
                drawer.setOwnedContentWidget(panel)

                open_button = fluentqt.Button("Open drawer", host)
                open_button.setFluentStyle(
                    fluentqt.Button.ButtonStyle.Accent
                )
                open_button.move(18, 18)
                open_button.clicked.connect(drawer.open)
                """,
                _MODEL_IMPORTS,
            ),
        ),
        "drawer-view-edges": (
            "host",
            _script(
                _DRAWER_HELPER + """
                host = SampleSurface(globals().get("gallery_parent"))
                host.setFixedSize(460, 238)
                layout = QVBoxLayout(host)
                layout.setContentsMargins(18, 18, 18, 18)
                layout.setSpacing(12)
                controls = horizontal_group(host, 8)
                status = make_status_label(host, "Edge: Left, length: 170")

                drawer = fluentqt.DrawerView(host)
                drawer.setDrawerLength(170)
                drawer.setModal(False)
                drawer.setDim(False)
                panel = DrawerGradientPane(
                    "Drawer content",
                    "#1E6FD9",
                    "#6FD1F2",
                    fluentqt.DrawerView.DrawerEdge.Left,
                    drawer,
                )
                drawer.setOwnedContentWidget(panel)

                def open_from(edge, name):
                    drawer.setEdge(edge)
                    panel.set_edge(edge)
                    status.setText("Edge: {0}, length: 170".format(name))
                    drawer.open()

                for name, edge in (
                    ("Left", fluentqt.DrawerView.DrawerEdge.Left),
                    ("Right", fluentqt.DrawerView.DrawerEdge.Right),
                    ("Top", fluentqt.DrawerView.DrawerEdge.Top),
                    ("Bottom", fluentqt.DrawerView.DrawerEdge.Bottom),
                ):
                    button = fluentqt.Button(name, controls)
                    button.clicked.connect(
                        lambda _checked=False, value=edge, text=name: open_from(value, text)
                    )
                    controls.layout().addWidget(button)
                layout.addWidget(controls)
                layout.addWidget(status)
                layout.addStretch(1)
                """,
                _MODEL_IMPORTS,
            ),
        ),
        "drawer-view-close-policy": (
            "host",
            _script(
                _DRAWER_HELPER + """
                host = SampleSurface(globals().get("gallery_parent"))
                host.setFixedSize(460, 238)
                layout = QVBoxLayout(host)
                layout.setContentsMargins(18, 18, 18, 18)
                layout.setSpacing(12)
                buttons = horizontal_group(host, 8)
                open_button = fluentqt.Button(
                    "Open persistent drawer", buttons
                )
                open_button.setFluentStyle(
                    fluentqt.Button.ButtonStyle.Accent
                )
                buttons.layout().addWidget(open_button)
                status = make_status_label(host, "Closed")
                layout.addWidget(buttons)
                layout.addWidget(status)
                layout.addStretch(1)

                drawer = fluentqt.DrawerView(host)
                drawer.setEdge(fluentqt.DrawerView.DrawerEdge.Left)
                drawer.setAvailableMargins(
                    drawer_title_bar_avoidance_margins()
                )
                drawer.setDrawerLength(224)
                drawer.setModal(False)
                drawer.setDim(False)
                drawer.setClosePolicy(fluentqt.DrawerView.ClosePolicy(
                    fluentqt.DrawerView.NoAutoClose
                ))
                panel = QWidget()
                panel_layout = QVBoxLayout(panel)
                panel_layout.setContentsMargins(16, 18, 16, 18)
                panel_layout.setSpacing(10)
                title = fluentqt.Label("Persistent panel", panel)
                title.setFluentTypography(fluentqt.FontRole.BodyStrong)
                title.setTextColorRole(fluentqt.Label.TextColorRole.Primary)
                panel_layout.addWidget(title)
                panel_layout.addStretch(1)
                close_button = fluentqt.Button("Close", panel)
                panel_layout.addWidget(close_button)
                drawer.setOwnedContentWidget(panel)
                open_button.clicked.connect(drawer.open)
                close_button.clicked.connect(drawer.close)
                drawer.opened.connect(
                    lambda: status.setText("Open: outside click does not dismiss")
                )
                drawer.closed.connect(lambda: status.setText("Closed"))
                """,
                "from fluentqt_gallery.metrics import "
                "drawer_title_bar_avoidance_margins\n"
                + _MODEL_IMPORTS,
            ),
        ),
        "drawer-view-interactive-drag": (
            "host",
            _script(
                _DRAWER_HELPER + """
                host = SampleSurface(globals().get("gallery_parent"))
                host.setFixedSize(460, 238)
                layout = QVBoxLayout(host)
                layout.setContentsMargins(18, 18, 18, 18)
                layout.setSpacing(12)
                controls = horizontal_group(host, 8)
                open_button = fluentqt.Button("Open", controls)
                open_button.setFluentStyle(
                    fluentqt.Button.ButtonStyle.Accent
                )
                close_button = fluentqt.Button("Close", controls)
                controls.layout().addWidget(open_button)
                controls.layout().addWidget(close_button)
                layout.addWidget(controls)
                layout.addWidget(
                    make_status_label(
                        host, "Interactive: true, dragMargin: 36"
                    )
                )
                layout.addStretch(1)

                drawer = fluentqt.DrawerView(host)
                drawer.setInteractive(True)
                drawer.setDragMargin(36)
                drawer.setAnimationEnabled(True)
                drawer.setEdge(fluentqt.DrawerView.DrawerEdge.Left)
                drawer.setDrawerLength(210)
                drawer.setModal(False)
                drawer.setDim(False)
                panel = DrawerGradientPane(
                    "Drag surface",
                    "#2F9E44",
                    "#A9E34B",
                    fluentqt.DrawerView.DrawerEdge.Left,
                    drawer,
                )
                drawer.setOwnedContentWidget(panel)
                open_button.clicked.connect(drawer.open)
                close_button.clicked.connect(drawer.close)
                """,
                _MODEL_IMPORTS,
            ),
        ),
    },
)


register_source_samples(
    "flip-view",
    ("FlipView",),
    {
        "flip-view-basic": (
            "flip_view",
            _script(
                _GRADIENT_PHOTO_HELPER
                + """
                flip_view = fluentqt.FlipView(globals().get("gallery_parent"))
                flip_view.setFixedSize(420, 220)
                flip_view.setDragToFlipEnabled(True)
                flip_view.setShowPageIndicator(True)
                page_size = QSize(420, 220)
                for caption, from_color, to_color in (
                    ("Sunrise", "#F7975B", "#F2C94C"),
                    ("Ocean", "#1E6FD9", "#6FD1F2"),
                    ("Forest", "#2F9E44", "#A9E34B"),
                ):
                    page = QLabel(flip_view)
                    page.setPixmap(
                        make_gradient_photo(
                            page_size, from_color, to_color, caption
                        )
                    )
                    page.setAlignment(Qt.AlignmentFlag.AlignCenter)
                    flip_view.addOwnedPage(page)
                """,
                _GRADIENT_PHOTO_IMPORTS,
            ),
        ),
        "flip-view-vertical": (
            "flip_view",
            _script(
                _GRADIENT_PANE_HELPER
                + """
                flip_view = fluentqt.FlipView(globals().get("gallery_parent"))
                flip_view.setFixedSize(300, 240)
                flip_view.setOrientation(Qt.Orientation.Vertical)
                flip_view.setDragToFlipEnabled(True)
                flip_view.setShowPageIndicator(True)
                for index, colors in enumerate((
                    ("#8764B8", "#C26FB8"),
                    ("#038387", "#6FD1F2"),
                    ("#CA5010", "#F2C94C"),
                ), 1):
                    page = make_gradient_pane(
                        "Vertical {0}".format(index), colors[0], colors[1]
                    )
                    page.setFixedSize(300, 240)
                    flip_view.addOwnedPage(page)
                """,
                _GRADIENT_IMPORTS,
            ),
        ),
        "flip-view-long-album": (
            "root",
            _script(
                """
                root = QWidget(globals().get("gallery_parent"))
                layout = QVBoxLayout(root)
                layout.setContentsMargins(0, 0, 0, 0)
                layout.setSpacing(10)
                album = fluentqt.FlipView(root)
                album.setMaximumWidth(320)
                album.setFixedHeight(140)
                album.setDragToFlipEnabled(True)
                for number in range(1, 31):
                    page = fluentqt.Label("Page {0} of 30".format(number), album)
                    page.setAlignment(Qt.AlignmentFlag.AlignCenter)
                    page.setFluentTypography(fluentqt.FontRole.Subtitle)
                    page.setAttribute(Qt.WidgetAttribute.WA_TransparentForMouseEvents)
                    album.addOwnedPage(page)
                slider = fluentqt.Slider(Qt.Orientation.Horizontal, root)
                slider.setAccessibleName("Album page")
                slider.setMaximumWidth(320)
                slider.setRange(1, album.pageCount())
                slider.setTracking(False)
                slider.valueChanged.connect(lambda number: album.setCurrentIndex(number - 1))
                album.currentIndexChanged.connect(lambda index: slider.setValue(index + 1))
                layout.addWidget(album)
                layout.addWidget(slider)
                """,
                "from PySide6.QtCore import Qt\nfrom PySide6.QtWidgets import QVBoxLayout, QWidget",
            ),
        ),
        "flip-view-external-navigation": (
            "root",
            _script(
                _GRADIENT_PANE_HELPER
                + """
                root = QWidget()
                layout = QVBoxLayout(root)
                flip_view = fluentqt.FlipView(root)
                flip_view.setFixedSize(360, 168)
                flip_view.setShowNavigationButtons(False)
                flip_view.setShowPageIndicator(False)
                for index, colors in enumerate((
                    ("#1E6FD9", "#6FD1F2"),
                    ("#2F9E44", "#A9E34B"),
                    ("#F7975B", "#F2C94C"),
                ), 1):
                    page = make_gradient_pane(
                        "Page {0}".format(index), colors[0], colors[1]
                    )
                    page.setFixedSize(360, 168)
                    flip_view.addOwnedPage(page)
                controls = QWidget(root)
                controls_layout = QHBoxLayout(controls)
                controls_layout.setContentsMargins(0, 0, 0, 0)
                controls_layout.setSpacing(8)
                controls_layout.setAlignment(
                    Qt.AlignmentFlag.AlignLeft | Qt.AlignmentFlag.AlignVCenter
                )
                previous = fluentqt.Button("Previous", controls)
                next_button = fluentqt.Button("Next", controls)
                next_button.setFluentStyle(fluentqt.Button.ButtonStyle.Accent)
                status = fluentqt.Label("Current page: 1", controls)
                status.setFluentTypography(fluentqt.FontRole.Body)
                status.setTextColorRole(fluentqt.Label.TextColorRole.Primary)

                def update_status(index, label=status):
                    label.setText("Current page: {0}".format(index + 1))

                previous.clicked.connect(flip_view.goPrevious)
                next_button.clicked.connect(flip_view.goNext)
                flip_view.currentIndexChanged.connect(update_status)
                controls_layout.addWidget(previous)
                controls_layout.addWidget(next_button)
                controls_layout.addWidget(status)
                layout.addWidget(flip_view)
                layout.addWidget(controls)
                """,
                _GRADIENT_IMPORTS,
            ),
        ),
    },
)


_DATA_GRID_BATCH_SOURCE = _script(
    r"""
    panel = QWidget(globals().get("gallery_parent"))
    panel.setMaximumWidth(640)
    body = QVBoxLayout(panel)
    body.setContentsMargins(0, 0, 0, 0)
    body.setSpacing(10)
    tools = QHBoxLayout()
    scope = fluentqt.ComboBox(panel)
    scope.setObjectName("batchScope")
    scope.setAccessibleName("Show orders")
    scope.addItems(["All orders", "My orders"])
    tools.addWidget(scope)
    tools.addStretch()
    paste = fluentqt.Button("Paste sample", panel)
    paste.setObjectName("batchPaste")
    tools.addWidget(paste)
    body.addLayout(tools)

    # Keep the sample data alive until the draft proxy disconnects its observers.
    drafts = fluentqt.DataGridEditModel(panel)
    def valid_quantity(value, stock):
        text = str(value)
        try:
            quantity = int(text) if text.isascii() and "_" not in text else 0
        except ValueError:
            quantity = 0
        return 1 <= quantity <= stock

    class Orders(QStandardItemModel):
        def setData(self, cell, value, role=Qt.ItemDataRole.EditRole):
            if role == Qt.ItemDataRole.EditRole and cell.column() == 3:
                stock = int(self.index(cell.row(), 2).data())
                if not valid_quantity(value, stock):
                    return False
            return super().setData(cell, value, role)

    class OrderFilter(QSortFilterProxyModel):
        def data(self, index, role=Qt.ItemDataRole.DisplayRole):
            if index.column() == 3 and role == Qt.ItemDataRole.FontRole:
                if drafts.hasConflict(self.mapToSource(index)):
                    font = QFont()
                    font.setBold(True)
                    font.setUnderline(True)
                    return font
            return super().data(index, role)

    orders = Orders(drafts)
    orders.setHorizontalHeaderLabels(["Item", "Owner", "Stock", "Qty"])
    for name, owner, stock, quantity in [
        ("Keyboard", "Me", 32, 8), ("Dock", "Maya", 15, 10),
        ("Mouse", "Me", 50, 12), ("Stand", "Noah", 8, 6),
    ]:
        row = [QStandardItem(name), QStandardItem(owner), QStandardItem(str(stock))]
        for item in row:
            item.setEditable(False)
        row.append(QStandardItem(str(quantity)))
        orders.appendRow(row)

    drafts.setSourceModel(orders)
    visible = OrderFilter(panel)
    visible.setSourceModel(drafts)
    visible.setFilterKeyColumn(1)
    grid = fluentqt.DataGrid(panel)
    grid.setObjectName("batchGrid")
    grid.setAccessibleName("Order quantities")
    grid.setModel(visible)
    grid.setClipboardPasteEnabled(True)
    grid.setEditTriggers(QAbstractItemView.EditTrigger.DoubleClicked | QAbstractItemView.EditTrigger.EditKeyPressed)
    grid.horizontalHeader().setSectionResizeMode(0, QHeaderView.ResizeMode.Stretch)
    grid.setColumnWidth(1, 68)
    grid.setColumnWidth(2, 60)
    grid.setColumnWidth(3, 56)
    grid.setFixedHeight(210)
    body.addWidget(grid)

    def add_button(row, title, name):
        button = fluentqt.Button(title, panel)
        button.setFluentSize(fluentqt.Button.Small)
        button.setObjectName(name)
        row.addWidget(button)
        return button

    refresh = QHBoxLayout()
    refresh.setSpacing(6)
    refresh.addWidget(fluentqt.Label("Keyboard", panel))
    refresh.addStretch()
    stock_button = add_button(refresh, "Stock", "batchStock")
    remote = add_button(refresh, "Quantity", "batchRemote")
    body.addLayout(refresh)
    summary = fluentqt.Label(panel)
    summary.setObjectName("batchReview")
    summary.setWordWrap(True)
    summary.setTextFormat(Qt.TextFormat.PlainText)
    body.addWidget(summary)
    issues = QHBoxLayout()
    issues.setSpacing(6)
    error = add_button(issues, "Find error", "batchFindError")
    latest = add_button(issues, "Use latest", "batchLatest")
    keep = add_button(issues, "Keep mine", "batchKeep")
    issues.addStretch()
    body.addLayout(issues)
    actions = QHBoxLayout()
    actions.setSpacing(6)
    undo = add_button(actions, "Undo", "batchUndo")
    redo = add_button(actions, "Redo", "batchRedo")
    actions.addStretch()
    discard = add_button(actions, "Discard", "batchDiscard")
    apply_button = add_button(actions, "Apply", "batchApply")
    apply_button.setFluentStyle(fluentqt.Button.Accent)
    body.addLayout(actions)

    panel.batch = False
    panel.previous = {}
    undo_steps = []
    redo_steps = []

    def review(notice=""):
        changes = [notice] if notice else []
        panel.first_error = QModelIndex()
        has_conflict = False
        for cell in drafts.pendingIndexes():
            item = drafts.index(cell.row(), 0).data()
            stock = int(drafts.index(cell.row(), 2).data())
            draft = str(cell.data())
            note = f"{item}: {drafts.originalValue(cell)} → {draft}"
            conflict = drafts.hasConflict(cell)
            invalid = not valid_quantity(draft, stock)
            if conflict:
                note += f" (latest {drafts.mapToSource(cell).data()})"
            if invalid:
                note += f" (enter 1–{stock})"
            if (conflict and not has_conflict) or (invalid and not panel.first_error.isValid()):
                panel.first_error = cell
            has_conflict |= conflict
            changes.append(note)
        summary.setText("   ·   ".join(changes) or "Double-click a quantity or paste the sample.")
        invalid = panel.first_error.isValid()
        panel.history_valid = not has_conflict
        dirty = drafts.pendingCount() > 0
        role = fluentqt.Label.TextColorRole
        summary.setTextColorRole(role.Critical if invalid else role.Secondary)
        error.setEnabled(invalid)
        latest.setVisible(has_conflict)
        keep.setVisible(has_conflict)
        apply_button.setEnabled(dirty and not invalid)
        discard.setEnabled(dirty)
        paste.setEnabled(not dirty)
        undo.setEnabled(bool(undo_steps) and panel.history_valid)
        redo.setEnabled(bool(redo_steps) and panel.history_valid)
        stock_button.setText("Stock → 32" if orders.index(0, 2).data() == "9" else "Stock → 9")
        remote.setText("Quantity → 8" if orders.index(0, 3).data() == "9" else "Quantity → 9")

    def snapshot():
        return {cell.row(): cell.data() for cell in drafts.pendingIndexes()}

    def reset_history(notice=""):
        undo_steps.clear()
        redo_steps.clear()
        panel.previous = snapshot()
        review(notice)

    def record_step(notice=""):
        if panel.batch:
            return
        if not panel.history_valid:
            reset_history(notice)
            return
        current = snapshot()
        if current != panel.previous:
            if len(undo_steps) == 20:
                undo_steps.pop(0)
            undo_steps.append(panel.previous)
            redo_steps.clear()
            panel.previous = current
        review(notice)

    def restore(before, after):
        if not before or panel.batch or not panel.history_valid:
            return
        after.append(panel.previous)
        panel.previous = before.pop()
        panel.batch = True
        drafts.discardChanges()
        for row, value in panel.previous.items():
            if not panel.history_valid or not drafts.setData(drafts.index(row, 3), value):
                panel.history_valid = False
                break
        panel.batch = False
        if not panel.history_valid:
            reset_history("Undo/redo stopped. Review the current quantities.")
            return
        review()

    def paste_started():
        panel.batch = True

    def paste_completed(applied, skipped, rejected):
        panel.batch = False
        record_step(f"Paste: {applied} accepted, {skipped} skipped, {rejected} rejected.")

    def paste_sample():
        scope.setCurrentIndex(0)
        grid.pasteText("14\n21\n24", visible.index(0, 3))

    def find_error():
        scope.setCurrentIndex(0)
        cell = visible.mapFromSource(panel.first_error)
        grid.setCurrentIndex(cell)
        grid.scrollTo(cell)
        grid.setFocus()

    def resolve(keep_mine):
        cell = panel.first_error
        if not drafts.hasConflict(cell):
            return
        value = cell.data()
        panel.batch = True
        drafts.setData(cell, drafts.mapToSource(cell).data())
        if keep_mine:
            drafts.setData(cell, value)
        panel.batch = False
        reset_history()

    def discard_orders():
        panel.batch = True
        drafts.discardChanges()
        panel.batch = False
        reset_history()

    def apply_orders():
        review()
        if not apply_button.isEnabled():
            return
        count = drafts.pendingCount()
        panel.batch = True
        success = drafts.applyChanges()
        panel.batch = False
        left = drafts.pendingCount()
        reset_history("" if success else f"Apply stopped: {count - left} written, {left} pending.")
        if success:
            fluentqt.Toast.showOrUpdateToast(panel, "gallery.action-feedback", "Order quantities updated",
                fluentqt.Toast.Success, 2200, fluentqt.Toast.Top, QMargins(16, 50, 16, 16))

    def refreshed(*args):
        panel.history_valid = False
        if not panel.batch:
            reset_history()

    def refresh_value(column, alternate):
        cell = orders.index(0, column)
        orders.setData(cell, alternate if cell.data() == "9" else "9")

    scope.currentIndexChanged.connect(lambda i: visible.setFilterFixedString("Me" if i == 1 else ""))
    drafts.pendingChangesChanged.connect(record_step)
    grid.pasteStarted.connect(paste_started)
    grid.pasteCompleted.connect(paste_completed)
    for change in (orders.dataChanged, orders.modelReset, orders.layoutChanged,
                   orders.rowsRemoved, orders.rowsInserted, orders.rowsMoved):
        change.connect(refreshed)
    stock_button.clicked.connect(lambda: refresh_value(2, "32"))
    remote.clicked.connect(lambda: refresh_value(3, "8"))
    undo.clicked.connect(lambda: restore(undo_steps, redo_steps))
    redo.clicked.connect(lambda: restore(redo_steps, undo_steps))
    latest.clicked.connect(lambda: resolve(False))
    keep.clicked.connect(lambda: resolve(True))
    paste.clicked.connect(paste_sample)
    error.clicked.connect(find_error)
    discard.clicked.connect(discard_orders)
    apply_button.clicked.connect(apply_orders)
    review()
    """,
    "from PySide6.QtCore import QMargins, QModelIndex, QSortFilterProxyModel, Qt\n"
    "from PySide6.QtGui import QFont, QStandardItem, QStandardItemModel\n"
    "from PySide6.QtWidgets import QAbstractItemView, QHBoxLayout, QHeaderView, QVBoxLayout, QWidget",
)


_DATA_GRID_WORKSPACE_SOURCE = _script(
    _DATA_GRID_MODEL_HELPER + """
    class ProjectFilterModel(QSortFilterProxyModel):
        def __init__(self, parent=None):
            super().__init__(parent)
            self.search = ""
            self.filters = {}

        def setCriteria(self, search, filters):
            query = search.strip().casefold()
            if query == self.search and filters == self.filters:
                return
            self.search = query
            self.filters = filters
            self.invalidateFilter()

        def filterAcceptsRow(self, row, parent):
            model = self.sourceModel()
            if self.search and not any(
                self.search in str(model.index(row, c, parent).data()).casefold()
                for c in range(model.columnCount(parent))
            ):
                return False
            return all(
                not self.filters.get(key)
                or model.index(row, column, parent).data() in self.filters[key]
                for key, column in (("owner", 1), ("status", 2))
            )

    class DataGridWorkspaceSample(fluentqt.Card):
        project_id_role = Qt.ItemDataRole.UserRole + 1

        def __init__(self, parent=None):
            super().__init__(parent)
            self.setObjectName("dataGridWorkspace")
            self.setBorderVisible(False)
            self.setMaximumWidth(864)
            self.setMinimumWidth(300)
            self.setMinimumHeight(480)
            body = QVBoxLayout(self)
            body.setContentsMargins(24, 24, 24, 24)
            body.setSpacing(12)
            title = fluentqt.Label("Projects", self)
            title.setFluentTypography(fluentqt.FontRole.Subtitle)
            body.addWidget(title)
            description = fluentqt.Label("Select several projects, then switch to In review and back. Hidden selections are kept.", self)
            description.setFluentTypography(fluentqt.FontRole.Caption)
            description.setTextColorRole(fluentqt.Label.TextColorRole.Secondary)
            description.setWordWrap(True)
            body.addWidget(description)
            self.toolbar = fluentqt.DataGridToolBar(self)
            self.toolbar.searchField().setPlaceholderText("Search projects…")
            status = self.toolbar.addFilter("status", "Status", ["Active", "Review"])
            owner = self.toolbar.addFilter("owner", "Owner", ["Maya", "Noah", "Priya", "Riley"])
            status.setMaximumWidth(144)
            owner.setMaximumWidth(144)
            body.addWidget(self.toolbar)
            self.model = make_project_data_grid_model(self, True)
            self.model.setHeaderData(3, Qt.Orientation.Horizontal,
                int(Qt.AlignmentFlag.AlignRight | Qt.AlignmentFlag.AlignVCenter), Qt.ItemDataRole.TextAlignmentRole)
            for row, project_id in enumerate((105, 212, 308, 447, 501, 613, 738, 859)):
                self.model.setData(self.model.index(row, 0), project_id, self.project_id_role)
                self.model.setData(self.model.index(row, 3), row % 4 + 1, Qt.ItemDataRole.EditRole)
            self.proxy = ProjectFilterModel(self)
            self.proxy.setSourceModel(self.model)
            self.grid = fluentqt.DataGrid(self)
            self.grid.setObjectName("workspaceDataGrid")
            self.grid.setAccessibleName("Projects")
            # Capture IDs before Qt removes filtered rows from the visible selection.
            self.hidden_ids = set()
            self.proxy.rowsAboutToBeRemoved.connect(self.remember_selection)
            self.grid.setModel(self.proxy)
            self.grid.setBorderVisible(False)
            self.grid.setPlaceholderText("No projects match these filters.")
            self.grid.setSelectionBehavior(QAbstractItemView.SelectionBehavior.SelectRows)
            self.grid.setSelectionMode(fluentqt.SelectionMode.Extended)
            self.grid.setSortingEnabled(True)
            self.grid.sortByColumn(0, Qt.SortOrder.AscendingOrder)
            self.grid.setEditTriggers(QAbstractItemView.EditTrigger.DoubleClicked | QAbstractItemView.EditTrigger.EditKeyPressed)
            for column, width in enumerate((184, 124, 116, 118)):
                self.grid.setColumnWidth(column, width)
            self.grid.horizontalHeader().setStretchLastSection(True)
            self.grid.setMinimumHeight(220)
            self.toolbar.setDataGrid(self.grid)
            body.addWidget(self.grid, 1)
            self.summary = fluentqt.Label(self)
            self.summary.setObjectName("dataGridSummary")
            self.summary.setFluentTypography(fluentqt.FontRole.Caption)
            self.summary.setTextColorRole(fluentqt.Label.TextColorRole.Secondary)
            self.summary.setWordWrap(True)
            body.addWidget(self.summary)
            actions = fluentqt.FlexLayout()
            actions.setWrap(fluentqt.FlexLayout.Wrap.Wrap)
            actions.setAlignItems(fluentqt.FlexLayout.AlignItems.Center)
            actions.setColumnGap(10)
            actions.setRowGap(8)
            self.prioritize = fluentqt.Button("Set priority to 1", self)
            self.prioritize.setObjectName("dataGridPrioritize")
            self.include_hidden = fluentqt.CheckBox("Include hidden", self)
            self.include_hidden.setObjectName("dataGridIncludeHidden")
            self.clear_selection = fluentqt.Button("Clear selection", self)
            self.clear_selection.setObjectName("dataGridClearSelection")
            self.clear_selection.setFluentStyle(fluentqt.Button.ButtonStyle.Subtle)
            for button in (self.prioritize, self.include_hidden, self.clear_selection):
                actions.addWidget(button)
            body.addLayout(actions)
            save_row = QHBoxLayout()
            self.name = fluentqt.LineEdit(self)
            self.name.setObjectName("dataGridViewName")
            self.name.setAccessibleName("View name")
            self.name.setPlaceholderText("View name")
            self.name.setText("My view")
            save_row.addWidget(self.name, 1)
            self.save = fluentqt.Button("Save view", self)
            self.save.setObjectName("dataGridSaveView")
            save_row.addWidget(self.save)
            body.addLayout(save_row)
            view_row = QHBoxLayout()
            self.views = fluentqt.ComboBox(self)
            self.views.setObjectName("dataGridViews")
            self.views.setAccessibleName("Saved views")
            self.views.setPlaceholderText("Saved views")
            self.views.setSizePolicy(QSizePolicy.Policy.Ignored, QSizePolicy.Policy.Fixed)
            view_row.addWidget(self.views, 1)
            self.restore = fluentqt.Button("Restore", self)
            self.restore.setObjectName("dataGridRestoreView")
            self.remove = fluentqt.Button("Delete", self)
            self.remove.setObjectName("dataGridDeleteView")
            self.remove.setAccessibleName("Delete saved view")
            view_row.addWidget(self.restore)
            view_row.addWidget(self.remove)
            body.addLayout(view_row)
            self.toolbar.saveView("All projects")
            self.toolbar.setFilterValues("status", ["Review"])
            self.toolbar.saveView("In review")
            self.toolbar.clearFilters()
            self.refresh_views("My view")
            self.name.textChanged.connect(self.update_buttons)
            self.save.clicked.connect(self.save_view)
            self.views.currentTextChanged.connect(self.restore_view)
            self.restore.clicked.connect(self.restore_view)
            self.remove.clicked.connect(self.remove_view)
            self.toolbar.searchTextChanged.connect(self.apply_filters)
            self.toolbar.filtersChanged.connect(self.apply_filters)
            self.proxy.rowsInserted.connect(self.restore_selection)
            self.proxy.rowsRemoved.connect(self.update_summary)
            self.model.rowsRemoved.connect(self.prune_selection)
            self.model.modelReset.connect(self.clear_all)
            self.clear_selection.clicked.connect(self.clear_all)
            self.include_hidden.toggled.connect(self.update_scope)
            self.prioritize.clicked.connect(self.apply_priority)
            self.grid.selectionModel().selectionChanged.connect(self.update_summary)
            self.grid.selectRow(2)
            self.update_summary()

        def apply_filters(self, *_):
            self.proxy.setCriteria(self.toolbar.searchText(), self.toolbar.filters())
            self.update_summary()

        def remember_selection(self, parent, first, last):
            for index in self.grid.selectionModel().selectedRows():
                if first <= index.row() <= last:
                    self.hidden_ids.add(index.data(self.project_id_role))

        def restore_selection(self, parent, first, last):
            restored = QItemSelection()
            for row in range(first, last + 1):
                if not self.hidden_ids:
                    break
                index = self.proxy.index(row, 0)
                project_id = index.data(self.project_id_role)
                if project_id in self.hidden_ids:
                    self.hidden_ids.remove(project_id)
                    restored.select(index, index)
            if not restored.isEmpty():
                flags = QItemSelectionModel.SelectionFlag
                self.grid.selectionModel().select(restored, flags.Select | flags.Rows)
            self.update_summary()

        def prune_selection(self, *_):
            self.hidden_ids.intersection_update(
                self.model.index(row, 0).data(self.project_id_role) for row in range(self.model.rowCount())
            )
            self.update_summary()

        def clear_all(self):
            self.hidden_ids.clear()
            self.grid.clearSelection()
            self.update_summary()

        def update_scope(self, checked):
            self.prioritize.setEnabled(checked or self.grid.selectionModel().hasSelection())

        def apply_priority(self):
            # Snapshot the scope before edits can change filtering or order.
            ids = self.hidden_ids.copy() if self.include_hidden.isChecked() else set()
            ids.update(index.data(self.project_id_role) for index in self.grid.selectionModel().selectedRows())
            for row in range(self.model.rowCount()):
                if self.model.index(row, 0).data(self.project_id_role) in ids:
                    self.model.setData(self.model.index(row, 3), 1)
            self.update_summary()
            self.notify(f"Priority set to 1 · {len(ids)} selected")

        def update_summary(self, *_):
            visible = len(self.grid.selectionModel().selectedRows())
            hidden = len(self.hidden_ids)
            self.include_hidden.setChecked(False)
            self.include_hidden.setEnabled(bool(hidden))
            self.prioritize.setEnabled(bool(visible))
            self.clear_selection.setEnabled(bool(visible + hidden))
            self.summary.setText(f"{self.proxy.rowCount()} of {self.model.rowCount()} projects · "
                                 f"{visible + hidden} selected · {hidden} hidden by filters")

        def update_buttons(self, *_):
            name = self.name.text().strip()
            self.save.setEnabled(bool(name))
            self.save.setText("Update" if name in self.toolbar.viewNames() else "Save view")
            self.restore.setEnabled(self.views.currentIndex() >= 0)
            self.remove.setEnabled(self.views.currentIndex() >= 0)

        def refresh_views(self, name):
            previous = self.views.blockSignals(True)
            try:
                self.views.clear()
                self.views.addItems(self.toolbar.viewNames())
                self.views.setCurrentIndex(self.views.findText(name))
            finally:
                self.views.blockSignals(previous)
            self.name.setText(name)
            self.update_buttons()

        def save_view(self):
            name = self.name.text().strip()
            if self.toolbar.saveView(name):
                self.refresh_views(name)
                self.notify("View saved for this demo")

        def restore_view(self, *_):
            name = self.views.currentText()
            if self.toolbar.restoreView(name):
                self.name.setText(name)
                self.update_buttons()
                self.notify("View restored")

        def remove_view(self):
            if self.toolbar.removeView(self.views.currentText()):
                self.refresh_views("")
                self.notify("View deleted")

        def notify(self, message):
            fluentqt.Toast.showOrUpdateToast(
                self, "gallery.action-feedback", message,
                fluentqt.Toast.Success, 2200, fluentqt.Toast.Top,
                QMargins(16, 50, 16, 16),
            )

    workspace = DataGridWorkspaceSample(globals().get("gallery_parent"))
    """,
    _DATA_GRID_IMPORTS + "\nfrom PySide6.QtCore import QItemSelection, QMargins, QSortFilterProxyModel\nfrom PySide6.QtWidgets import QHBoxLayout, QSizePolicy, QVBoxLayout",
)

register_source_samples("data-grid-tool-bar", ("DataGridToolBar",), {
    "data-grid-tool-bar-basic": ("workspace", _DATA_GRID_WORKSPACE_SOURCE),
})

_PROJECT_CONTROLS = dedent("""
    panel = QWidget(globals().get("gallery_parent"))
    panel.setMaximumWidth(720)
    layout = QVBoxLayout(panel)
    layout.setContentsMargins(0, 0, 0, 0)
    layout.setSpacing(12)
    controls = fluentqt.FlexLayout()
    controls.setWrap(fluentqt.FlexLayout.Wrap.Wrap)
    controls.setAlignItems(fluentqt.FlexLayout.AlignItems.Center)
    controls.setColumnGap(16)
    controls.setRowGap(8)
    layout.addLayout(controls)

    def add_choice(name, caption, options):
        group = QWidget(panel)
        row = QHBoxLayout(group)
        row.setContentsMargins(0, 0, 0, 0)
        row.setSpacing(6)
        label = fluentqt.Label(caption, group)
        label.setFluentTypography(fluentqt.FontRole.Caption)
        choice = fluentqt.ComboBox(group)
        choice.setObjectName(name)
        choice.setAccessibleName(caption)
        choice.addItems(options)
        choice.setCurrentIndex(1)
        row.addWidget(label)
        row.addWidget(choice)
        controls.addWidget(group)
        return choice

    def add_toggle(name, caption, enabled):
        toggle = fluentqt.ToggleSwitch(panel)
        toggle.setObjectName(name)
        toggle.setAccessibleName(caption)
        toggle.setOnContent(caption)
        toggle.setOffContent(caption)
        toggle.setIsOn(enabled)
        controls.addWidget(toggle)
        return toggle
    """)

PROJECT_GRID_OPTIONS = dedent("""
    grid = fluentqt.DataGrid(panel)
    grid.setObjectName("projectHierarchyGrid")
    grid.setAccessibleName("Hierarchical project rows")
    grid.setAccessibleDescription("In the Project column, press Space to expand or collapse a group.")
    grid.setScrollChainingEnabled(False)
    grid.setSelectionBehavior(QAbstractItemView.SelectionBehavior.SelectRows)
    grid.setSelectionMode(fluentqt.SelectionMode.Single)
    grid.setCopyMenuEnabled(True)
    projects = ProjectHierarchyModel(grid)
    grid.setModel(projects)
    grid.clicked.connect(projects.toggle)
    grid.installEventFilter(projects)

    GLV = fluentqt.DataGrid.GridLinesVisibility
    modes = (GLV.None_, GLV.Horizontal, GLV.Vertical, GLV.Both)
    heights = (30, 36, 44)

    def bind_choice(choice, values, apply):
        def update(index):
            if 0 <= index < len(values):
                apply(values[index])

        choice.currentIndexChanged.connect(update)
        update(choice.currentIndex())

    bind_choice(density, heights, grid.verticalHeader().setDefaultSectionSize)
    bind_choice(lines, modes, grid.setGridLinesVisibility)
    grid.setAlternatingRowColors(banding.isOn())
    banding.toggled.connect(grid.setAlternatingRowColors)
    ET = QAbstractItemView.EditTrigger
    grid.setEditTriggers(ET.NoEditTriggers)
    editable.toggled.connect(
        lambda on: grid.setEditTriggers(
            ET.DoubleClicked | ET.EditKeyPressed if on else ET.NoEditTriggers
        )
    )
""")

_PROJECT_GRID_SOURCE = _script(
    dedent("""
    class ProjectHierarchyModel(QSortFilterProxyModel):
        ParentRowRole = Qt.UserRole + 1
        DepthRole = Qt.UserRole + 2
        ExpandedRole = Qt.UserRole + 3

        def __init__(self, grid):
            super().__init__(grid)
            self.icons = {}
            source = QStandardItemModel(self)
            source.setHorizontalHeaderLabels(["Project", "Owner", "Status", "Tasks"])
            numeric = Qt.AlignRight | Qt.AlignVCenter
            source.setHeaderData(3, Qt.Horizontal, int(numeric), Qt.TextAlignmentRole)

            # Parent rows refer to the fixed source order, never the filtered grid.
            def add(parent_row, name, owner, status, tasks, expanded=None):
                title = QStandardItem(name)
                title.setEditable(False)
                depth = 0 if parent_row < 0 else source.item(parent_row).data(self.DepthRole) + 1
                title.setData(parent_row, self.ParentRowRole)
                title.setData(depth, self.DepthRole)
                if expanded is not None:
                    title.setData(expanded, self.ExpandedRole)
                    font = title.font()
                    font.setWeight(QFont.DemiBold)
                    title.setFont(font)
                count = QStandardItem()
                count.setEditable(False)
                count.setData(tasks, Qt.DisplayRole)
                count.setTextAlignment(numeric)
                source.appendRow([title, QStandardItem(owner), QStandardItem(status), count])
                return title.row()

            desktop = add(-1, "Desktop", "Maya", "In review", 16, True)
            add(desktop, "Navigation", "Kai", "Done", 8)
            tables = add(desktop, "Tables", "Ian", "In review", 5, True)
            add(tables, "Sorting", "Kai", "Done", 2)
            add(tables, "Editing", "Ian", "Active", 3)
            add(desktop, "Settings", "Ada", "Active", 3)
            mobile = add(-1, "Mobile", "Noah", "Active", 12, False)
            add(mobile, "Search", "Sam", "Active", 10)
            add(mobile, "Alerts", "Jade", "Done", 2)
            self.setSourceModel(source)

        def filterAcceptsRow(self, row, parent):
            source = self.sourceModel()
            ancestor = source.index(row, 0, parent).data(self.ParentRowRole)
            while ancestor is not None and ancestor >= 0:
                branch = source.index(ancestor, 0)
                expanded = bool(branch.data(self.ExpandedRole))
                if not expanded:
                    return False
                ancestor = branch.data(self.ParentRowRole)
            return True

        def data(self, index, role=Qt.DisplayRole):
            if index.column() != 0 or role not in (Qt.DecorationRole, Qt.AccessibleTextRole):
                return super().data(index, role)
            source = self.mapToSource(index)
            expanded = source.data(self.ExpandedRole)
            depth = source.data(self.DepthRole)
            if role == Qt.AccessibleTextRole:
                name = f"{source.data()}, level {depth + 1}"
                if expanded is None:
                    return name
                return name + (", expanded" if expanded else ", collapsed")
            key = (depth, expanded)
            if key not in self.icons:
                width = 16 + depth * 18
                icon = QPixmap(width * 2, 32)
                icon.setDevicePixelRatio(2)
                icon.fill(Qt.transparent)
                if expanded is not None:
                    grid = self.parent()
                    rtl = grid.isRightToLeft()
                    painter = QPainter(icon)
                    try:
                        painter.setRenderHint(QPainter.Antialiasing)
                        painter.setPen(QPen(grid.palette().color(QPalette.Text), 1.5,
                                            Qt.SolidLine, Qt.RoundCap, Qt.RoundJoin))
                        painter.translate(8 if rtl else width - 8, 8)
                        if not expanded:
                            painter.rotate(90 if rtl else -90)
                        painter.drawPolyline(QPolygonF([QPointF(-4, -2), QPointF(0, 2), QPointF(4, -2)]))
                    finally:
                        painter.end()
                self.icons[key] = icon
            return self.icons[key]

        def toggle(self, index):
            if not index.isValid() or index.column() != 0:
                return
            expanded = index.data(self.ExpandedRole)
            if expanded is not None and self.setData(index, not expanded, self.ExpandedRole):
                self.invalidateFilter()

        def eventFilter(self, watched, event):
            if event.type() in (QEvent.PaletteChange, QEvent.LayoutDirectionChange):
                self.icons.clear()
            elif event.type() == QEvent.KeyPress and not event.modifiers():
                index = watched.currentIndex()
                expanded = index.data(self.ExpandedRole)
                if index.column() == 0 and expanded is not None:
                    rtl = watched.isRightToLeft()
                    expand, collapse = (Qt.Key_Left, Qt.Key_Right) if rtl else (Qt.Key_Right, Qt.Key_Left)
                    if event.key() in (Qt.Key_Space, Qt.Key_Enter, Qt.Key_Return,
                                       collapse if expanded else expand):
                        if not event.isAutoRepeat():
                            self.toggle(index)
                        return True
            return super().eventFilter(watched, event)
    """)
    + _PROJECT_CONTROLS
    + dedent("""
    density = add_choice("hierarchyDensity", "Density", ["Compact", "Standard", "Comfortable"])
    lines = add_choice("hierarchyGridLines", "Grid lines", ["None", "Horizontal", "Vertical", "Both"])
    lines.setCurrentIndex(3)
    banding = add_toggle("hierarchyAlternatingRows", "Alternating rows", True)
    editable = add_toggle("hierarchyEditable", "Editable", False)
    """)
    + PROJECT_GRID_OPTIONS
    + dedent("""
    grid.setFixedHeight(340)
    for column, width in enumerate([240, 126, 148, 88]):
        grid.setColumnWidth(column, width)
    grid.horizontalHeader().setStretchLastSection(True)
    grid.setCurrentIndex(grid.model().index(2, 0))
    layout.addWidget(grid)
    """),
    "from PySide6.QtCore import QEvent, QPointF, QSortFilterProxyModel, Qt\n"
    "from PySide6.QtGui import (QFont, QPalette, QPainter, QPen, QPixmap, QPolygonF, "
    "QStandardItem, QStandardItemModel)\n"
    "from PySide6.QtWidgets import QAbstractItemView, QHBoxLayout, QVBoxLayout, QWidget",
)

_COPY_IMPORTS = (
    "from PySide6.QtCore import QItemSelection, QItemSelectionModel, QMargins, Qt\n"
    "from PySide6.QtGui import QStandardItem, QStandardItemModel\n"
    "from PySide6.QtWidgets import QAbstractItemView, QVBoxLayout, QWidget"
)
_COPY_PANEL = dedent("""
    panel = QWidget(globals().get("gallery_parent"))
    panel.setMaximumWidth(560)
    layout = QVBoxLayout(panel)
    layout.setContentsMargins(0, 0, 0, 0)
    layout.setSpacing(8)

    def show_copy_result(ok):
        fluentqt.Toast.showOrUpdateToast(
            panel, "gallery.action-feedback",
            "Copied to clipboard" if ok else "Copy failed. Try again.",
            fluentqt.Toast.Success if ok else fluentqt.Toast.Warning,
            2200 if ok else 4500, fluentqt.Toast.Top, QMargins(16, 50, 16, 16),
        )
""")


register_source_samples(
    "data-grid",
    ("DataGrid",),
    {
        "data-grid-pinned-columns": (
            "grid",
            _script(
                """
                grid = fluentqt.DataGrid(globals().get("gallery_parent"))
                grid.setAccessibleName("Pinned projects")
                grid.setObjectName("pinnedProjectsGrid")
                model = QStandardItemModel(grid)
                model.setHorizontalHeaderLabels(["Project", "Owner", "Status"])
                model.appendRow([QStandardItem("Aurora"),
                    QStandardItem("Maya"), QStandardItem("Active")])
                model.appendRow([QStandardItem("Beacon"),
                    QStandardItem("Noah"), QStandardItem("Review")])
                grid.setModel(model)
                grid.setSelectionBehavior(QAbstractItemView.SelectionBehavior.SelectRows)
                grid.setEditTriggers(QAbstractItemView.EditTrigger.DoubleClicked
                    | QAbstractItemView.EditTrigger.EditKeyPressed)
                grid.setColumnWidth(0, 240)
                grid.setColumnWidth(1, 220)
                grid.setColumnWidth(2, 240)
                grid.setColumnPinned(0, True)
                grid.setMaximumWidth(600)
                grid.setFixedHeight(180)
                """,
                _DATA_GRID_IMPORTS,
            ),
        ),
        "data-grid-large-read-only": (
            "grid",
            _script(
                _DATA_GRID_MODEL_HELPER
                + """
                grid = fluentqt.DataGrid(globals().get("gallery_parent"))
                grid.setAccessibleName("Large data")
                grid.setFixedSize(680, 252)
                grid.setModel(LargeDataGridModel(grid))
                grid.setSelectionBehavior(
                    QAbstractItemView.SelectionBehavior.SelectRows
                )
                grid.setEditTriggers(QAbstractItemView.EditTrigger.NoEditTriggers)
                grid.horizontalHeader().setStretchLastSection(True)
                grid.setColumnWidth(0, 150)
                grid.setColumnWidth(1, 120)
                """,
                _DATA_GRID_IMPORTS,
            ),
        ),
        "data-grid-column-selection": (
            "grid",
            _script(
                _DATA_GRID_MODEL_HELPER
                + """
                grid = fluentqt.DataGrid(globals().get("gallery_parent"))
                grid.setAccessibleName("Projects")
                grid.setFixedSize(680, 252)
                model = make_project_data_grid_model(grid, False)
                grid.setModel(model)
                grid.setSelectionMode(fluentqt.SelectionMode.Extended)
                grid.setSelectionBehavior(
                    QAbstractItemView.SelectionBehavior.SelectRows
                )
                grid.setSortingEnabled(True)
                grid.sortByColumn(0, Qt.SortOrder.AscendingOrder)
                grid.horizontalHeader().setSectionsMovable(True)
                grid.setColumnWidth(0, 240)
                grid.setColumnWidth(1, 180)
                grid.setColumnWidth(2, 158)
                grid.setColumnWidth(3, 100)
                """,
                _DATA_GRID_IMPORTS,
            ),
        ),
        "data-grid-edit-validation": (
            "grid",
            _script(
                _DATA_GRID_VALIDATION_HELPER
                + """
                grid = fluentqt.DataGrid(globals().get("gallery_parent"))
                grid.setAccessibleName("Settings")
                grid.setFixedSize(680, 224)
                model = ValidatingDataGridModel(grid)
                model.setHorizontalHeaderLabels(("Setting", "Value", "Scope"))
                for row in (
                    ("Channel", "stable", "Workspace"),
                    ("Region", "eu-west", "Account"),
                    ("Mode", "Auto", "Session"),
                ):
                    model.appendRow([QStandardItem(value) for value in row])
                grid.setModel(model)
                grid.setItemDelegate(DataGridValidationDelegate(grid))
                grid.setEditTriggers(
                    QAbstractItemView.EditTrigger.DoubleClicked
                    | QAbstractItemView.EditTrigger.EditKeyPressed
                )
                grid.horizontalHeader().setStretchLastSection(True)
                grid.setColumnWidth(0, 180)
                grid.setColumnWidth(1, 220)
                """,
                _DATA_GRID_IMPORTS,
            ),
        ),
        "data-grid-checkable-rows": (
            "grid",
            _script(
                """
                grid = fluentqt.DataGrid(globals().get("gallery_parent"))
                grid.setAccessibleName("Release checklist")
                grid.setFixedSize(680, 268)
                grid.setAlternatingRowColors(True)
                model = QStandardItemModel(grid)
                model.setHorizontalHeaderLabels(("Task", "Owner", "Stage", "Estimate"))
                rows = (
                    ("Build macOS bundle", "Maya", "Ready", "15 min", Qt.CheckState.Checked),
                    ("Verify dark tokens", "Noah", "Ready", "20 min", Qt.CheckState.Checked),
                    ("Audit accessibility", "Priya", "In progress", "45 min",
                        Qt.CheckState.PartiallyChecked),
                    ("Sync PySide6 wheel", "Riley", "Queued", "30 min", Qt.CheckState.Unchecked),
                    ("Publish changelog", "Maya", "Queued", "15 min", Qt.CheckState.Unchecked),
                    ("Archive release notes", "Noah", "Queued", "10 min", Qt.CheckState.Unchecked),
                )
                for task, owner, stage, estimate, state in rows:
                    task_item = QStandardItem(task)
                    task_item.setCheckable(True)
                    task_item.setCheckState(state)
                    model.appendRow([
                        task_item,
                        QStandardItem(owner),
                        QStandardItem(stage),
                        QStandardItem(estimate),
                    ])
                grid.setModel(model)
                grid.setSelectionBehavior(QAbstractItemView.SelectionBehavior.SelectRows)
                grid.setEditTriggers(
                    QAbstractItemView.EditTrigger.DoubleClicked
                    | QAbstractItemView.EditTrigger.EditKeyPressed
                )
                grid.horizontalHeader().setStretchLastSection(True)
                grid.setColumnWidth(0, 240)
                grid.setColumnWidth(1, 120)
                grid.setColumnWidth(2, 140)
                """,
                _DATA_GRID_IMPORTS,
            ),
        ),
        "data-grid-custom-cells": (
            "grid",
            _script(
                _DATA_GRID_TEMPLATE_HELPER
                + """
                grid = fluentqt.DataGrid(globals().get("gallery_parent"))
                grid.setAccessibleName("Custom cell templates")
                grid.setFixedSize(700, 284)
                grid.verticalHeader().setDefaultSectionSize(48)
                proxy = QSortFilterProxyModel(grid)
                proxy.setSortRole(TemplateDataGridModel.SORT_ROLE)
                proxy.setSourceModel(TemplateDataGridModel(proxy))
                grid.setModel(proxy)
                grid.setItemDelegate(DataGridTemplateDelegate(grid))
                grid.setSelectionBehavior(QAbstractItemView.SelectionBehavior.SelectRows)
                grid.setSortingEnabled(True)
                grid.sortByColumn(0, Qt.SortOrder.AscendingOrder)
                grid.horizontalHeader().setStretchLastSection(True)
                grid.setColumnWidth(0, 76)
                grid.setColumnWidth(1, 196)
                grid.setColumnWidth(2, 106)
                grid.setColumnWidth(3, 168)
                """,
                _DATA_GRID_TEMPLATE_IMPORTS,
            ),
        ),
        "data-grid-advanced-options": (
            "panel",
            _script(
                _DATA_GRID_ADVANCED_MODEL_HELPER
                + """
                panel = QWidget(globals().get("gallery_parent"))
                panel.setMaximumWidth(860)
                row = QHBoxLayout(panel)
                row.setContentsMargins(0, 0, 0, 0)
                row.setSpacing(16)
                model = AdvancedDataGridModel(panel)
                grid = fluentqt.DataGrid(panel)
                grid.setAccessibleName("Advanced table view")
                grid.setMinimumWidth(460)
                grid.setFixedHeight(324)
                grid.setModel(model)
                grid.setPlaceholderText("No items to display")
                grid.setAlternatingRowColors(True)
                GLV = fluentqt.DataGrid.GridLinesVisibility
                grid.setGridLinesVisibility(GLV.Vertical)
                grid.verticalHeader().setDefaultSectionSize(30)
                grid.setSelectionBehavior(QAbstractItemView.SelectionBehavior.SelectRows)
                ET = QAbstractItemView.EditTrigger
                triggers = ET.DoubleClicked | ET.EditKeyPressed
                grid.setEditTriggers(triggers)
                grid.horizontalHeader().setStretchLastSection(True)
                grid.setColumnWidth(0, 64)
                grid.setColumnWidth(1, 160)
                grid.setColumnWidth(2, 130)
                row.addWidget(grid, 1)
                controls = QWidget(panel)
                controls.setFixedWidth(196)
                column = QVBoxLayout(controls)
                column.setContentsMargins(0, 0, 0, 0)
                column.setSpacing(10)
                density_label = fluentqt.Label("Density", controls)
                density_label.setFluentTypography(fluentqt.FontRole.Caption)
                column.addWidget(density_label)
                density = fluentqt.ComboBox(controls)
                density.setAccessibleName("Density")
                density.addItems(["Compact", "Standard", "Comfortable"])
                density.currentIndexChanged.connect(lambda idx:
                    grid.verticalHeader().setDefaultSectionSize((30, 36, 44)[idx]))
                column.addWidget(density)
                lines_label = fluentqt.Label("Grid lines", controls)
                lines_label.setFluentTypography(fluentqt.FontRole.Caption)
                column.addWidget(lines_label)
                lines = fluentqt.ComboBox(controls)
                lines.setAccessibleName("Grid lines")
                lines.addItems(["None", "Horizontal", "Vertical", "Both"])
                lines.setCurrentIndex(2)
                modes = (GLV.None_, GLV.Horizontal, GLV.Vertical, GLV.Both)
                lines.currentIndexChanged.connect(lambda i: grid.setGridLinesVisibility(modes[i]))
                column.addWidget(lines)
                banding = fluentqt.ToggleSwitch(controls)
                banding.setAccessibleName("Alternating rows")
                banding.setIsOn(True)
                banding.setOnContent("Alternating rows")
                banding.setOffContent("Alternating rows")
                banding.toggled.connect(grid.setAlternatingRowColors)
                column.addWidget(banding)
                editable = fluentqt.ToggleSwitch(controls)
                editable.setAccessibleName("Editable")
                editable.setIsOn(True)
                editable.setOnContent("Editable")
                editable.setOffContent("Read-only")
                editable.toggled.connect(lambda on: grid.setEditTriggers(
                    triggers if on else ET.NoEditTriggers))
                column.addWidget(editable)
                items_toggle = fluentqt.ToggleSwitch(controls)
                items_toggle.setAccessibleName("1,000 items")
                items_toggle.setIsOn(True)
                items_toggle.setOnContent("1,000 items")
                items_toggle.setOffContent("Empty")
                items_toggle.toggled.connect(lambda on: model.setEmpty(not on))
                column.addWidget(items_toggle)
                column.addStretch(1)
                row.addWidget(controls, 0, Qt.AlignmentFlag.AlignTop)
                """,
                _DATA_GRID_ADVANCED_IMPORTS,
            ),
        ),
        "data-grid-batch-edit": ("panel", _DATA_GRID_BATCH_SOURCE),
        "data-grid-order-totals": (
            "panel",
            _script(
                _DATA_GRID_ORDER_TOTALS_HELPER
                + """
                panel = QWidget(globals().get("gallery_parent"))
                panel.setObjectName("orderTotalsSample")
                panel.setMaximumWidth(760)
                layout = QVBoxLayout(panel)
                layout.setContentsMargins(0, 0, 0, 0)
                layout.setSpacing(10)
                model = OrderLinesModel(panel)
                proxy = QSortFilterProxyModel(panel)
                proxy.setSortRole(OrderLinesModel.SORT_ROLE)
                proxy.setDynamicSortFilter(True)
                proxy.setSourceModel(model)
                grid = fluentqt.DataGrid(panel)
                grid.setObjectName("orderTotalsGrid")
                grid.setAccessibleName("Order line items")
                grid.setFixedHeight(264)
                grid.setModel(proxy)
                grid.setSortingEnabled(True)
                grid.sortByColumn(3, Qt.SortOrder.DescendingOrder)
                grid.setClipboardPasteEnabled(True)
                grid.setAlternatingRowColors(True)
                grid.setGridLinesVisibility(fluentqt.DataGrid.GridLinesVisibility.Horizontal)
                grid.setSelectionBehavior(QAbstractItemView.SelectionBehavior.SelectItems)
                grid.setSelectionMode(fluentqt.SelectionMode.Extended)
                ET = QAbstractItemView.EditTrigger
                grid.setEditTriggers(ET.DoubleClicked | ET.EditKeyPressed | ET.AnyKeyPressed)
                grid.horizontalHeader().setStretchLastSection(True)
                grid.setColumnWidth(0, 240)
                grid.setColumnWidth(1, 130)
                grid.setColumnWidth(2, 110)
                layout.addWidget(grid)
                footer = QHBoxLayout()
                footer.setSpacing(8)
                summary = fluentqt.Label(panel)
                summary.setObjectName("orderTotalsSummary")
                summary.setFluentTypography(fluentqt.FontRole.Caption)
                summary.setTextColorRole(fluentqt.Label.TextColorRole.Secondary)
                summary.setWordWrap(True)
                footer.addWidget(summary, 1)
                paste_sample = fluentqt.Button("Paste 3 quantities", panel)
                paste_sample.setObjectName("orderPasteSampleButton")
                reset = fluentqt.Button("Reset", panel)
                reset.setObjectName("orderResetButton")
                footer.addWidget(paste_sample)
                footer.addWidget(reset)
                layout.addLayout(footer)

                def update_summary(*_):
                    summary.setText(f"{model.rowCount()} line items · Total: {model.formatted_total()}")

                def amounts_changed(_first, last, *_):
                    if last.column() == 3:
                        update_summary()

                grid.pasteRowsAppendRequested.connect(lambda required, _current: model.ensure_row_count(required))
                model.dataChanged.connect(amounts_changed)
                model.rowsInserted.connect(update_summary)
                model.modelReset.connect(update_summary)

                def apply_sample_paste():
                    top_qty = grid.model().index(0, 2)
                    grid.setCurrentIndex(top_qty)
                    grid.pasteText("4\\n6\\n2", top_qty)

                paste_sample.clicked.connect(apply_sample_paste)
                reset.clicked.connect(model.reset_defaults)
                update_summary()
                """,
                _DATA_GRID_ORDER_TOTALS_IMPORTS,
            ),
        ),
        "data-grid-hierarchy": ("panel", _PROJECT_GRID_SOURCE),
        "data-grid-copy": (
            "panel",
            _script(
                _COPY_PANEL + dedent("""
                grid = fluentqt.DataGrid(panel)
                grid.setAccessibleName("Service versions")
                grid.setEditTriggers(QAbstractItemView.EditTrigger.NoEditTriggers)
                grid.setSelectionMode(fluentqt.SelectionMode.Extended)
                grid.setCopyMenuEnabled(True)
                model = QStandardItemModel(grid)
                model.setHorizontalHeaderLabels(["Service", "Version", "Status"])
                model.appendRow([QStandardItem("Gateway"), QStandardItem("2.8.1"),
                                 QStandardItem("Ready")])
                model.appendRow([QStandardItem("Search"), QStandardItem("4.2.0"),
                                 QStandardItem("Updating")])
                model.appendRow([QStandardItem("Queue"), QStandardItem("3.1.5"),
                                 QStandardItem("Ready")])
                grid.setModel(model)
                grid.horizontalHeader().setStretchLastSection(True)
                grid.setColumnWidth(0, 164)
                grid.setFixedHeight(148)
                grid.setCurrentIndex(model.index(0, 0))
                cells = QItemSelection(model.index(0, 0), model.index(1, 1))
                grid.selectionModel().select(cells, QItemSelectionModel.ClearAndSelect)
                layout.addWidget(grid)

                copy = fluentqt.Button("Copy with headers", panel)
                copy.setObjectName("gridCopyWithHeaders")
                layout.addWidget(copy, 0, Qt.AlignLeading)
                copy.clicked.connect(lambda: grid.copySelection(True))
                grid.copyCompleted.connect(show_copy_result)
                """),
                _COPY_IMPORTS,
            ),
        ),
    },
)


register_source_samples(
    "flow-view",
    ("FlowView",),
    {
        "flow-view-basic": (
            "flow_view",
            _script(
                _PHOTO_MODEL_HELPER
                + """
                flow_view = fluentqt.FlowView(globals().get("gallery_parent"))
                flow_view.setFixedSize(540, 282)
                flow_view.setSelectionMode(fluentqt.SelectionMode.Single)
                flow_view.setDefaultItemSize(QSize(160, 118))
                flow_view.setMinimumItemSize(QSize(140, 100))
                flow_view.setMaximumItemSize(QSize(180, 128))
                flow_view.setHorizontalSpacing(10)
                flow_view.setVerticalSpacing(10)
                flow_view.setContentMargins(QMargins(8, 8, 8, 8))
                photo_delegate = PhotoDelegate(flow_view)
                flow_view.setItemDelegate(photo_delegate)
                model = make_photo_model((
                    ("Atrium", "architecture", "#378BC4", "#9AD9EA", QSize(160, 118)),
                    ("Harbor", "travel", "#1E6FD9", "#67D0D6", QSize(160, 118)),
                    ("Canyon", "landscape", "#C25B2B", "#F2B84B", QSize(160, 118)),
                    ("Studio", "workspace", "#7A5FC9", "#D794E6", QSize(160, 118)),
                    ("Garden", "nature", "#2F9E44", "#A9E34B", QSize(160, 118)),
                    ("Dawn", "morning", "#D96C75", "#F2C96B", QSize(160, 118)),
                    ("Transit", "city", "#375BA8", "#58B7E8", QSize(160, 118)),
                    ("Market", "street", "#91434A", "#E09552", QSize(160, 118)),
                    ("Cabin", "retreat", "#5B7535", "#CEA85B", QSize(160, 118)),
                ), flow_view, True)
                flow_view.setModel(model)
                flow_view.setSelectedIndex(0)
                """,
                _MODEL_IMPORTS,
            ),
        ),
        "flow-view-reorder": (
            "flow_view",
            _script(
                _PHOTO_MODEL_HELPER
                + """
                flow_view = fluentqt.FlowView(globals().get("gallery_parent"))
                flow_view.setFixedSize(540, 318)
                flow_view.setCanReorderItems(True)
                flow_view.setDefaultItemSize(QSize(150, 110))
                flow_view.setMinimumItemSize(QSize(112, 92))
                flow_view.setHorizontalSpacing(10)
                flow_view.setVerticalSpacing(10)
                flow_view.setContentMargins(QMargins(8, 8, 8, 8))
                photo_delegate = PhotoDelegate(flow_view)
                flow_view.setItemDelegate(photo_delegate)
                model = make_photo_model((
                    ("Loft", "interior", "#5D7FB8", "#C9DBF2", QSize(148, 104)),
                    ("Ridge", "wide", "#24748F", "#8CCFA5", QSize(210, 118)),
                    ("Cafe", "street", "#A95B45", "#E9B87A", QSize(132, 132)),
                    ("Mist", "forest", "#3C7552", "#AFC98E", QSize(172, 148)),
                    ("Gallery", "exhibit", "#666A86", "#D9D7EA", QSize(122, 104)),
                    ("Canal", "water", "#2D73A3", "#9AD8E5", QSize(190, 126)),
                    ("Trail", "nature", "#70832F", "#E2C458", QSize(156, 116)),
                    ("Arcade", "night", "#573A9B", "#DC72C8", QSize(198, 140)),
                    ("Pier", "coast", "#2F808F", "#E0C17E", QSize(136, 106)),
                ), flow_view, True)
                flow_view.setModel(model)
                flow_view.setSelectedIndex(1)
                """,
                _MODEL_IMPORTS,
            ),
        ),
        "flow-view-scroll-bounce": (
            "flow_view",
            _script(
                _PHOTO_MODEL_HELPER
                + """
                flow_view = fluentqt.FlowView(globals().get("gallery_parent"))
                flow_view.setFixedSize(420, 238)
                flow_view.setHeaderText("Contained flow")
                flow_view.setDefaultItemSize(QSize(126, 88))
                flow_view.setMinimumItemSize(QSize(112, 80))
                flow_view.setMaximumItemSize(QSize(146, 102))
                flow_view.setHorizontalSpacing(10)
                flow_view.setVerticalSpacing(10)
                flow_view.setContentMargins(QMargins(8, 8, 8, 8))
                flow_view.setScrollChainingEnabled(False)
                flow_view.setOverscrollEnabled(True)
                flow_view.setItemDelegate(PhotoDelegate(flow_view))
                palette = tuple(
                    QColor(value)
                    for value in (
                        "#0078D4", "#038387", "#CA5010",
                        "#8764B8", "#C239B3", "#498205",
                    )
                )
                photos = []
                for index in range(18):
                    photos.append((
                        f"Tile {index + 1}",
                        "",
                        palette[index % len(palette)],
                        palette[(index + 2) % len(palette)].lighter(135),
                        QSize(126 + (index % 3) * 12, 88 + (index % 2) * 12),
                    ))
                model = make_photo_model(photos, flow_view)
                flow_view.setModel(model)
                flow_view.setSelectedIndex(0)
                """,
                _MODEL_IMPORTS,
            ),
        ),
        "flow-view-placeholder": (
            "flow_view",
            _script(
                """
                flow_view = fluentqt.FlowView(globals().get("gallery_parent"))
                flow_view.setFixedSize(420, 178)
                flow_view.setHeaderText("Uploads")
                flow_view.setPlaceholderText("No queued uploads")
                flow_view.setModel(QStandardItemModel(flow_view))
                """,
                "from PySide6.QtGui import QStandardItemModel",
            ),
        ),
    },
)


register_source_samples(
    "grid-view",
    ("GridView",),
    {
        "grid-view-basic": (
            "grid_view",
            _script(
                _PHOTO_MODEL_HELPER
                + """
                grid_view = fluentqt.GridView(globals().get("gallery_parent"))
                grid_view.setAccessibleName("Photo grid")
                grid_view.setFixedSize(508, 256)
                grid_view.setCellSize(QSize(150, 112))
                grid_view.setMaxColumns(3)
                grid_view.setHorizontalSpacing(10)
                grid_view.setVerticalSpacing(10)
                photo_delegate = PhotoDelegate(grid_view, QSize(150, 112))
                grid_view.setItemDelegate(photo_delegate)
                model = make_photo_model((
                    ("Sunrise", "Warm", "#F7975B", "#F2C94C", QSize(150, 112)),
                    ("Ocean", "Blue", "#1E6FD9", "#6FD1F2", QSize(150, 112)),
                    ("Forest", "Green", "#2F9E44", "#A9E34B", QSize(150, 112)),
                    ("Dusk", "Violet", "#6B4FA2", "#C26FB8", QSize(150, 112)),
                    ("Desert", "Amber", "#C86B2D", "#E8C06E", QSize(150, 112)),
                    ("Glacier", "Ice", "#3D8BA3", "#B3E5E8", QSize(150, 112)),
                    ("Meadow", "Spring", "#6FA82F", "#D4E67A", QSize(150, 112)),
                    ("Harbor", "Teal", "#1C6E8C", "#73C8D0", QSize(150, 112)),
                ), grid_view, True)
                grid_view.setModel(model)
                grid_view.setSelectedIndex(0)
                """,
                _MODEL_IMPORTS,
            ),
        ),
        "grid-view-multi-select": (
            "grid_view",
            _script(
                _PHOTO_MODEL_HELPER
                + """
                grid_view = fluentqt.GridView(globals().get("gallery_parent"))
                grid_view.setAccessibleName("Select photos")
                grid_view.setFixedSize(508, 256)
                grid_view.setCellSize(QSize(150, 112))
                grid_view.setMaxColumns(3)
                grid_view.setHorizontalSpacing(10)
                grid_view.setVerticalSpacing(10)
                grid_view.setSelectionMode(fluentqt.SelectionMode.Multiple)
                grid_view.setItemDelegate(
                    PhotoDelegate(grid_view, QSize(150, 112), True)
                )
                model = make_photo_model((
                    ("Sunrise", "Warm", "#F7975B", "#F2C94C", QSize(150, 112)),
                    ("Ocean", "Blue", "#1E6FD9", "#6FD1F2", QSize(150, 112)),
                    ("Forest", "Green", "#2F9E44", "#A9E34B", QSize(150, 112)),
                    ("Dusk", "Violet", "#6B4FA2", "#C26FB8", QSize(150, 112)),
                    ("Desert", "Amber", "#C86B2D", "#E8C06E", QSize(150, 112)),
                    ("Glacier", "Ice", "#3D8BA3", "#B3E5E8", QSize(150, 112)),
                    ("Meadow", "Spring", "#6FA82F", "#D4E67A", QSize(150, 112)),
                    ("Harbor", "Teal", "#1C6E8C", "#73C8D0", QSize(150, 112)),
                ), grid_view, True)
                grid_view.setModel(model)
                selection = grid_view.selectionModel()
                for row in (0, 2, 5):
                    selection.select(
                        model.index(row, 0),
                        QItemSelectionModel.SelectionFlag.Select,
                    )
                """,
                _MODEL_IMPORTS,
            ),
        ),
        "grid-view-reorder": (
            "grid_view",
            _script(
                _PHOTO_MODEL_HELPER
                + """
                grid_view = fluentqt.GridView(globals().get("gallery_parent"))
                grid_view.setAccessibleName("Reorder photos")
                grid_view.setFixedSize(508, 256)
                grid_view.setCellSize(QSize(150, 112))
                grid_view.setMaxColumns(3)
                grid_view.setHorizontalSpacing(10)
                grid_view.setVerticalSpacing(10)
                grid_view.setSelectionMode(fluentqt.SelectionMode.Multiple)
                grid_view.setCanReorderItems(True)
                grid_view.setItemDelegate(
                    PhotoDelegate(grid_view, QSize(150, 112), True)
                )
                model = make_photo_model((
                    ("Sunrise", "Warm", "#F7975B", "#F2C94C", QSize(150, 112)),
                    ("Ocean", "Blue", "#1E6FD9", "#6FD1F2", QSize(150, 112)),
                    ("Forest", "Green", "#2F9E44", "#A9E34B", QSize(150, 112)),
                    ("Dusk", "Violet", "#6B4FA2", "#C26FB8", QSize(150, 112)),
                    ("Desert", "Amber", "#C86B2D", "#E8C06E", QSize(150, 112)),
                    ("Glacier", "Ice", "#3D8BA3", "#B3E5E8", QSize(150, 112)),
                    ("Meadow", "Spring", "#6FA82F", "#D4E67A", QSize(150, 112)),
                    ("Harbor", "Teal", "#1C6E8C", "#73C8D0", QSize(150, 112)),
                ), grid_view, True)
                grid_view.setModel(model)
                selection = grid_view.selectionModel()
                for row in (1, 3):
                    selection.select(
                        model.index(row, 0),
                        QItemSelectionModel.SelectionFlag.Select,
                    )
                """,
                _MODEL_IMPORTS,
            ),
        ),
        "grid-view-scroll-bounce": (
            "grid_view",
            _script(
                _PHOTO_MODEL_HELPER
                + """
                grid_view = fluentqt.GridView(globals().get("gallery_parent"))
                grid_view.setAccessibleName("Scrollable grid")
                grid_view.setFixedSize(410, 238)
                grid_view.setHeaderText("Contained grid")
                grid_view.setScrollChainingEnabled(False)
                grid_view.setOverscrollEnabled(True)
                grid_view.setCellSize(QSize(118, 88))
                grid_view.setMaxColumns(3)
                grid_view.setHorizontalSpacing(10)
                grid_view.setVerticalSpacing(10)
                grid_view.setItemDelegate(
                    PhotoDelegate(grid_view, QSize(118, 88))
                )
                palette = tuple(
                    QColor(value)
                    for value in (
                        "#0078D4", "#038387", "#CA5010",
                        "#8764B8", "#C239B3", "#498205",
                    )
                )
                photos = []
                for index in range(18):
                    photos.append((
                        f"Cell {index + 1}",
                        "",
                        palette[index % len(palette)],
                        palette[(index + 3) % len(palette)].lighter(135),
                        QSize(118, 88),
                    ))
                model = make_photo_model(photos, grid_view)
                grid_view.setModel(model)
                grid_view.setSelectedIndex(0)
                """,
                _MODEL_IMPORTS,
            ),
        ),
        "grid-view-placeholder": (
            "grid_view",
            _script(
                """
                grid_view = fluentqt.GridView(globals().get("gallery_parent"))
                grid_view.setAccessibleName("Pinned photos")
                grid_view.setFixedSize(410, 178)
                grid_view.setHeaderText("Pinned photos")
                grid_view.setPlaceholderText("No pinned photos")
                grid_view.setModel(QStandardItemModel(grid_view))
                """,
                "from PySide6.QtGui import QStandardItemModel",
            ),
        ),
    },
)


register_source_samples(
    "split-view",
    ("SplitView", "SplitViewPaneOptions"),
    {
        "split-view-basic": (
            "split_view",
            _script(
                _GRADIENT_PANE_HELPER
                + """
                split_view = fluentqt.SplitView(globals().get("gallery_parent"))
                split_view.setFixedSize(460, 168)
                split_view.addOwnedPane(
                    make_gradient_pane("Pane 1", "#1E6FD9", "#6FD1F2")
                )
                split_view.addOwnedPane(
                    make_gradient_pane("Pane 2", "#2F9E44", "#A9E34B")
                )
                split_view.addOwnedPane(
                    make_gradient_pane("Pane 3", "#F7975B", "#F2C94C")
                )
                for index in range(3):
                    split_view.setPaneMinimumSize(index, 96)
                split_view.setPanePreferredSize(0, 150)
                split_view.setPanePreferredSize(1, 150)
                split_view.setPaneFill(2, True)
                """,
                _GRADIENT_IMPORTS,
            ),
        ),
        "split-view-vertical-constraints": (
            "split_view",
            _script(
                _GRADIENT_PANE_HELPER
                + """
                split_view = fluentqt.SplitView(globals().get("gallery_parent"))
                split_view.setFixedSize(360, 320)
                split_view.setOrientation(Qt.Orientation.Vertical)
                split_view.setHandleWidth(6)
                split_view.addOwnedPane(
                    make_gradient_pane("Top 110", "#1E6FD9", "#6FD1F2"),
                    fluentqt.SplitViewPaneOptions(80, 110, 150, False),
                )
                split_view.addOwnedPane(
                    make_gradient_pane("Fill pane", "#2F9E44", "#A9E34B"),
                    fluentqt.SplitViewPaneOptions(90, 160, 500, True),
                )
                split_view.addOwnedPane(
                    make_gradient_pane("Bottom max 140", "#F7975B", "#F2C94C"),
                    fluentqt.SplitViewPaneOptions(60, 120, 140, False),
                )
                """,
                _GRADIENT_IMPORTS,
            ),
        ),
        "split-view-hidden-pane": (
            "root",
            _script(
                _GRADIENT_PANE_HELPER
                + """
                root = QWidget()
                layout = QVBoxLayout(root)
                split_view = fluentqt.SplitView(root)
                split_view.setFixedSize(460, 160)
                first = make_gradient_pane("Nav", "#1E6FD9", "#6FD1F2")
                details = make_gradient_pane("Details", "#8764B8", "#C26FB8")
                fill = make_gradient_pane("Content", "#2F9E44", "#A9E34B")
                split_view.addOwnedPane(first, fluentqt.SplitViewPaneOptions(60, 120, 240, False))
                split_view.addOwnedPane(details, fluentqt.SplitViewPaneOptions(60, 150, 260, False))
                split_view.addOwnedPane(fill, fluentqt.SplitViewPaneOptions(60, 180, 500, True))

                controls = QWidget(root)
                controls_layout = QHBoxLayout(controls)
                controls_layout.setContentsMargins(0, 0, 0, 0)
                controls_layout.setSpacing(8)
                controls_layout.setAlignment(
                    Qt.AlignmentFlag.AlignLeft | Qt.AlignmentFlag.AlignVCenter
                )
                toggle = fluentqt.Button("Hide details", controls)
                toggle.setFluentStyle(fluentqt.Button.ButtonStyle.Accent)
                status = fluentqt.Label("Pane count: 3, details visible", controls)
                status.setFluentTypography(fluentqt.FontRole.Body)
                status.setTextColorRole(fluentqt.Label.TextColorRole.Primary)

                def toggle_details():
                    visible = details.isHidden()
                    details.setVisible(visible)
                    toggle.setText("Hide details" if visible else "Show details")
                    status.setText(
                        "Pane count: 3, details visible"
                        if visible
                        else "Pane count: 3, details hidden"
                    )

                toggle.clicked.connect(toggle_details)
                controls_layout.addWidget(toggle)
                controls_layout.addWidget(status)
                layout.addWidget(split_view)
                layout.addWidget(controls)
                """,
                _GRADIENT_IMPORTS,
            ),
        ),
    },
)


register_source_samples(
    "stack-view",
    ("StackView",),
    {
        "stack-view-basic": (
            "root",
            _script(
                _GRADIENT_PANE_HELPER
                + """
                root = QWidget()
                layout = QVBoxLayout(root)
                stack_view = fluentqt.StackView(root)
                stack_view.setFixedSize(360, 150)
                stack_view.setInitialOwnedItem(
                    make_gradient_pane("Page 1", "#1E6FD9", "#6FD1F2")
                )
                controls = QWidget(root)
                controls_layout = QHBoxLayout(controls)
                controls_layout.setContentsMargins(0, 0, 0, 0)
                controls_layout.setSpacing(8)
                controls_layout.setAlignment(
                    Qt.AlignmentFlag.AlignLeft | Qt.AlignmentFlag.AlignVCenter
                )
                push = fluentqt.Button("Push page", controls)
                push.setFluentStyle(fluentqt.Button.ButtonStyle.Accent)
                pop = fluentqt.Button("Pop page", controls)
                status = fluentqt.Label("Depth: 1", controls)
                status.setFluentTypography(fluentqt.FontRole.Body)
                status.setTextColorRole(fluentqt.Label.TextColorRole.Primary)
                palette = (
                    ("#2F9E44", "#A9E34B"),
                    ("#F7975B", "#F2C94C"),
                    ("#8764B8", "#C26FB8"),
                )

                def push_page():
                    depth = stack_view.depth()
                    colors = palette[(depth - 1) % len(palette)]
                    stack_view.pushOwnedItem(
                        make_gradient_pane(
                            "Page {0}".format(depth + 1), colors[0], colors[1]
                        )
                    )

                push.clicked.connect(push_page)
                pop.clicked.connect(stack_view.pop)
                stack_view.depthChanged.connect(
                    lambda depth, label=status: label.setText(
                        "Depth: {0}".format(depth)
                    )
                )
                controls_layout.addWidget(push)
                controls_layout.addWidget(pop)
                controls_layout.addWidget(status)
                layout.addWidget(stack_view)
                layout.addWidget(controls)
                """,
                _GRADIENT_IMPORTS,
            ),
        ),
        "stack-view-transition-type": (
            "root",
            _script(
                _GRADIENT_PANE_HELPER
                + """
                root = QWidget()
                layout = QVBoxLayout(root)
                stack_view = fluentqt.StackView(root)
                stack_view.setFixedSize(360, 150)
                stack_view.setTransitionDuration(220)
                stack_view.setTransitionType(
                    fluentqt.StackView.StackViewTransitionType.ScaleFade
                )
                stack_view.setInitialOwnedItem(
                    make_gradient_pane("Root", "#1E6FD9", "#6FD1F2")
                )
                controls = QWidget(root)
                controls_layout = QHBoxLayout(controls)
                controls_layout.setContentsMargins(0, 0, 0, 0)
                controls_layout.setSpacing(8)
                controls_layout.setAlignment(
                    Qt.AlignmentFlag.AlignLeft | Qt.AlignmentFlag.AlignVCenter
                )
                scale = fluentqt.Button("ScaleFade", controls)
                slide = fluentqt.Button("SlideFade", controls)
                push = fluentqt.Button("Push", controls)
                push.setFluentStyle(fluentqt.Button.ButtonStyle.Accent)
                pop = fluentqt.Button("Pop", controls)
                scale.clicked.connect(
                    lambda: stack_view.setTransitionType(
                        fluentqt.StackView.StackViewTransitionType.ScaleFade
                    )
                )
                slide.clicked.connect(
                    lambda: stack_view.setTransitionType(
                        fluentqt.StackView.StackViewTransitionType.SlideFade
                    )
                )
                push.clicked.connect(
                    lambda: stack_view.pushOwnedItem(
                        make_gradient_pane(
                            "Page {0}".format(stack_view.depth() + 1),
                            "#8764B8",
                            "#C26FB8",
                        )
                    )
                )
                pop.clicked.connect(stack_view.pop)
                controls_layout.addWidget(scale)
                controls_layout.addWidget(slide)
                controls_layout.addWidget(push)
                controls_layout.addWidget(pop)
                layout.addWidget(stack_view)
                layout.addWidget(controls)
                """,
                _GRADIENT_IMPORTS,
            ),
        ),
        "stack-view-replace-pop-to-root": (
            "root",
            _script(
                _GRADIENT_PANE_HELPER
                + """
                root = QWidget()
                layout = QVBoxLayout(root)
                stack_view = fluentqt.StackView(root)
                stack_view.setFixedSize(360, 150)
                stack_view.setTransitionAnimationEnabled(False)
                stack_view.setInitialOwnedItem(
                    make_gradient_pane("Root", "#1E6FD9", "#6FD1F2")
                )
                stack_view.pushOwnedItem(
                    make_gradient_pane("Details", "#2F9E44", "#A9E34B")
                )
                controls = QWidget(root)
                controls_layout = QHBoxLayout(controls)
                controls_layout.setContentsMargins(0, 0, 0, 0)
                controls_layout.setSpacing(8)
                controls_layout.setAlignment(
                    Qt.AlignmentFlag.AlignLeft | Qt.AlignmentFlag.AlignVCenter
                )
                replace = fluentqt.Button("Replace current", controls)
                replace.setFluentStyle(fluentqt.Button.ButtonStyle.Accent)
                to_root = fluentqt.Button("Pop to root", controls)
                status = fluentqt.Label("Depth: 2", controls)
                status.setFluentTypography(fluentqt.FontRole.Body)
                status.setTextColorRole(fluentqt.Label.TextColorRole.Primary)
                replace.clicked.connect(
                    lambda: stack_view.replaceOwnedItem(
                        make_gradient_pane("Replacement", "#F7975B", "#F2C94C")
                    )
                )
                to_root.clicked.connect(stack_view.popToRoot)
                stack_view.depthChanged.connect(
                    lambda depth, label=status: label.setText(
                        "Depth: {0}".format(depth)
                    )
                )
                controls_layout.addWidget(replace)
                controls_layout.addWidget(to_root)
                controls_layout.addWidget(status)
                layout.addWidget(stack_view)
                layout.addWidget(controls)
                """,
                _GRADIENT_IMPORTS,
            ),
        ),
    },
)


PROJECT_TREE_OPTIONS = dedent(
    """
    tree.setHeaderHidden(False)
    tree.setModel(model)
    tree.header().setSortIndicator(0, Qt.AscendingOrder)
    tree.setSortingEnabled(True)
    tree.expandAll()

    def bind_choice(choice, values, apply):
        def update(index):
            if 0 <= index < len(values):
                apply(values[index])

        choice.currentIndexChanged.connect(update)
        update(choice.currentIndex())

    GLV = fluentqt.TreeView.GridLinesVisibility
    modes = (GLV.None_, GLV.Horizontal, GLV.Vertical, GLV.Both)
    bind_choice(density, (30, 36, 44), tree.setDefaultRowHeight)
    bind_choice(lines, modes, tree.setGridLinesVisibility)
    tree.setAlternatingRowColors(banding.isOn())
    banding.toggled.connect(tree.setAlternatingRowColors)

    # Only Owner and Status are editable in the model.
    ET = QAbstractItemView.EditTrigger
    editable.toggled.connect(
        lambda on: tree.setEditTriggers(
            ET.DoubleClicked | ET.EditKeyPressed if on else ET.NoEditTriggers
        )
    )
    """
)


register_source_samples(
    "tree-view",
    ("TreeView",),
    {
        "tree-view-projects": (
            "panel",
            _script(
                _PROJECT_CONTROLS + dedent("""
                density = add_choice(
                    "treeDensity", "Density", ["Compact", "Standard", "Comfortable"]
                )
                lines = add_choice(
                    "treeGridLines", "Grid lines", ["None", "Horizontal", "Vertical", "Both"]
                )
                banding = add_toggle("treeAlternatingRows", "Alternating rows", True)
                editable = add_toggle("treeEditable", "Editable", False)
                tree = fluentqt.TreeView(panel)
                tree.setObjectName("treeProjectTasks")
                tree.setBackgroundVisible(False)
                tree.setBorderVisible(False)
                tree.setAccessibleName("Project tasks")
                tree.setSelectionIndicatorVisible(True)
                tree.setFixedHeight(296)
                layout.addWidget(tree)

                model = QStandardItemModel(tree)
                model.setHorizontalHeaderLabels(["Project", "Owner", "Status", "Tasks"])
                numeric = Qt.AlignRight | Qt.AlignVCenter
                model.setHeaderData(3, Qt.Horizontal, int(numeric), Qt.TextAlignmentRole)
                root = model.invisibleRootItem()

                def add(group, name, owner, status, tasks):
                    title = QStandardItem(name)
                    title.setCheckable(True)
                    title.setEditable(False)
                    if group is root:
                        font = title.font()
                        font.setWeight(QFont.DemiBold)
                        title.setFont(font)
                    count = QStandardItem()
                    count.setEditable(False)
                    count.setData(tasks, Qt.DisplayRole)
                    count.setTextAlignment(numeric)
                    group.appendRow([title, QStandardItem(owner), QStandardItem(status), count])
                    return title

                desktop = add(root, "Desktop", "Maya", "In review", 16)
                add(desktop, "Navigation", "Kai", "Done", 8).setCheckState(Qt.Checked)
                tables = add(desktop, "Tables", "Ian", "In review", 5)
                add(desktop, "Settings", "Ada", "Active", 3)
                mobile = add(root, "Mobile", "Noah", "Active", 12)
                add(mobile, "Search", "Sam", "Active", 10)
                add(mobile, "Alerts", "Jade", "Done", 2)
                """)
                + PROJECT_TREE_OPTIONS
                + dedent("""
                for column, width in enumerate([220, 108, 128, 88]):
                    tree.setColumnWidth(column, width)
                tree.setSelectedItem(tables.index())
                """),
                "from PySide6.QtCore import Qt\n"
                "from PySide6.QtGui import QFont, QStandardItem, QStandardItemModel\n"
                "from PySide6.QtWidgets import QAbstractItemView, QHBoxLayout, QVBoxLayout, QWidget",
            ),
        ),
        "tree-view-column-headers": (
            "group",
            _script(
                """
                group = QWidget(globals().get("gallery_parent"))
                layout = QVBoxLayout(group)
                layout.setContentsMargins(0, 0, 0, 0)
                layout.setSpacing(0)
                layout.setAlignment(Qt.AlignTop)
                heading = fluentqt.Label("Files", group)
                heading.setObjectName("externalTreeHeader")
                layout.addWidget(heading)
                tree = fluentqt.TreeView(group)
                tree.setObjectName("treeColumnHeaders")
                tree.setBackgroundVisible(False)
                tree.setBorderVisible(False)
                tree.setHeaderlessTopInset(0)
                tree.setHeaderHidden(False)
                tree.setAccessibleName("Files with column headers")
                tree.setFixedHeight(220)
                model = QStandardItemModel(tree)
                model.setHorizontalHeaderLabels(["Name", "Size"])
                folder = QStandardItem("Documents")
                folder.appendRow([QStandardItem("Report.txt"), QStandardItem("12 KB")])
                folder.appendRow([QStandardItem("Notes.txt"), QStandardItem("8 KB")])
                model.appendRow([folder, QStandardItem("Folder")])
                tree.setModel(model)
                tree.header().setStretchLastSection(True)
                tree.expandAll()
                tree.resizeColumnToContents(0)
                toggle = fluentqt.Button("Toggle column headers", group)
                toggle.clicked.connect(lambda: tree.setHeaderHidden(not tree.isHeaderHidden()))
                layout.addWidget(tree)
                layout.addSpacing(8)
                layout.addWidget(toggle, 0, Qt.AlignLeading)
                """,
                _MODEL_IMPORTS,
            ),
        ),
        "tree-view-basic": (
            "tree",
            _script(
                _TREE_MODEL_HELPER
                + _TREE_DELEGATE_HELPER
                + dedent("""
                tree = fluentqt.TreeView(globals().get("gallery_parent"))
                tree.setHeaderHidden(True)
                tree.setFixedHeight(252)
                tree.setAccessibleName("Folders")
                tree.setBackgroundVisible(False)
                tree.setBorderVisible(False)
                row_delegate = TreeRowDelegate(tree, 36)
                tree.setItemDelegate(row_delegate)
                model = make_tree_model(tree)
                tree.setModel(model)
                tree.expandAll()
                tree.setSelectedItem(model.index(0, 0))
                """),
                _MODEL_IMPORTS,
            ),
        ),
        "tree-view-checkboxes": (
            "tree",
            _script(
                _TREE_MODEL_HELPER
                + _TREE_DELEGATE_HELPER
                + dedent("""
                tree = fluentqt.TreeView(globals().get("gallery_parent"))
                tree.setHeaderHidden(True)
                tree.setFixedHeight(258)
                tree.setAccessibleName("Sync settings")
                tree.setBackgroundVisible(False)
                tree.setBorderVisible(False)
                row_delegate = TreeRowDelegate(tree, 36)
                row_delegate.setCheckBoxVisible(True)
                tree.setItemDelegate(row_delegate)

                def leaf(text, state, glyph, color):
                    item = make_tree_item(text, glyph, color)
                    item.setCheckable(True)
                    item.setCheckState(state)
                    return item

                def group(text, state):
                    item = make_tree_item(text, "\ue838", "#CA8A1A")
                    item.setCheckable(True)
                    item.setCheckState(state)
                    return item

                model = QStandardItemModel(tree)
                sync = group("Sync these settings", Qt.CheckState.PartiallyChecked)
                sync.appendRow(leaf("Passwords", Qt.CheckState.Checked, "\ue718", "#498205"))
                sync.appendRow(leaf("Bookmarks", Qt.CheckState.Checked, "\ue734", "#CA5010"))
                sync.appendRow(leaf("History", Qt.CheckState.Unchecked, "\ue787", "#8764B8"))
                model.appendRow(sync)

                notify = group("Notifications", Qt.CheckState.Checked)
                notify.appendRow(leaf("Email", Qt.CheckState.Checked, "\ue715", "#0078D4"))
                notify.appendRow(leaf("Messages", Qt.CheckState.Checked, "\ue8bd", "#038387"))
                model.appendRow(notify)

                privacy = group("Privacy", Qt.CheckState.Unchecked)
                privacy.appendRow(leaf("Location", Qt.CheckState.Unchecked, "\ue707", "#D83B01"))
                privacy.appendRow(leaf("Camera", Qt.CheckState.Unchecked, "\ue722", "#2D7D9A"))
                privacy.appendRow(leaf("Microphone", Qt.CheckState.Unchecked, "\ue720", "#5C2D91"))
                model.appendRow(privacy)

                tree.setModel(model)
                tree.expandAll()
                """),
                _MODEL_IMPORTS,
            ),
        ),
        "tree-view-reorder": (
            "tree",
            _script(
                _TREE_MODEL_HELPER
                + _TREE_DELEGATE_HELPER
                + dedent("""
                tree = fluentqt.TreeView(globals().get("gallery_parent"))
                tree.setHeaderHidden(True)
                tree.setFixedHeight(252)
                tree.setBackgroundVisible(False)
                tree.setBorderVisible(False)
                tree.setCanReorderItems(True)
                row_delegate = TreeRowDelegate(tree, 36)
                tree.setItemDelegate(row_delegate)
                model = make_tree_model(tree)
                tree.setModel(model)
                tree.expandAll()
                """),
                _MODEL_IMPORTS,
            ),
        ),
        "tree-view-indicator-motion": (
            "root",
            _script(
                _TREE_MODEL_HELPER
                + _TREE_DELEGATE_HELPER
                + dedent("""
                root = QWidget()
                layout = QVBoxLayout(root)
                tree = fluentqt.TreeView(root)
                tree.setHeaderHidden(True)
                tree.setFixedHeight(238)
                tree.setAccessibleName("Folders and documents")
                tree.setBackgroundVisible(False)
                tree.setBorderVisible(False)
                tree.setSelectionIndicatorVisible(True)
                tree.setIndicatorMotionAnimationEnabled(True)
                row_delegate = TreeRowDelegate(tree, 36)
                tree.setItemDelegate(row_delegate)
                model = make_tree_model(tree)
                tree.setModel(model)
                tree.expandAll()
                parent_index = model.index(0, 0)
                child_index = model.index(0, 0, parent_index)
                sibling_index = model.index(1, 0, parent_index)
                tree.setSelectedItem(parent_index)

                controls = QWidget(root)
                controls_layout = QHBoxLayout(controls)
                controls_layout.setContentsMargins(0, 0, 0, 0)
                controls_layout.setSpacing(8)
                controls_layout.setAlignment(
                    Qt.AlignmentFlag.AlignLeft | Qt.AlignmentFlag.AlignVCenter
                )
                for text, index in (
                    ("Parent", parent_index),
                    ("Child", child_index),
                    ("Sibling", sibling_index),
                ):
                    button = fluentqt.Button(text, controls)
                    button.clicked.connect(
                        lambda _checked=False, value=index: tree.setSelectedItem(value)
                    )
                    controls_layout.addWidget(button)

                status = fluentqt.Label("Transition: none", controls)
                status.setFluentTypography(fluentqt.FontRole.Body)
                status.setTextColorRole(fluentqt.Label.TextColorRole.Primary)
                status.setText("Transition: same level")
                status.setMinimumWidth(max(status.minimumWidth(), status.sizeHint().width()))
                status.setText("Transition: none")
                controls_layout.addWidget(status)

                def update_status():
                    transition = tree.indicatorHierarchyTransition()
                    values = {
                        fluentqt.TreeView.IndicatorHierarchyTransition.Inward: "inward",
                        fluentqt.TreeView.IndicatorHierarchyTransition.Outward: "outward",
                        fluentqt.TreeView.IndicatorHierarchyTransition.SameLevel: "same level",
                        fluentqt.TreeView.IndicatorHierarchyTransition.None_: "none",
                    }
                    status.setText("Transition: {0}".format(values.get(transition, "none")))

                tree.indicatorHierarchyTransitionChanged.connect(
                    update_status
                )
                update_status()
                layout.addWidget(tree)
                layout.addWidget(controls)
                """),
                _MODEL_IMPORTS,
            ),
        ),
        "tree-view-scroll-bounce": (
            "tree",
            _script(
                _TREE_MODEL_HELPER
                + _TREE_DELEGATE_HELPER
                + dedent("""
                tree = fluentqt.TreeView(globals().get("gallery_parent"))
                tree.setHeaderHidden(True)
                tree.setFixedHeight(258)
                tree.setBackgroundVisible(False)
                tree.setBorderVisible(False)
                tree.setScrollChainingEnabled(False)
                tree.setOverscrollEnabled(True)
                tree.setAccessibleName("Folders and documents")
                tree.setStickyParentEnabled(True)
                row_delegate = TreeRowDelegate(tree, 36)
                tree.setItemDelegate(row_delegate)
                model = QStandardItemModel(tree)
                for folder_index in range(9):
                    folder = make_tree_item(
                        "Folder {0}".format(folder_index + 1),
                        "\ue838",
                        "#CA8A1A",
                    )
                    for file_index in range(3):
                        folder.appendRow(make_tree_item(
                            "Document {0}.{1}".format(folder_index + 1, file_index + 1),
                            "\ue8a5",
                            "#528BC4",
                        ))
                    model.appendRow(folder)
                tree.setModel(model)
                tree.expandAll()
                tree.setSelectedItem(model.index(0, 0))
                """),
                _MODEL_IMPORTS,
            ),
        ),
        "tree-view-copy": (
            "panel",
            _script(
                _COPY_PANEL + dedent("""
                tree = fluentqt.TreeView(panel)
                tree.setAccessibleName("Shared documents")
                tree.setBackgroundVisible(False)
                tree.setBorderVisible(False)
                tree.setHeaderHidden(False)
                tree.setEditTriggers(QAbstractItemView.EditTrigger.NoEditTriggers)
                tree.setSelectionMode(fluentqt.SelectionMode.Extended)
                tree.setCopyMenuEnabled(True)
                model = QStandardItemModel(tree)
                model.setHorizontalHeaderLabels(["Name", "Owner", "Size"])
                folder = QStandardItem("Design")
                folder.appendRow([QStandardItem("Brief.pdf"), QStandardItem("Maya"),
                                  QStandardItem("84 KB")])
                folder.appendRow([QStandardItem("Logo.svg"), QStandardItem("Kai"),
                                  QStandardItem("12 KB")])
                model.appendRow([folder, QStandardItem("Maya"), QStandardItem("96 KB")])
                model.appendRow([QStandardItem("Notes.txt"), QStandardItem("Sam"),
                                 QStandardItem("2 KB")])
                tree.setModel(model)
                tree.setColumnWidth(0, 196)
                tree.setFixedHeight(168)
                tree.expandAll()
                first = folder.child(0).index()
                tree.setCurrentIndex(first)
                rows = QItemSelection(first, folder.child(1).index())
                tree.selectionModel().select(
                    rows, QItemSelectionModel.ClearAndSelect | QItemSelectionModel.Rows
                )
                layout.addWidget(tree)

                copy = fluentqt.Button("Copy with headers", panel)
                copy.setObjectName("treeCopyWithHeaders")
                layout.addWidget(copy, 0, Qt.AlignLeading)
                copy.clicked.connect(lambda: tree.copySelection(True))
                tree.copyCompleted.connect(show_copy_result)
                """),
                _COPY_IMPORTS,
            ),
        ),
    },
)

register_source_samples("transfer", ("Transfer",), {
    "transfer-project-members": ("root", _script(
        """
        root = QWidget()
        root.setObjectName("transferSample")
        root.setMaximumWidth(740)
        layout = QVBoxLayout(root)
        layout.setContentsMargins(0, 0, 0, 0)
        layout.setSpacing(fluentqt.Spacing.Standard)
        model = QStandardItemModel(root)
        members = [
            ("lin", "Lin Xiao", "Design"),
            ("lin-yue", "Lin Yue", "Engineering"),
            ("xu", "Xu An", "QA"),
            ("song", "Song Ke", "Unavailable"),
            ("zhou", "Zhou Ning", "Engineering"),
            ("shen", "Shen Yi", "Product"),
        ]
        for key, name, role in members:
            item = QStandardItem(name)
            item.setData(key, Qt.ItemDataRole.UserRole)
            item.setData(role, Qt.ItemDataRole.UserRole + 1)
            item.setEnabled(key != "song")
            model.appendRow(item)
        transfer = fluentqt.Transfer(root)
        transfer.setObjectName("projectMemberTransfer")
        transfer.setAccessibleName("Project members")
        transfer.setSourceHeader("Available members")
        transfer.setTargetHeader("Project members")
        transfer.setSearchPlaceholderText("Search members")
        transfer.setDescriptionRole(Qt.ItemDataRole.UserRole + 1)
        transfer.setModel(model)
        transfer.setSelectedKeys(["zhou", "shen"])
        layout.addWidget(transfer)
        status = fluentqt.Label(root)
        status.setObjectName("transferMemberCount")
        status.setFluentTypography(fluentqt.FontRole.Caption)
        status.setTextColorRole(fluentqt.Label.TextColorRole.Secondary)
        status.setWordWrap(True)
        def update_status():
            status.setText(f"{transfer.selectedCount()} project members · Source data stays unchanged")
        transfer.countsChanged.connect(update_status)
        update_status()
        layout.addWidget(status)
        """,
        "from PySide6.QtCore import Qt\n"
        "from PySide6.QtGui import QStandardItem, QStandardItemModel\n"
        "from PySide6.QtWidgets import QVBoxLayout, QWidget",
    )),
})


def _list_view_source(sample_id: str) -> str:
    source_values: tuple[str, ...] = ()
    source_glyph_rows: tuple[tuple[str, str], ...] = ()
    source_icon_size = 24
    source_lines = [
        "view = fluentqt.ListView(globals().get('gallery_parent'))",
        "model = QStandardItemModel(view)",
        "view.setBackgroundVisible(False)",
        "view.setBorderVisible(False)",
        "view.setProperty('fluentPreserveParentSurface', True)",
        "view.viewport().setProperty('fluentPreserveParentSurface', True)",
    ]
    if sample_id == "list-view-placeholder":
        source_lines.extend(
            (
                "view.setHeaderText('Downloads')",
                "view.setAccessibleName(view.headerText())",
                "view.setFooterText('0 items')",
                "view.setPlaceholderText('No downloads yet')",
                "view.setFixedSize(340, 178)",
            )
        )
    else:
        source_lines.extend(
            (
                "delegate = GalleryListRowDelegate(view)",
                "view.setItemDelegate(delegate)",
            )
        )
        if sample_id == "list-view-basic":
            source_values = (
                "Kendall Collins",
                "Henry Ross",
                "Nicole Wagner",
                "Adam Wolfe",
                "Stephanie Meyer",
                "Maya Patel",
                "Alex Chen",
                "Priya Shah",
                "Omar Rivera",
                "Elena Rossi",
                "Jordan Lee",
                "Riley Brooks",
            )
            source_lines.extend(
                (
                    "view.setHeaderText('Contacts')",
                    "view.setAccessibleName('Contacts')",
                    "view.setIconSize(QSize(28, 28))",
                    "view.setFixedSize(320, 234)",
                )
            )
        elif sample_id == "list-view-multi-select":
            rows = (
                ("Unread", "\ue715"),
                ("Flagged", "\ue7c1"),
                ("Has photos", "\ue722"),
                ("From contacts", "\ue716"),
                ("Favorites", "\ue734"),
                ("With documents", "\ue8a5"),
                ("Pinned", "\ue718"),
                ("Scheduled", "\ue787"),
                ("Archived", "\ue838"),
            )
            source_glyph_rows = rows
            source_lines.extend(
                (
                    "view.setFixedSize(320, 234)",
                    "view.setHeaderText('Filters')",
                    "view.setAccessibleName('Message filters')",
                    "view.setIconSize(QSize(24, 24))",
                    "view.setSelectionMode(fluentqt.SelectionMode.Multiple)",
                )
            )
        elif sample_id == "list-view-horizontal":
            rows = (
                ("Home", "\ue80f"),
                ("Music", "\ue8d6"),
                ("Videos", "\ue714"),
                ("Photos", "\ue722"),
                ("Calendar", "\ue787"),
                ("Settings", "\ue713"),
            )
            source_glyph_rows = rows
            source_icon_size = 26
            source_lines.extend(
                (
                    "view.setFixedSize(540, 132)",
                    "view.setHeaderText('Library')",
                    "view.setFlow(QListView.Flow.LeftToRight)",
                    "view.setIconSize(QSize(26, 26))",
                )
            )
        elif sample_id == "list-view-reorder":
            source_values = (
                "Bloom",
                "Northern Lights",
                "Driftwood",
                "Paper Boats",
                "Blue Hour",
                "Signal Fire",
                "Slow Orbit",
                "City Lights",
                "Afterglow",
                "Quiet Roads",
            )
            source_glyph_rows = tuple(
                (text, "\ue8d6") for text in source_values
            )
            source_lines.extend(
                (
                    "view.setFixedSize(320, 220)",
                    "view.setHeaderText('Playlist')",
                    "view.setIconSize(QSize(24, 24))",
                    "view.setCanReorderItems(True)",
                )
            )
        elif sample_id == "list-view-sections":
            rows = (
                ("Build completed", "\ue73e"),
                ("New comment", "\ue8bd"),
                ("Meeting starts soon", "\ue787"),
                ("Pull request updated", "\ue8a5"),
                ("File synced", "\ue895"),
                ("Download ready", "\ue896"),
                ("Reminder", "\ue917"),
                ("Settings changed", "\ue713"),
            )
            source_glyph_rows = rows
            source_lines.extend(
                (
                    "view.setSectionKeyFunction(",
                    "    lambda row: 'Today' if row < 3 else ('Yesterday' if row < 6 else 'Earlier')",
                    ")",
                    "view.setSectionEnabled(True)",
                    "view.setFixedSize(340, 252)",
                    "view.setHeaderText('Notifications')",
                    "view.setIconSize(QSize(24, 24))",
                )
            )
        elif sample_id == "list-view-scroll-chaining":
            rows = tuple(
                (
                    "Queued item {0}".format(index + 1),
                    "\ue8a5" if index % 2 == 0 else "\ue896",
                )
                for index in range(20)
            )
            source_glyph_rows = rows
            source_lines.extend(
                (
                    "view.setFixedSize(340, 238)",
                    "view.setScrollChainingEnabled(False)",
                    "view.setHeaderText('Queue')",
                    "view.setFooterText('Wheel input stays in this ListView')",
                    "view.setIconSize(QSize(24, 24))",
                )
            )

    if sample_id == "list-view-basic":
        grouped_values = tuple(
            source_values[index : index + 4]
            for index in range(0, len(source_values), 4)
        )
        source_lines.extend(
            (
                "contacts = (",
                *(
                    "    {0},".format(
                        ", ".join(repr(value) for value in values)
                    )
                    for values in grouped_values
                ),
                ")",
                "for index, value in enumerate(contacts):",
                "    item = QStandardItem(value)",
                "    item.setEditable(False)",
                "    item.setData(",
                "        gallery_initials_avatar(",
                "            value, GALLERY_ACCENT_PALETTE[index % len(GALLERY_ACCENT_PALETTE)]",
                "        ),",
                "        Qt.ItemDataRole.DecorationRole,",
                "    )",
                "    model.appendRow(item)",
            )
        )
    elif source_glyph_rows:
        source_lines.extend(
            (
                "for index, (text, glyph) in enumerate({0!r}):".format(
                    source_glyph_rows
                ),
                "    item = QStandardItem(text)",
                "    item.setEditable(False)",
                "    item.setData(",
                "        gallery_glyph_pixmap(",
                "            glyph,",
                "            GALLERY_ACCENT_PALETTE[index % len(GALLERY_ACCENT_PALETTE)],",
                "            {0},".format(source_icon_size),
                "        ),",
                "        Qt.ItemDataRole.DecorationRole,",
                "    )",
                "    model.appendRow(item)",
            )
        )
    source_lines.append("view.setModel(model)")
    if sample_id == "list-view-basic":
        source_lines.append("view.setSelectedIndex(0)")
    elif sample_id == "list-view-multi-select":
        source_lines.extend(
            (
                "selection = view.selectionModel()",
                "for row in (0, 2):",
                "    selection.select(",
                "        model.index(row, 0),",
                "        QItemSelectionModel.SelectionFlag.Select",
                "        | QItemSelectionModel.SelectionFlag.Rows,",
                "    )",
            )
        )
    elif sample_id == "list-view-horizontal":
        source_lines.append("view.setSelectedIndex(0)")
    elif sample_id == "list-view-sections":
        source_lines.append("view.setSelectedIndex(1)")
    elif sample_id == "list-view-scroll-chaining":
        source_lines.append("view.setSelectedIndex(0)")
    return _source(
        *source_lines,
        imports=(
            "from PySide6.QtCore import QItemSelectionModel, QSize, Qt\n"
            "from PySide6.QtGui import QStandardItem, QStandardItemModel\n"
            "from PySide6.QtWidgets import QListView\n"
            "# Gallery-only helpers reproduce the native card's avatars "
            "and row painting; ListView itself is the public binding API.\n"
            "from fluentqt_gallery.native_samples import (\n"
            "    _ACCENT_PALETTE as GALLERY_ACCENT_PALETTE,\n"
            "    _GalleryListRowDelegate as GalleryListRowDelegate,\n"
            "    _glyph_pixmap as gallery_glyph_pixmap,\n"
            "    _initials_avatar as gallery_initials_avatar,\n"
            ")"
        ),
    )


register_source_samples(
    "list-view",
    ("ListView",),
    {
        "list-view-basic": ("view", _list_view_source("list-view-basic")),
        "list-view-multi-select": ("view", _list_view_source("list-view-multi-select")),
        "list-view-horizontal": ("view", _list_view_source("list-view-horizontal")),
        "list-view-reorder": ("view", _list_view_source("list-view-reorder")),
        "list-view-sections": ("view", _list_view_source("list-view-sections")),
        "list-view-scroll-chaining": ("view", _list_view_source("list-view-scroll-chaining")),
        "list-view-placeholder": ("view", _list_view_source("list-view-placeholder")),
    },
)
