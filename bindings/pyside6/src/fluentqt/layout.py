"""Layout components and hosted-content ownership facades."""

import weakref

from . import _fluentqt as _native


Card = _native.fluent.Card
ListDetailView = _native.fluent.ListDetailView
DataGridToolBar = _native.fluent.DataGridToolBar
FlexItemOptions = _native.fluent.FlexItemOptions
FlexLayout = _native.fluent.FlexLayout
PropertyDefinition = _native.fluent.PropertyDefinition
PropertyPanel = _native.fluent.PropertyPanel
Divider = _native.fluent.Divider
WidgetOwnership = _native.fluent.WidgetOwnership
_NativeAccordion = _native.fluent.Accordion
_NativeExpander = _native.fluent.Expander
_NativeField = _native.fluent.Field
_NativeSettingCard = _native.fluent.SettingCard
_NativeSettingGroup = _native.fluent.SettingGroup
_CONTENT_UNSET = object()
_EDITOR_UNSET = object()
_ACTION_UNSET = object()


class Accordion(_NativeAccordion):
    """Expander group with explicit per-item ownership methods.

    ``addItem()`` and ``insertItem()`` preserve the C++ borrowed default.
    Owned items are deleted with the Accordion, borrowed items become
    parentless, and reparented items return to their original QWidget parent.
    The facade retains Python wrappers while items are hosted so Python
    subclass state is not lost.
    """

    def __init__(self, *args, **kwargs):
        super().__init__(*args, **kwargs)
        self._fluentqt_item_records = {}

    def _remember_item(self, item, original_parent):
        key = id(item)
        host_ref = weakref.ref(self)

        def forget_destroyed_item(*_args):
            host = host_ref()
            if host is not None:
                host._fluentqt_item_records.pop(key, None)

        item.destroyed.connect(forget_destroyed_item)
        self._fluentqt_item_records[key] = (
            item,
            original_parent,
            forget_destroyed_item,
        )

    def _forget_item(self, item):
        record = self._fluentqt_item_records.pop(id(item), None)
        if record is None:
            return
        try:
            item.destroyed.disconnect(record[2])
        except (RuntimeError, TypeError):
            # An Owned item can already be invalid by the time removeItem()
            # returns. QObject destruction has then removed the connection.
            pass

    @staticmethod
    def _restore_rejected_parent(item, previous_parent, ownership):
        if (
            previous_parent is not None
            and ownership != WidgetOwnership.Reparented
        ):
            try:
                item.setParent(previous_parent)
            except RuntimeError:
                pass

    def _install_item(self, item, ownership, index=None):
        if item is None:
            return False
        if item.isAncestorOf(self) or super().indexOf(item) >= 0:
            return False

        previous_parent = item.parentWidget()
        original_parent = (
            previous_parent
            if ownership == WidgetOwnership.Reparented
            else None
        )
        if (
            previous_parent is not None
            and ownership != WidgetOwnership.Reparented
        ):
            # Clear PySide's former parent bookkeeping before native C++
            # installs the item into the Accordion's Qt parent chain.
            item.setParent(None)

        self._remember_item(item, original_parent)
        try:
            if index is None:
                accepted = super()._addItemWithOwnership(item, ownership)
            else:
                accepted = super()._insertItemWithOwnership(
                    index,
                    item,
                    ownership,
                )
        except Exception:
            self._forget_item(item)
            self._restore_rejected_parent(
                item,
                previous_parent,
                ownership,
            )
            raise

        if not accepted:
            self._forget_item(item)
            self._restore_rejected_parent(
                item,
                previous_parent,
                ownership,
            )
        return accepted

    def addOwnedItem(self, item):
        """Append an item that is deleted with the Accordion."""

        return self._install_item(item, WidgetOwnership.Owned)

    def addBorrowedItem(self, item):
        """Append an item that becomes parentless when released."""

        return self._install_item(item, WidgetOwnership.Borrowed)

    def addReparentedItem(self, item):
        """Append an item that returns to its current QWidget parent."""

        return self._install_item(item, WidgetOwnership.Reparented)

    def addItem(self, item):
        return self.addBorrowedItem(item)

    def insertOwnedItem(self, index, item):
        """Insert an item that is deleted with the Accordion."""

        return self._install_item(
            index=index,
            item=item,
            ownership=WidgetOwnership.Owned,
        )

    def insertBorrowedItem(self, index, item):
        """Insert an item that becomes parentless when released."""

        return self._install_item(
            index=index,
            item=item,
            ownership=WidgetOwnership.Borrowed,
        )

    def insertReparentedItem(self, index, item):
        """Insert an item that returns to its current QWidget parent."""

        return self._install_item(
            index=index,
            item=item,
            ownership=WidgetOwnership.Reparented,
        )

    def insertItem(self, index, item):
        return self.insertBorrowedItem(index, item)

    def removeItem(self, index):
        item = super().itemAt(index)
        removed = super().removeItem(index)
        if removed and item is not None:
            self._forget_item(item)
        return removed

    def takeItem(self, index):
        item = super().takeItem(index)
        if item is not None:
            # Clear Shiboken's former parent bookkeeping before releasing a
            # retained Reparented restore target. Releasing that parent first
            # can otherwise leave an already-detached item marked C++-owned.
            item.setParent(None)
            self._forget_item(item)
        return item


