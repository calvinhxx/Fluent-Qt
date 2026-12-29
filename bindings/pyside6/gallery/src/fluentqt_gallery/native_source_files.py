"""Shared full-example mapping for the live Gallery and generated catalogs."""

from importlib import import_module


_FACTORIES = {
    "web-view-page": ("webbridge", "web_source_files"),
    "web-view-preview": ("webbridge", "web_source_files"),
    "web-view-controls": ("webbridge", "web_source_files"),
    "image-viewer-compare": ("scrolling", "comparison_source_files"),
    "image-viewer-review": ("scrolling", "review_source_files"),
    "text-edit-caret-completion": ("text_window", "caret_completion_source_files"),
    "transfer-project-members": ("collections", "transfer_source_files"),
    "command-palette-shared-actions": ("navigation", "command_palette_source_files"),
    "navigation-view-nested-menu": ("navigation", "nested_navigation_source_files"),
    "breadcrumb-address-bar": ("navigation", "address_bar_source_files"),
    "field-connection-form": ("layout", "connection_form_source_files"),
    "tag-input-project-members": ("text_window", "member_selection_source_files"),
    "tree-view-projects": ("collections", "project_tree_source_files"),
    "tree-view-copy": ("collections", "collection_copy_source_files"),
    "data-grid-copy": ("collections", "collection_copy_source_files"),
    "tree-select-project-teams": ("basic", "team_selection_source_files"),
    "auto-suggest-box-async": ("text_window", "async_search_source_files"),
    "data-grid-custom-cells": ("collections", "data_grid_custom_cells_source_files"),
    "data-grid-hierarchy": ("collections", "data_grid_hierarchy_source_files"),
    "data-grid-advanced-options": ("collections", "data_grid_options_source_files"),
    "data-grid-order-totals": ("collections", "data_grid_order_totals_source_files"),
    "data-grid-batch-edit": ("collections", "data_grid_batch_source_files"),
    "date-time-range-reporting-periods": ("datetime", "reporting_periods_source_files"),
    "data-grid-tool-bar-basic": ("collections", "data_grid_source_files"),
    "file-drop-zone-workspace": ("files", "file_queue_source_files"),
    "file-list-view-basic": ("files", "file_queue_source_files"),
    "checkbox-hit-regions": ("basic", "hit_regions_source_files"),
    "hyperlink-button-preview-links": ("basic", "preview_links_source_files"),
    "list-detail-file-browser": ("layout", "file_browser_source_files"),
    "chart-tools-marks": ("charttools", "marks_source_files"),
    "chart-tools-links": ("charttools", "links_source_files"),
    "chart-tools-bookmarks": ("charttools", "bookmarks_source_files"),
    "diff-view-review": ("text_window", "diff_review_source_files"),
    "chart-tools-oven": ("charttools", "oven_source_files"),
    "chart-dataset-transforms": ("charttools", "dataset_source_files"),
    "heat-map-chart-interactive": ("charts", "heat_map_workbench_source_files"),
    "heat-map-chart-inspector": ("charts", "heat_map_inspector_source_files"),
    "property-panel-chart-workbench": ("property_panel", "workbench_source_files"),
    "popup-modal-dim": ("overlays", "overlay_source_files"),
    "dialog-backdrop-effects": ("overlays", "overlay_source_files"),
    "drawer-view-backdrop-effects": ("overlays", "overlay_source_files"),
}


def source_files_for_sample(sample_id, result):
    factory = _FACTORIES.get(sample_id)
    if factory is None:
        return None
    module, name = factory
    return getattr(import_module(f".native_samples_{module}", __package__), name)(result)


def complete_sample_source_files(result, filename, *, root_name="panel"):
    """Add application setup and an explicit entry point to a preview script."""
    full = result.preview_source.replace(
        "import fluentqt\n", "import fluentqt\n"
        "from PySide6.QtWidgets import QApplication\n"
        "application = QApplication.instance()\n"
        "if application is None:\n"
        "    fluentqt.prepare_high_dpi_application()\n"
        "    application = QApplication([])\n"
        "    fluentqt.initialize_resources()\n"
        "    application.setFont(fluentqt.font_for_role(fluentqt.FontRole.Body))\n", 1
    )
    full += (f'\nif __name__ == "__main__":\n    {root_name}.show()\n'
             '    application.exec()\n')
    return [{"name": filename, "language": "python", "code": full,
             "usage_snippet": result.source}]
