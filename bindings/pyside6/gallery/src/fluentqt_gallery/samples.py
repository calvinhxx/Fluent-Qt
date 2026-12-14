"""Live preview builders used by the standalone PySide6 Gallery."""

from __future__ import annotations

from dataclasses import dataclass

from PySide6.QtWidgets import QWidget

from .catalog import ENTRY_BY_ROUTE_ID, SAMPLE_BY_KEY


@dataclass
class PreviewResult:
    """A live preview and the semantically matching source snippet."""

    widget: QWidget
    source: str
    covered_types: tuple[str, ...]
    preview_source: str = ""
    route_id: str = ""
    sample_id: str = ""
    parity_level: str = "component-smoke"
    source_driven: bool = False

    def __post_init__(self) -> None:
        # ``source`` is the concise, user-facing example.  Exact Gallery
        # previews sometimes need sizeable model/delegate/drawing helpers to
        # match the C++ app pixel-for-pixel; keep that executable implementation
        # separate so those app-only details never leak into the teaching code.
        if not self.preview_source:
            self.preview_source = self.source


def build_preview(name: str, parent: QWidget | None = None) -> PreviewResult:
    """Build a live public-API preview for a catalog component."""

    from ._diagnostic_previews import build_preview as build_diagnostic_preview

    return build_diagnostic_preview(name, parent)


def build_sample(
    route_id: str,
    sample_id: str,
    parent: QWidget | None = None,
) -> PreviewResult:
    """Build one SampleCard selected by the native Gallery contract.

    Route/card identity is exact while behavioral ports are implemented.  The
    acceptance suite deliberately rejects the default ``component-smoke``
    level, so a generic component preview can never be reported as parity.
    """

    entry = ENTRY_BY_ROUTE_ID.get(route_id)
    if entry is None:
        raise KeyError("Unknown native Gallery component route: {0}".format(route_id))
    if (route_id, sample_id) not in SAMPLE_BY_KEY:
        raise KeyError(
            "Unknown native Gallery sample: {0}/{1}".format(route_id, sample_id)
        )
    # Keep the registry in a separate module so the legacy component-level
    # builders remain available as a diagnostic fallback while parity work is
    # in progress.  Acceptance explicitly rejects that fallback.
    from .native_samples import build_native_sample

    native_result = build_native_sample(route_id, sample_id, parent)
    if native_result is not None:
        return native_result
    result = build_preview(entry.name, parent)
    result.route_id = route_id
    result.sample_id = sample_id
    return result


__all__ = ["PreviewResult", "build_preview", "build_sample"]