class Expander(_NativeExpander):
    """Disclosure surface with explicit content ownership methods.

    ``setContentWidget()`` uses the C++ Expander's borrowed default.
    ``setOwnedContentWidget()`` deletes content with the host, and
    ``setReparentedContentWidget()`` restores the QWidget parent present at
    adoption. ``takeContentWidget()`` always returns parentless content.
    """

    _fluentqt_hosted_content = None
    _fluentqt_original_parent = None

    def __init__(self, *args, **kwargs):
        content = kwargs.pop("contentWidget", _CONTENT_UNSET)
        super().__init__(*args, **kwargs)
        self._fluentqt_hosted_content = None
        self._fluentqt_original_parent = None
        if content is not _CONTENT_UNSET:
            self.setContentWidget(content)

    def _set_content_widget_with_ownership(self, widget, ownership):
        effective_ownership = (
            WidgetOwnership.Borrowed if widget is None else ownership
        )
        if widget is self or (
            widget is not None and widget.isAncestorOf(self)
        ):
            raise ValueError(
                "Expander content cannot be the host or its ancestor"
            )

        current = super().contentWidget()
        if widget is current:
            if widget is None:
                self._fluentqt_hosted_content = None
                self._fluentqt_original_parent = None
                return
            if super().contentOwnership() != effective_ownership:
                raise ValueError(
                    "takeContentWidget() before changing ownership mode"
                )
            self._fluentqt_hosted_content = widget
            return

        original_parent = None
        if (
            widget is not None
            and effective_ownership == WidgetOwnership.Reparented
        ):
            original_parent = widget.parentWidget()
        elif widget is not None and widget.parent() is not None:
            widget.setParent(None)

        applied = super()._setContentWidgetWithOwnership(
            widget,
            effective_ownership,
        )
        if not applied:
            raise RuntimeError("Expander rejected the content contract")

        self._fluentqt_hosted_content = widget
        self._fluentqt_original_parent = original_parent

    def setOwnedContentWidget(self, widget):
        """Install content that is deleted when it leaves the host."""

        self._set_content_widget_with_ownership(
            widget,
            WidgetOwnership.Owned,
        )

    def setBorrowedContentWidget(self, widget):
        """Install content that becomes parentless when it leaves the host."""

        self._set_content_widget_with_ownership(
            widget,
            WidgetOwnership.Borrowed,
        )

    def setReparentedContentWidget(self, widget):
        """Install content that returns to its current QWidget parent."""

        self._set_content_widget_with_ownership(
            widget,
            WidgetOwnership.Reparented,
        )

    def setContentWidget(self, widget):
        self.setBorrowedContentWidget(widget)

    def takeContentWidget(self):
        widget = super().takeContentWidget()
        if widget is not None:
            widget.setParent(None)
        self._fluentqt_hosted_content = None
        self._fluentqt_original_parent = None
        return widget


class Field(_NativeField):
    """Labeled editor shell with explicit editor ownership methods.

    ``setEditor()`` uses the C++ Field's borrowed default.
    ``setOwnedEditor()`` deletes the editor with the host, while
    ``setReparentedEditor()`` restores the QWidget parent present at adoption.
    Field only presents label, helper, and validation state; it never owns the
    editor's value. Call ``takeEditor()`` before reinstalling the same editor
    with a different ownership mode.
    """

    _fluentqt_hosted_editor = None
    _fluentqt_original_parent = None

    def __init__(self, *args, **kwargs):
        editor = kwargs.pop("editor", _EDITOR_UNSET)
        super().__init__(*args, **kwargs)
        self._fluentqt_hosted_editor = None
        self._fluentqt_original_parent = None
        if editor is not _EDITOR_UNSET:
            self.setEditor(editor)

    def _set_editor_with_ownership(self, widget, ownership):
        effective_ownership = (
            WidgetOwnership.Borrowed if widget is None else ownership
        )
        if widget is self or (
            widget is not None and widget.isAncestorOf(self)
        ):
            raise ValueError("Field editor cannot be the host or its ancestor")

        current = super().editor()
        if widget is current:
            if widget is None:
                self._fluentqt_hosted_editor = None
                self._fluentqt_original_parent = None
                return
            if super().editorOwnership() != effective_ownership:
                raise ValueError("takeEditor() before changing ownership mode")
            self._fluentqt_hosted_editor = widget
            return

        original_parent = None
        if (
            widget is not None
            and effective_ownership == WidgetOwnership.Reparented
        ):
            original_parent = widget.parentWidget()
        elif widget is not None and widget.parent() is not None:
            widget.setParent(None)

        applied = super()._setEditorWithOwnership(
            widget,
            effective_ownership,
        )
        if not applied:
            raise RuntimeError("Field rejected the editor contract")

        self._fluentqt_hosted_editor = widget
        self._fluentqt_original_parent = original_parent

    def setOwnedEditor(self, widget):
        """Install an editor that is deleted when it leaves the Field."""

        self._set_editor_with_ownership(widget, WidgetOwnership.Owned)

    def setBorrowedEditor(self, widget):
        """Install an editor that becomes parentless when released."""

        self._set_editor_with_ownership(widget, WidgetOwnership.Borrowed)

    def setReparentedEditor(self, widget):
        """Install an editor that returns to its current QWidget parent."""

        self._set_editor_with_ownership(widget, WidgetOwnership.Reparented)

    def setEditor(self, widget):
        self.setBorrowedEditor(widget)

    def takeEditor(self):
        widget = super().takeEditor()
        if widget is not None:
            widget.setParent(None)
        self._fluentqt_hosted_editor = None
        self._fluentqt_original_parent = None
        return widget

    def releaseEditor(self):
        super().releaseEditor()
        self._fluentqt_hosted_editor = None
        self._fluentqt_original_parent = None


class SettingCard(_NativeSettingCard):
    """Single-row settings card with explicit trailing action widget ownership."""

    _fluentqt_hosted_action = None
    _fluentqt_original_parent = None

    def __init__(self, *args, **kwargs):
        action_widget = kwargs.pop("actionWidget", _ACTION_UNSET)
        super().__init__(*args, **kwargs)
        self._fluentqt_hosted_action = None
        self._fluentqt_original_parent = None
        self._fluentqt_action_destroyed_cb = None
        host_ref = weakref.ref(self)

        def forget_displaced_action(widget):
            host = host_ref()
            if host is not None and host._fluentqt_hosted_action is not widget:
                host._clear_action_retention()

        self.actionWidgetChanged.connect(forget_displaced_action)
        if action_widget is not _ACTION_UNSET:
            self.setActionWidget(action_widget)

    def _clear_action_retention(self):
        widget = self._fluentqt_hosted_action
        cb = getattr(self, "_fluentqt_action_destroyed_cb", None)
        if widget is not None and cb is not None:
            try:
                widget.destroyed.disconnect(cb)
            except (RuntimeError, TypeError):
                pass
        self._fluentqt_hosted_action = None
        self._fluentqt_original_parent = None
        self._fluentqt_action_destroyed_cb = None

    def _remember_action(self, widget, original_parent):
        self._clear_action_retention()
        if widget is None:
            return
        host_ref = weakref.ref(self)

        def forget_destroyed_action(*_args):
            host = host_ref()
            if host is not None:
                host._fluentqt_hosted_action = None
                host._fluentqt_original_parent = None
                host._fluentqt_action_destroyed_cb = None

        widget.destroyed.connect(forget_destroyed_action)
        self._fluentqt_hosted_action = widget
        self._fluentqt_original_parent = original_parent
        self._fluentqt_action_destroyed_cb = forget_destroyed_action

    def _set_action_widget_with_ownership(self, widget, ownership):
        effective_ownership = (
            WidgetOwnership.Borrowed if widget is None else ownership
        )
        if widget is self or (
            widget is not None and widget.isAncestorOf(self)
        ):
            raise ValueError(
                "SettingCard actionWidget cannot be the host or its ancestor"
            )

        current = super().actionWidget()
        if widget is current:
            if widget is None:
                self._clear_action_retention()
                return
            applied = super()._setActionWidgetWithOwnership(
                widget,
                effective_ownership,
            )
            if not applied:
                raise RuntimeError("SettingCard rejected ownership switch")
            self._fluentqt_hosted_action = widget
            return

        original_parent = None
        if (
            widget is not None
            and effective_ownership == WidgetOwnership.Reparented
        ):
            original_parent = widget.parentWidget()
        elif widget is not None and widget.parent() is not None:
            widget.setParent(None)

        applied = super()._setActionWidgetWithOwnership(
            widget,
            effective_ownership,
        )
        if not applied:
            raise RuntimeError("SettingCard rejected actionWidget contract")

        self._remember_action(widget, original_parent)

    def setOwnedActionWidget(self, widget):
        """Install a trailing widget deleted with the card."""

        self._set_action_widget_with_ownership(widget, WidgetOwnership.Owned)

    def setBorrowedActionWidget(self, widget):
        """Install a trailing widget detached parentless on release."""

        self._set_action_widget_with_ownership(widget, WidgetOwnership.Borrowed)

    def setReparentedActionWidget(self, widget):
        """Install a trailing widget restored to its prior parent on release."""

        self._set_action_widget_with_ownership(
            widget,
            WidgetOwnership.Reparented,
        )

    def setActionWidget(self, widget):
        self.setBorrowedActionWidget(widget)

    def takeActionWidget(self):
        # actionWidgetChanged is synchronous and releases the retained Python wrapper.
        widget = super().actionWidget()
        if widget is None or super().takeActionWidget() is None:
            return None
        widget.setParent(None)
        self._clear_action_retention()
        return widget

    def releaseActionWidget(self):
        super().releaseActionWidget()
        self._clear_action_retention()


class SettingGroup(_NativeSettingGroup):
    """Vertical Win11 settings group with per-card ownership retention."""

    def __init__(self, *args, **kwargs):
        super().__init__(*args, **kwargs)
        self._fluentqt_card_records = {}
        host_ref = weakref.ref(self)

        def forget_removed_card(_index, card):
            host = host_ref()
            if host is not None and card is not None:
                host._forget_card(card)

        self.cardRemoved.connect(forget_removed_card)

    def _remember_card(self, card, original_parent):
        key = id(card)
        host_ref = weakref.ref(self)

        def forget_destroyed_card(*_args):
            host = host_ref()
            if host is not None:
                host._fluentqt_card_records.pop(key, None)

        card.destroyed.connect(forget_destroyed_card)
        self._fluentqt_card_records[key] = (
            card,
            original_parent,
            forget_destroyed_card,
        )

    def _forget_card(self, card):
        record = self._fluentqt_card_records.pop(id(card), None)
        if record is None:
            return
        try:
            card.destroyed.disconnect(record[2])
        except (RuntimeError, TypeError):
            pass

    @staticmethod
    def _restore_rejected_parent(card, previous_parent, ownership):
        if (
            previous_parent is not None
            and ownership != WidgetOwnership.Reparented
        ):
            try:
                card.setParent(previous_parent)
            except RuntimeError:
                pass

    def _install_card(self, card, ownership, index=None):
        if card is None:
            return False
        if card is self or card.isAncestorOf(self) or super().indexOf(card) >= 0:
            return False

        previous_parent = card.parentWidget()
        original_parent = (
            previous_parent
            if ownership == WidgetOwnership.Reparented
            else None
        )
        if (
            previous_parent is not None
            and ownership != WidgetOwnership.Reparented
        ):
            card.setParent(None)

        self._remember_card(card, original_parent)
        try:
            if index is None:
                accepted = super()._addCardWithOwnership(card, ownership)
            else:
                accepted = super()._insertCardWithOwnership(
                    index,
                    card,
                    ownership,
                )
        except Exception:
            self._forget_card(card)
            self._restore_rejected_parent(card, previous_parent, ownership)
            raise

        if not accepted:
            self._forget_card(card)
            self._restore_rejected_parent(card, previous_parent, ownership)
        return accepted

    def addOwnedCard(self, card):
        """Append a card deleted with the SettingGroup."""

        return self._install_card(card, WidgetOwnership.Owned)

    def addBorrowedCard(self, card):
        """Append a card detached parentless when released."""

        return self._install_card(card, WidgetOwnership.Borrowed)

    def addReparentedCard(self, card):
        """Append a card restored to its current parent when released."""

        return self._install_card(card, WidgetOwnership.Reparented)

    def addCard(self, card):
        return self.addBorrowedCard(card)

    def insertOwnedCard(self, index, card):
        """Insert a card deleted with the SettingGroup."""

        return self._install_card(
            card=card,
            ownership=WidgetOwnership.Owned,
            index=index,
        )

    def insertBorrowedCard(self, index, card):
        """Insert a card detached parentless when released."""

        return self._install_card(
            card=card,
            ownership=WidgetOwnership.Borrowed,
            index=index,
        )

    def insertReparentedCard(self, index, card):
        """Insert a card restored to its current parent when released."""

        return self._install_card(
            card=card,
            ownership=WidgetOwnership.Reparented,
            index=index,
        )

    def insertCard(self, index, card):
        return self.insertBorrowedCard(index, card)

    def releaseCard(self, index):
        card = super().cardAt(index)
        released = super().releaseCard(index)
        if released and card is not None:
            self._forget_card(card)
        return released

    def clearCards(self):
        native_card_at = super().cardAt
        cards = [native_card_at(i) for i in range(super().count())]
        super().clearCards()
        for card in cards:
            if card is not None:
                self._forget_card(card)

    def takeCard(self, index):
        # Keep the wrapper alive while native cardRemoved clears its host record.
        card = super().cardAt(index)
        if card is None or super().takeCard(index) is None:
            return None
        card.setParent(None)
        self._forget_card(card)
        return card


__all__ = ["Accordion", "Card", "Divider", "Expander", "Field", "FlexItemOptions", "FlexLayout", "DataGridToolBar", "ListDetailView", "PropertyDefinition", "PropertyPanel", "SettingCard", "SettingGroup"]
