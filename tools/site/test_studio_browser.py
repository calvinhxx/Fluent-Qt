#!/usr/bin/env python3
"""End-to-end Playwright verification for Fluent-Qt Page Studio (WASM and schematic fallback)."""

from __future__ import annotations

import argparse
import base64
import json
import re
from contextlib import ExitStack
from functools import partial
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from threading import Thread
from pathlib import Path
import sys
from playwright.sync_api import expect, sync_playwright


def node_count(page) -> int:
    return int(page.locator("#node-count").inner_text().split("/")[0])


def select_fluent_combo(page, combo_id: str, value: str) -> None:
    page.locator(f'[data-combo-id="{combo_id}"] .fluent-combo-trigger').click()
    opt = page.locator(f'.fluent-combo-menu[data-combo-for="{combo_id}"] [role="option"][data-value="{value}"]')
    opt.wait_for(state="visible", timeout=5000)
    opt.click()


def ensure_palette_category_open(page, category_id: str) -> None:
    cat = page.locator(f'.palette-cat[data-category-id="{category_id}"]')
    if cat.get_attribute("open") is None:
        summary = cat.locator("> summary")
        summary.scroll_into_view_if_needed()
        summary.click()


def verify_palette_size(page) -> int:
    page.wait_for_selector(".palette-item", state="attached")
    expected = page.evaluate("async () => Object.keys((await import('./studio-core.mjs')).STUDIO_CATALOG).length")
    count = page.locator(".palette-item").count()
    badge = page.locator("#catalog-count").inner_text().strip()
    if count != expected or badge != str(count):
        raise RuntimeError(f"Studio catalog has {expected} entries, palette shows {count}, badge reads {badge!r}")
    return count


def verify_homepage_entry_points(page, base_url: str, output_dir: Path) -> int:
    page.goto(base_url + "zh-CN/", wait_until="domcontentloaded")
    page.wait_for_selector("html[data-i18n-ready]", timeout=10000)
    page.evaluate("() => localStorage.setItem('fluent-qt-theme', 'light')")
    page.reload(wait_until="domcontentloaded")
    page.wait_for_selector("html[data-i18n-ready]", timeout=10000)
    for sel in ('[data-i18n="nav.studio"]', '.hero-studio-action', '[data-analytics-event="path_studio"]'):
        loc = page.locator(sel)
        if not loc.is_visible():
            raise RuntimeError(f"Expected Studio homepage entry point visible: {sel}")
    path_copy = page.locator('[data-i18n="path.studioCopy"]').inner_text()
    output_dir.mkdir(parents=True, exist_ok=True)
    page.screenshot(path=str(output_dir / "homepage-studio-entry.png"))
    page.locator('.hero-studio-action').click()
    page.wait_for_url("**/studio/?lang=zh", timeout=10000)
    count = verify_palette_size(page)
    if str(count) not in re.findall(r"[0-9]+", path_copy):
        raise RuntimeError(f"Expected homepage Studio card to mention {count} palette entries, got: {path_copy}")
    return count


def wait_wasm_settled(page) -> None:
    page.wait_for_selector('#runtime-badge[data-state="wasm"]', timeout=25000)
    page.wait_for_selector('#canvas-shell.is-wasm-ready', timeout=15000)
    page.wait_for_function(
        """() => {
            const shell = document.querySelector('#canvas-shell');
            const loader = document.querySelector('#wasm-loader');
            return Boolean(
                shell &&
                shell.classList.contains('is-wasm-ready') &&
                !shell.classList.contains('is-wasm-loading') &&
                loader &&
                getComputedStyle(loader).visibility === 'hidden' &&
                getComputedStyle(loader).opacity === '0'
            );
        }""",
        timeout=8000,
    )


def verify_snapshot_protocol(page) -> None:
    """New clients transfer PNG bytes. Requests without a format retain the data URL response."""
    result = page.evaluate("""async () => {
        const frame = document.querySelector('#wasm-stage');
        const session = new URL(frame.src).searchParams.get('host-session');
        const request = (requestId, options) => new Promise((resolve, reject) => {
            const timer = setTimeout(() => {
                window.removeEventListener('message', receive);
                reject(new Error('Snapshot request timed out'));
            }, 8000);
            function receive(event) {
                const msg = event.data;
                if (event.source !== frame.contentWindow || event.origin !== location.origin ||
                    msg?.state !== 'studio-snapshot' || msg.session !== session ||
                    msg.detail?.requestId !== requestId) return;
                clearTimeout(timer);
                window.removeEventListener('message', receive);
                resolve(msg.detail);
            }
            window.addEventListener('message', receive);
            frame.contentWindow.postMessage({
                source: 'fluent-qt-site', type: 'studio-snapshot', session, requestId, ...options
            }, location.origin);
        });
        const binary = await request(1000001, {format: 'png-bytes'});
        const legacy = await request(1000002, {});
        return {
            bytes: binary.png instanceof ArrayBuffer && !binary.dataUrl &&
                new Uint8Array(binary.png, 0, 8).join(',') === '137,80,78,71,13,10,26,10',
            legacy: !legacy.png && Boolean(legacy.dataUrl?.startsWith('data:image/png;base64,iVBORw0KGgo')),
            geometry: [binary, legacy].every(d => d.width > 0 && d.height > 0 && d.layout?.nodes?.root)
        };
    }""")
    if not all(result.values()):
        raise RuntimeError(f"Studio snapshot compatibility check failed: {result}")


def run_wasm_checks(page, base_url: str, output_dir: Path) -> None:
    palette_size = verify_homepage_entry_points(page, base_url, output_dir)
    wait_wasm_settled(page)
    page.wait_for_selector('#canvas-shell.is-wasm-ready [data-canvas-node="button_1"]', timeout=15000)

    if page.evaluate("() => document.documentElement.dataset.theme") != "light":
        raise RuntimeError("Studio did not inherit light theme from homepage")
    if page.evaluate("() => document.documentElement.lang") != "zh-CN":
        raise RuntimeError("Studio did not inherit zh-CN language from zh-CN homepage")

    for removed_sel in (
        "select",
        "#btn-theme",
        "#btn-lang",
        "#more-menu",
        "#template-select",
        "#scope-recommended",
        "#scope-all",
        "#palette-category",
    ):
        if page.locator(removed_sel).count() != 0:
            raise RuntimeError(f"Expected 0 elements matching removed control {removed_sel}")
    if page.locator("#selection-box").is_visible():
        raise RuntimeError("Expected initial root selection box to stay calm/hidden before user selection")
    assert node_count(page) == 2
    assert page.locator("#outline-tree .tree-row").count() == 0
    page.locator("#tab-layers").click()
    expect(page.locator("#outline-tree .tree-row")).to_have_count(2)
    page.locator("#tab-props").click()
    if "AnchorLayout" not in page.locator("#selected-api-hint").inner_text():
        raise RuntimeError(
            f"Expected root inspector hint to advertise AnchorLayout, got {page.locator('#selected-api-hint').inner_text()!r}"
        )
    if page.locator(".palette-cat").count() != 13:
        raise RuntimeError(f"Expected 13 category groups by default, got {page.locator('.palette-cat').count()}")
    if page.locator(".palette-cat[open]").count() != 1 or page.locator('.palette-cat[open][data-category-id="layout"]').count() != 1:
        raise RuntimeError("Expected only the first category ('layout') open by default")
    if page.locator("#schematic-banner").is_visible():
        raise RuntimeError("Expected #schematic-banner to remain hidden when WASM is ready")
    if page.locator('.palette-item[data-type="VBox"] .palette-item-tag.is-source-qt').count() != 1:
        raise RuntimeError("Expected Qt source badge on VBox palette item")
    if page.locator('.palette-item[data-type="SpatialView"] .palette-item-tag.is-source-plugin').count() != 1:
        raise RuntimeError("Expected Plugin source badge on SpatialView palette item")
    if page.locator('.palette-item[data-type="Button"] .is-source-qt, .palette-item[data-type="Button"] .is-source-plugin').count() != 0:
        raise RuntimeError("Core uilib Button must not carry Qt/Plugin source badge")

    def assert_button_centered(stage_label: str, timeout: int = 8000) -> None:
        try:
            page.wait_for_function(
                """() => {
                    const s = document.querySelector('#canvas-shell')?.getBoundingClientRect();
                    const b = document.querySelector('[data-canvas-node="button_1"]')?.getBoundingClientRect();
                    if (!s || !b) return false;
                    return Math.abs((b.left + b.width / 2) - (s.left + s.width / 2)) <= 12
                        && Math.abs((b.top + b.height / 2) - (s.top + s.height / 2)) <= 12;
                }""",
                timeout=timeout,
            )
        except Exception as exc:
            shell_box = page.locator("#canvas-shell").bounding_box()
            btn_box = page.locator('[data-canvas-node="button_1"]').bounding_box()
            raise RuntimeError(
                f"Expected starter button_1 centered in {stage_label}: shell={shell_box}, btn={btn_box}"
            ) from exc

    assert_button_centered("desktop")
    output_dir.mkdir(parents=True, exist_ok=True)
    page.screenshot(path=str(output_dir / "studio-wasm-light.png"))

    # Verify starter button stays centered across Desktop (860) -> Tablet (620) -> Compact (400) -> Desktop (860)
    page.locator('.viewport-group [data-width="620"]').click()
    page.wait_for_function(
        """() => {
            const shell = document.querySelector('#canvas-shell');
            return Boolean(shell && shell.dataset.viewportTier === 'medium' && shell.getBoundingClientRect().width <= 630);
        }""",
        timeout=8000,
    )
    page.wait_for_timeout(250)
    assert_button_centered("tablet")
    page.screenshot(path=str(output_dir / "studio-wasm-tablet.png"))

    page.locator('.viewport-group [data-width="400"]').click()
    page.wait_for_function(
        """() => {
            const shell = document.querySelector('#canvas-shell');
            return Boolean(shell && shell.dataset.viewportTier === 'compact' && shell.getBoundingClientRect().width <= 410);
        }""",
        timeout=8000,
    )
    page.wait_for_timeout(250)
    assert_button_centered("compact")
    page.screenshot(path=str(output_dir / "studio-wasm-compact.png"))

    page.locator('.viewport-group [data-width="860"]').click()
    page.wait_for_function(
        """() => {
            const shell = document.querySelector('#canvas-shell');
            return Boolean(shell && shell.dataset.viewportTier === 'expanded' && shell.getBoundingClientRect().width >= 760);
        }""",
        timeout=8000,
    )
    page.wait_for_timeout(200)

    # Figma free-canvas drag of button_1 from Center -> TopRight area + Undo restore
    shell_box = page.locator("#canvas-shell").bounding_box()
    btn_box = page.locator('[data-canvas-node="button_1"]').bounding_box()
    if not shell_box or not btn_box:
        raise RuntimeError("Missing geometry for starter free drag check")
    page.mouse.move(btn_box["x"] + btn_box["width"] / 2, btn_box["y"] + btn_box["height"] / 2)
    page.mouse.down()
    page.mouse.move(shell_box["x"] + shell_box["width"] - 90, shell_box["y"] + 84, steps=10)
    page.wait_for_selector("#drag-preview-box:not([hidden])", timeout=10000)
    page.wait_for_selector("#drag-ghost.is-docked", timeout=5000)
    page.mouse.up()
    page.wait_for_selector('#inspector-body [data-prop-key="anchorPosition"]', timeout=8000)
    page.wait_for_function(
        """() => {
            const s = document.querySelector('#canvas-shell')?.getBoundingClientRect();
            const b = document.querySelector('[data-canvas-node="button_1"]')?.getBoundingClientRect();
            return Boolean(s && b && b.left > s.left + s.width * 0.55 && b.top < s.top + 160);
        }""",
        timeout=8000,
    )
    page.locator("#btn-code").click()
    page.wait_for_selector("#code-drawer:not([hidden])")
    starter_cpp = page.locator("#code-output code").inner_text()
    if "AnchorLayout" not in starter_cpp or "addAnchoredWidget" not in starter_cpp:
        raise RuntimeError("Expected AnchorLayout + addAnchoredWidget in exported starter C++")
    page.locator("#btn-close-drawer").click()
    page.locator("#btn-undo").click()
    assert_button_centered("after-undo")

    # Verify collapsible category accordion expand/collapse & search snapshot restore
    charts_cat = page.locator('.palette-cat[data-category-id="charts"]')
    charts_cat.locator("> summary").scroll_into_view_if_needed()
    charts_cat.locator("> summary").click()
    if charts_cat.get_attribute("open") is None:
        raise RuntimeError("Clicking charts category tab did not expand it")
    charts_cat.locator("> summary").click()
    if charts_cat.get_attribute("open") is not None:
        raise RuntimeError("Clicking open charts category tab did not collapse it")

    page.locator("#palette-search").fill("PieChart")
    page.wait_for_function(
        "() => document.querySelector('#catalog-count').textContent.trim() === '1' && Boolean(document.querySelector('.palette-cat[data-category-id=\"charts\"]')?.open)",
        timeout=5000,
    )
    page.locator("#btn-clear-search").click()
    page.wait_for_function(
        "count => document.querySelector('#catalog-count').textContent.trim() === String(count) && document.querySelectorAll('.palette-cat[open]').length === 1",
        arg=palette_size,
        timeout=5000,
    )

    # Verify Figma WYSIWYG palette drag onto root AnchorBox: floating ghost -> live preview -> Escape cancel -> drop & Undo
    ensure_palette_category_open(page, "basic-input")
    toggle_item = page.locator('.palette-item[data-type="ToggleSwitch"] .palette-item-info')
    toggle_item.scroll_into_view_if_needed()
    toggle_box = toggle_item.bounding_box()
    shell_box = page.locator("#canvas-shell").bounding_box()
    if not toggle_box or not shell_box:
        raise RuntimeError("Missing palette or canvas geometry for Figma palette drag verification")
    drag_before = node_count(page)
    start_x = toggle_box["x"] + toggle_box["width"] / 2
    start_y = toggle_box["y"] + toggle_box["height"] / 2
    page.mouse.move(start_x, start_y)
    page.mouse.down()
    page.mouse.move(start_x + 28, start_y - 40, steps=6)
    page.wait_for_selector("#drag-ghost:not([hidden]):not(.is-docked)", timeout=5000)
    if page.locator("#drag-ghost-body .sch-node").count() < 1:
        raise RuntimeError("Expected rendered schematic preview inside floating #drag-ghost-body")
    page.screenshot(path=str(output_dir / "studio-wasm-dragging-floating.png"))

    page.mouse.move(shell_box["x"] + 160, shell_box["y"] + 120, steps=10)
    page.wait_for_selector("#drag-preview-box:not([hidden])", timeout=10000)
    page.wait_for_selector("#drag-ghost.is-docked", timeout=5000)
    page.wait_for_timeout(120)
    page.screenshot(path=str(output_dir / "studio-wasm-dragging-live.png"))

    page.keyboard.press("Escape")
    page.wait_for_function(
        "prev => document.querySelector('#drag-ghost')?.hidden && document.querySelector('#drag-preview-box')?.hidden && parseInt(document.querySelector('#node-count').textContent, 10) === prev",
        arg=drag_before,
        timeout=8000,
    )

    page.mouse.move(start_x, start_y)
    page.mouse.down()
    page.mouse.move(shell_box["x"] + 160, shell_box["y"] + 120, steps=10)
    page.wait_for_selector("#drag-preview-box:not([hidden])", timeout=10000)
    page.mouse.up()
    page.wait_for_function(
        "prev => parseInt(document.querySelector('#node-count').textContent, 10) === prev + 1 && Boolean(document.querySelector('[data-canvas-node=\"toggle_switch_1\"]'))",
        arg=drag_before,
        timeout=10000,
    )
    page.locator("#btn-undo").click()
    page.wait_for_function("() => !document.querySelector('[data-canvas-node=\"toggle_switch_1\"]')", timeout=8000)

    # Verify Arrow-key nudge on selected button_1 inside AnchorBox root (+8px Shift+ArrowRight / Shift+ArrowDown)
    page.locator('[data-canvas-node="button_1"]').click()
    page.wait_for_selector('#inspector-body .insp-category-tabs [data-insp-tab="icon"]', timeout=8000)
    page.evaluate("() => { if (document.activeElement instanceof HTMLElement) document.activeElement.blur(); }")
    before_nudge = page.locator('[data-canvas-node="button_1"]').bounding_box()
    page.keyboard.press("Shift+ArrowRight")
    page.keyboard.press("Shift+ArrowDown")
    page.wait_for_function(
        "orig => { const r = document.querySelector('[data-canvas-node=\"button_1\"]')?.getBoundingClientRect(); return Boolean(r && r.left >= orig.x + 6 && r.top >= orig.y + 6); }",
        arg=before_nudge,
        timeout=5000,
    )
    page.locator("#btn-undo").click()
    page.locator("#btn-undo").click()
    assert_button_centered("after-nudge-undo")

    # Verify Duplicate inside AnchorBox offsets child (+24, +24) cleanly without exact overlap
    page.locator('[data-canvas-node="button_1"]').click()
    b1_box = page.locator('[data-canvas-node="button_1"]').bounding_box()
    page.locator("#btn-duplicate").click()
    page.wait_for_selector('[data-canvas-node="button_2"]', timeout=8000)
    b2_box = page.locator('[data-canvas-node="button_2"]').bounding_box()
    if not b1_box or not b2_box or abs((b2_box["x"] - b1_box["x"]) - 24) > 6 or abs((b2_box["y"] - b1_box["y"]) - 24) > 6:
        raise RuntimeError(f"Expected duplicated AnchorBox child offset (+24, +24), got b1={b1_box}, b2={b2_box}")
    page.locator("#btn-undo").click()
    page.wait_for_function("() => !document.querySelector('[data-canvas-node=\"button_2\"]')", timeout=8000)

    # Verify Playground Button Inspector & C++/PySide6/.ui code export on starter AnchorBox
    page.locator('[data-canvas-node="button_1"]').click()
    page.wait_for_selector('#inspector-body .insp-category-tabs [data-insp-tab="icon"]', timeout=8000)
    text_input = page.locator('#inspector-body [data-prop-key="text"]')
    text_input.fill("Deploy Studio")
    text_input.dispatch_event("change")
    page.locator('#inspector-body .insp-category-tabs [data-insp-tab="icon"]').click()
    page.wait_for_selector('#inspector-body [data-prop-key="icon"]', timeout=5000)
    select_fluent_combo(page, "prop-combo-button_1-icon", "Save")
    page.wait_for_selector('#inspector-body [data-property="fluentLayout"]:not([hidden])', timeout=5000)
    page.wait_for_timeout(200)

    page.locator("#btn-code").click()
    page.wait_for_selector("#code-drawer:not([hidden])")
    for fmt in ("cpp", "python", "ui"):
        page.locator(f'.drawer-tab[data-format="{fmt}"]').click()
        code = page.locator("#code-output code").inner_text()
        if "Deploy Studio" not in code:
            raise RuntimeError(f"Expected 'Deploy Studio' in exported {fmt} code")
        if fmt in ("cpp", "python") and ("setIconGlyph" not in code or "AnchorLayout" not in code):
            raise RuntimeError(f"Expected setIconGlyph and AnchorLayout in exported {fmt} code")
    page.locator("#btn-close-drawer").click()

    # Play mode interaction on starter button_1
    hitbox = page.locator('[data-canvas-node="button_1"]')
    box = hitbox.bounding_box()
    if not box or box["width"] <= 0 or box["height"] <= 0:
        raise RuntimeError(f"Invalid WASM hitbox bounds for button_1: {box}")
    page.locator("#mode-play").click()
    page.wait_for_timeout(150)
    page.mouse.click(box["x"] + box["width"] / 2, box["y"] + box["height"] / 2)
    page.wait_for_function(
        "() => document.querySelector('#event-pill').textContent.includes('button_1')",
        timeout=10000,
    )
    page.locator("#mode-edit").click()

    # Clear Canvas preserves AnchorLayout root; Restore Sample brings back button_1
    page.locator("#node-crumb button").first.click()
    page.locator("#btn-clear-canvas").click()
    assert node_count(page) == 1
    if "AnchorLayout" not in page.locator("#selected-api-hint").inner_text():
        raise RuntimeError("Clear Canvas unexpectedly lost AnchorLayout root")
    page.locator("#btn-restore-sample").click()
    page.wait_for_selector('[data-canvas-node="button_1"]', timeout=10000)

    verify_snapshot_protocol(page)

    # Verify 3D Layer Inspector overlay & depth card selection in WASM mode
    page.locator("#btn-layer-3d").click()
    page.wait_for_selector("#layer3d-stage:not([hidden])", timeout=5000)
    page.wait_for_selector("#layer3d-controls:not([hidden])", timeout=5000)
    page.wait_for_selector('#layer3d-stage[data-has-snapshot="1"]', timeout=8000)
    if page.locator(".layer3d-card").count() < 2:
        raise RuntimeError("Expected 3D Layer Inspector to render root and child cards")
    leaf_bg = page.locator('.layer3d-card.is-leaf.has-snapshot[data-layer-node-id="button_1"]').evaluate(
        "el => getComputedStyle(el).backgroundImage"
    )
    if "blob:" not in (leaf_bg or ""):
        raise RuntimeError(f"Expected leaf 3D card to share the live WASM snapshot, got: {leaf_bg!r}")
    page.locator('.layer3d-card[data-layer-node-id="button_1"]').click()
    page.wait_for_selector('.layer3d-card[data-layer-node-id="button_1"].is-selected', timeout=5000)
    page.locator("#btn-layer3d-focus").click()
    if page.locator("#btn-layer3d-focus").get_attribute("aria-pressed") != "true":
        raise RuntimeError("Expected #btn-layer3d-focus aria-pressed='true' after toggle")
    page.screenshot(path=str(output_dir / "studio-wasm-layer3d.png"))
    page.locator("#btn-layer3d-close").click()
    page.wait_for_function("() => document.querySelector('#layer3d-stage')?.hidden", timeout=5000)

    # Verify Play + 3D live perspective interactive canvas and seamless Edit <-> Play 3D switching
    page.locator("#mode-play").click()
    page.locator("#btn-layer-3d").click()
    page.wait_for_selector("#canvas-shell.is-play-3d", timeout=5000)
    if page.locator("#mode-play").get_attribute("aria-pressed") != "true":
        raise RuntimeError("Entering 3D in Play mode unexpectedly switched back to Edit mode")
    if page.locator("#layer3d-stage").is_visible():
        raise RuntimeError("Expected exploded #layer3d-stage hidden in Play + 3D mode")
    if page.locator("#layer3d-depth-field").is_visible() or page.locator("#btn-layer3d-focus").is_visible() or page.locator("#btn-layer3d-isolate").is_visible():
        raise RuntimeError("Expected Edit-only depth/focus/isolate controls hidden in Play + 3D mode")
    page.wait_for_function(
        "() => getComputedStyle(document.querySelector('#wasm-stage')).transform.startsWith('matrix3d(')",
        timeout=5000,
    )
    page.wait_for_timeout(140)
    play_tf_before = page.evaluate("() => getComputedStyle(document.querySelector('#wasm-stage')).transform")
    if not play_tf_before or not play_tf_before.startswith("matrix3d("):
        raise RuntimeError(f"Expected 3D perspective transform on #wasm-stage in Play+3D, got {play_tf_before!r}")
    page.evaluate("() => { document.querySelector('#event-pill').textContent = ''; }")
    shell_box = page.locator("#canvas-shell").bounding_box()
    if not shell_box or shell_box["width"] <= 0 or shell_box["height"] <= 0:
        raise RuntimeError(f"Missing #canvas-shell bounds in Play+3D: {shell_box}")
    # #wasm-stage rotates around transform-origin: 50% 50%, so the centered button stays at #canvas-shell center.
    page.mouse.click(shell_box["x"] + shell_box["width"] / 2, shell_box["y"] + shell_box["height"] / 2)
    page.wait_for_function(
        "() => document.querySelector('#event-pill').textContent.includes('button_1')",
        timeout=10000,
    )
    page.wait_for_timeout(120)
    page.screenshot(path=str(output_dir / "studio-wasm-play-3d.png"))
    page.mouse.move(shell_box["x"] + 12, shell_box["y"] + 12)
    page.mouse.down()
    page.mouse.move(shell_box["x"] + 82, shell_box["y"] + 42, steps=6)
    page.mouse.up()
    play_tf_after = page.evaluate("() => getComputedStyle(document.querySelector('#wasm-stage')).transform")
    if play_tf_after == play_tf_before:
        raise RuntimeError("Expected outer-backdrop orbit drag in Play+3D to rotate #wasm-stage")
    page.locator("#mode-edit").click()
    page.wait_for_selector('#layer3d-stage:not([hidden])[data-has-snapshot="1"]', timeout=8000)
    page.locator("#mode-play").click()
    page.wait_for_selector("#canvas-shell.is-play-3d", timeout=5000)
    page.locator("#btn-layer3d-close").click()
    page.wait_for_function("() => !document.querySelector('#canvas-shell')?.classList.contains('is-play-3d')", timeout=5000)
    if page.locator("#mode-play").get_attribute("aria-pressed") != "true":
        raise RuntimeError("Closing 3D in Play mode should remain in Play mode")
    page.locator("#mode-edit").click()

    # Verify selection-bar tooltips and multi-select hiding + batch property editing in WASM mode
    page.locator('[data-canvas-node="button_1"]').click()
    for sel_id in ("#sel-ai-refine", "#sel-up", "#sel-down", "#sel-dup", "#sel-del"):
        btn = page.locator(sel_id)
        if not (btn.get_attribute("title") or "").strip() or not (btn.get_attribute("aria-label") or "").strip():
            raise RuntimeError(f"Expected tooltip & aria-label on selection bar action {sel_id}")
    page.locator("#btn-duplicate").click()
    page.wait_for_selector('[data-canvas-node="button_2"]', timeout=8000)
    page.locator('[data-canvas-node="button_1"]').click(modifiers=["Shift"])
    page.wait_for_selector("#multi-selection-layer:not([hidden])", timeout=5000)
    for hidden_id in ("#sel-ai-refine", "#sel-up", "#sel-down"):
        if page.locator(hidden_id).is_visible():
            raise RuntimeError(f"Expected single-node action {hidden_id} hidden during multi-select")
    for visible_id in ("#sel-dup", "#sel-del"):
        if not page.locator(visible_id).is_visible() or page.locator(visible_id).is_disabled():
            raise RuntimeError(f"Expected batch action {visible_id} visible and enabled during multi-select")
    if page.locator("#multi-selection-layer .multi-sel-item").count() != 2:
        raise RuntimeError("Expected 2 multi-selection overlay items after Shift-click in WASM mode")
    page.locator('#inspector-body [data-prop-key="text"]').fill("Batch WASM")
    page.locator('#inspector-body [data-prop-key="text"]').dispatch_event("change")
    page.wait_for_timeout(150)
    page.locator("#btn-code").click()
    page.wait_for_selector("#code-drawer:not([hidden])")
    batch_cpp = page.locator("#code-output code").inner_text()
    if batch_cpp.count("Batch WASM") != 2:
        raise RuntimeError(f"Expected both selected buttons updated to 'Batch WASM', got:\n{batch_cpp}")
    page.locator("#btn-close-drawer").click()
    page.locator("#btn-undo").click()
    page.locator("#btn-code").click()
    page.wait_for_selector("#code-drawer:not([hidden])")
    if "Batch WASM" in page.locator("#code-output code").inner_text():
        raise RuntimeError("Expected single Undo to revert batch edit across both widgets")
    page.locator("#btn-close-drawer").click()
    page.locator("#btn-undo").click()
    page.wait_for_function("() => !document.querySelector('[data-canvas-node=\"button_2\"]')", timeout=8000)

    # Expand Extensions -> Window -> Charts quick-add smoke verification
    ensure_palette_category_open(page, "extensions")
    for ext_type, node_id in (("ParticleBackdrop", "particle_backdrop_1"), ("SpatialView", "spatial_view_1"), ("QmlView", "qml_view_1")):
        btn = page.locator(f'.palette-item[data-type="{ext_type}"] .palette-add-btn')
        btn.scroll_into_view_if_needed()
        btn.click()
        page.wait_for_selector(f'[data-canvas-node="{node_id}"]', timeout=10000)
        page.locator("#btn-undo").click()
        page.wait_for_function("id => !document.querySelector(`[data-canvas-node=\"${id}\"]`)", arg=node_id, timeout=8000)

    ensure_palette_category_open(page, "windowing-foundation")
    win_btn = page.locator('.palette-item[data-type="Window"] .palette-add-btn')
    win_btn.scroll_into_view_if_needed()
    win_btn.click()
    page.wait_for_selector('[data-canvas-node="window_1"]', timeout=10000)
    page.locator("#btn-undo").click()
    page.wait_for_function("() => !document.querySelector('[data-canvas-node=\"window_1\"]')", timeout=8000)

    ensure_palette_category_open(page, "charts")
    pie_btn = page.locator('.palette-item[data-type="PieChart"] .palette-add-btn')
    pie_btn.scroll_into_view_if_needed()
    pie_btn.click()
    page.wait_for_selector('[data-canvas-node="pie_chart_1"]', timeout=10000)
    page.locator("#btn-undo").click()
    page.wait_for_function("() => !document.querySelector('[data-canvas-node=\"pie_chart_1\"]')", timeout=8000)

    # Capture dense 17-node serial-console template in WASM 3D Layer Inspector (plus Focus Chain mode)
    page.locator("#btn-templates").click()
    page.wait_for_selector("#templates-modal[open]", timeout=5000)
    page.locator('#templates-grid .template-card[data-template-id="serial-console"]').click()
    page.wait_for_selector('[data-canvas-node="sc_wave"]', timeout=10000)
    page.locator("#btn-layer-3d").click()
    page.wait_for_selector('#layer3d-stage:not([hidden])[data-has-snapshot="1"]', timeout=8000)
    page.locator('.layer3d-card[data-layer-node-id="sc_wave"]').click()
    page.wait_for_selector('.layer3d-card[data-layer-node-id="sc_wave"].is-selected', timeout=5000)
    page.wait_for_timeout(120)
    page.screenshot(path=str(output_dir / "studio-wasm-layer3d-serial.png"))
    page.locator("#btn-layer3d-focus").click()
    if page.locator(".layer3d-card.is-dimmed").count() == 0:
        raise RuntimeError("Expected Focus chain to dim unrelated layers on serial-console template")
    page.wait_for_timeout(120)
    page.screenshot(path=str(output_dir / "studio-wasm-layer3d-serial-focus.png"))
    page.locator("#btn-layer3d-close").click()
    page.wait_for_function("() => document.querySelector('#layer3d-stage')?.hidden", timeout=5000)

    # Test Dark theme + Simplified Chinese inheritance on starter canvas
    page.goto(base_url + "zh-CN/", wait_until="domcontentloaded")
    page.wait_for_selector("html[data-i18n-ready]", timeout=10000)
    page.evaluate("() => localStorage.setItem('fluent-qt-theme', 'dark')")
    page.locator('[data-i18n="nav.studio"]').click()
    page.wait_for_url("**/studio/?lang=zh", timeout=10000)
    wait_wasm_settled(page)
    page.wait_for_selector('[data-canvas-node="button_1"]', timeout=15000)
    if page.evaluate("() => document.documentElement.dataset.theme") != "dark":
        raise RuntimeError("Studio did not inherit dark theme from homepage")
    if page.locator("#btn-code").inner_text().strip() != "导出代码":
        raise RuntimeError("Expected Chinese Export Code button after entering from zh-CN homepage")
    page.wait_for_timeout(150)
    page.screenshot(path=str(output_dir / "studio-wasm-dark.png"))

    page.evaluate(
        """() => {
            localStorage.setItem('fluent-qt-theme', 'light');
            window.dispatchEvent(new StorageEvent('storage', { key: 'fluent-qt-theme', newValue: 'light' }));
        }"""
    )
    page.wait_for_function("() => document.documentElement.dataset.theme === 'light'", timeout=5000)

    # Test English inheritance from root homepage
    page.goto(base_url, wait_until="domcontentloaded")
    page.wait_for_selector("html[data-i18n-ready]", timeout=10000)
    page.locator('[data-i18n="nav.studio"]').click()
    page.wait_for_url("**/studio/?lang=en", timeout=10000)
    wait_wasm_settled(page)
    page.wait_for_selector('[data-canvas-node="button_1"]', timeout=15000)
    if page.evaluate("() => document.documentElement.lang") != "en":
        raise RuntimeError("Expected lang='en' when opening Studio from English homepage")
    if page.locator("#btn-code").inner_text().strip() != "Export Code":
        raise RuntimeError("Expected English 'Export Code' button after entering from EN homepage")

    # Deep link ?template=settings: multi-col Grid/HBox reflow, Play -> Edit sibling isolation, Field climb & Slider Inspector
    page.goto(base_url + "studio/?lang=zh&template=settings", wait_until="domcontentloaded")
    wait_wasm_settled(page)
    page.wait_for_selector('[data-canvas-node="btn_apply"]', timeout=15000)

    theme_box = page.locator('[data-canvas-node="field_theme"]').bounding_box()
    port_box = page.locator('[data-canvas-node="field_port"]').bounding_box()
    apply_box = page.locator('[data-canvas-node="btn_apply"]').bounding_box()
    reset_box = page.locator('[data-canvas-node="btn_reset"]').bounding_box()
    if not all((theme_box, port_box, apply_box, reset_box)):
        raise RuntimeError("Missing initial settings hitboxes for responsive check")
    if port_box["x"] <= theme_box["x"] + 100 or abs(port_box["y"] - theme_box["y"]) > 12:
        raise RuntimeError(f"Expected 2-col side-by-side grid in Desktop view, got theme={theme_box}, port={port_box}")
    if reset_box["x"] <= apply_box["x"] + 20:
        raise RuntimeError(f"Expected horizontal buttons in Desktop view, got apply={apply_box}, reset={reset_box}")

    page.locator('.viewport-group [data-width="400"]').click()
    page.wait_for_function(
        """() => {
            const shell = document.querySelector('#canvas-shell');
            const t = document.querySelector('[data-canvas-node="field_theme"]')?.getBoundingClientRect();
            const p = document.querySelector('[data-canvas-node="field_port"]')?.getBoundingClientRect();
            const a = document.querySelector('[data-canvas-node="btn_apply"]')?.getBoundingClientRect();
            const r = document.querySelector('[data-canvas-node="btn_reset"]')?.getBoundingClientRect();
            const b = document.querySelector('[data-canvas-node="info_1"]')?.getBoundingClientRect();
            const c = document.querySelector('[data-canvas-node="card_1"]')?.getBoundingClientRect();
            const sRect = shell?.getBoundingClientRect();
            return Boolean(
                shell && shell.dataset.viewportTier === 'compact' &&
                sRect && sRect.width <= 410 &&
                t && p && p.top >= t.bottom - 4 && Math.abs(p.left - t.left) <= 8 &&
                a && r && r.top >= a.bottom - 4 &&
                b && c && b.right <= sRect.right - 2 && c.right <= sRect.right - 2
            );
        }""",
        timeout=10000,
    )
    page.locator('.viewport-group [data-width="860"]').click()
    page.wait_for_function(
        """() => {
            const shell = document.querySelector('#canvas-shell');
            const t = document.querySelector('[data-canvas-node="field_theme"]')?.getBoundingClientRect();
            const p = document.querySelector('[data-canvas-node="field_port"]')?.getBoundingClientRect();
            return Boolean(
                shell && shell.dataset.viewportTier === 'expanded' &&
                t && p && p.left > t.left + 100 && Math.abs(p.top - t.top) <= 12
            );
        }""",
        timeout=10000,
    )

    # Regression: Play interaction on sibling B (switch_motion) must survive editing component A (slider_scale)
    sw_hit = page.locator('[data-canvas-node="switch_motion"]').bounding_box()
    rst_hit = page.locator('[data-canvas-node="btn_reset"]').bounding_box()
    if not sw_hit or not rst_hit:
        raise RuntimeError("Missing hitboxes for Play -> Edit isolation check")
    page.locator("#mode-play").click()
    page.wait_for_timeout(120)
    page.mouse.click(sw_hit["x"] + min(20, sw_hit["width"] / 3), sw_hit["y"] + sw_hit["height"] / 2)
    page.wait_for_function(
        "() => document.querySelector('#event-pill').textContent.includes('switch_motion')",
        timeout=10000,
    )
    page.mouse.click(rst_hit["x"] + rst_hit["width"] / 2, rst_hit["y"] + rst_hit["height"] / 2)
    page.wait_for_function(
        "() => document.querySelector('#event-pill').textContent.includes('btn_reset')",
        timeout=10000,
    )
    page.locator("#mode-edit").click()

    page.locator('[data-canvas-node="slider_scale"]').click()
    page.wait_for_selector('#inspector-body .insp-category-tabs [data-insp-tab="icon"]', timeout=8000)
    page.locator('#inspector-body .insp-category-tabs [data-insp-tab="icon"]').click()
    page.wait_for_selector('#inspector-body [data-prop-key="handleSize"]', timeout=5000)
    page.locator('#inspector-body [data-prop-key="handleSize"]').evaluate(
        """el => {
            el.value = '24';
            el.dispatchEvent(new Event('input', { bubbles: true }));
            el.dispatchEvent(new Event('change', { bubbles: true }));
        }"""
    )
    page.wait_for_function(
        "() => document.querySelector('#inspector-body [data-property=\"handleSize\"] output')?.textContent.includes('24')",
        timeout=5000,
    )
    page.wait_for_timeout(120)

    page.locator('[data-canvas-node="switch_motion"]').click()
    page.wait_for_selector('#inspector-body [data-prop-key="isOn"] [data-value="true"]', timeout=8000)
    if page.locator('#inspector-body [data-prop-key="isOn"] [data-value="true"]').get_attribute("aria-checked") != "false":
        raise RuntimeError("Editing slider_scale reset sibling switch_motion isOn back to true")

    page.locator("#btn-code").click()
    page.wait_for_selector("#code-drawer:not([hidden])")
    cpp_code = page.locator("#code-output code").inner_text()
    if "setHandleSize(24)" not in cpp_code:
        raise RuntimeError("Expected setHandleSize(24) in exported C++ after editing slider_scale")
    if "switch_motion->setIsOn(true)" in cpp_code:
        raise RuntimeError("switch_motion unexpectedly reset to setIsOn(true) in exported C++")
    page.locator("#btn-close-drawer").click()

    page.locator("#btn-undo").click()
    page.locator("#btn-undo").click()
    page.wait_for_function(
        "() => document.querySelector('#inspector-body [data-prop-key=\"isOn\"] [data-value=\"true\"]')?.getAttribute('aria-checked') === 'true'",
        timeout=8000,
    )
    page.locator("#node-crumb button").first.click()
    page.wait_for_timeout(120)

    # Full Field ancestry climb to Grid & HBox reorder checks
    ensure_palette_category_open(page, "basic-input")
    tog_info = page.locator('.palette-item[data-type="ToggleSwitch"] .palette-item-info')
    tog_info.scroll_into_view_if_needed()
    t_box = tog_info.bounding_box()
    s_loc = page.locator('[data-canvas-node="slider_scale"]')
    s_loc.scroll_into_view_if_needed()
    s_box = s_loc.bounding_box()
    if not t_box or not s_box:
        raise RuntimeError("Missing geometry for Field ancestry climb check in settings template")
    page.mouse.move(t_box["x"] + t_box["width"] / 2, t_box["y"] + t_box["height"] / 2)
    page.mouse.down()
    page.mouse.move(s_box["x"] + s_box["width"] * 0.78, s_box["y"] + s_box["height"] / 2, steps=8)
    page.wait_for_selector("#drag-preview-box:not([hidden])", timeout=10000)
    container_tag = page.locator("#drop-container-tag").inner_text()
    if "Grid" not in container_tag and "网格" not in container_tag:
        raise RuntimeError(f"Expected full-Field ancestry climb to Grid container, got tag={container_tag!r}")
    page.keyboard.press("Escape")
    page.wait_for_function("() => Boolean(document.querySelector('#drag-preview-box')?.hidden)", timeout=8000)

    a_loc = page.locator('[data-canvas-node="btn_apply"]')
    r_loc = page.locator('[data-canvas-node="btn_reset"]')
    a_loc.scroll_into_view_if_needed()
    a_box = a_loc.bounding_box()
    r_box = r_loc.bounding_box()
    if not a_box or not r_box or r_box["x"] <= a_box["x"]:
        raise RuntimeError("Unexpected initial order of btn_apply and btn_reset before canvas reorder drag")
    page.mouse.move(r_box["x"] + r_box["width"] / 2, r_box["y"] + r_box["height"] / 2)
    page.mouse.down()
    page.mouse.move(a_box["x"] + 8, a_box["y"] + a_box["height"] / 2, steps=10)
    page.wait_for_selector("#drag-preview-box:not([hidden])", timeout=10000)
    page.mouse.up()
    page.wait_for_function(
        """() => {
            const a = document.querySelector('[data-canvas-node="btn_apply"]')?.getBoundingClientRect();
            const r = document.querySelector('[data-canvas-node="btn_reset"]')?.getBoundingClientRect();
            return Boolean(a && r && r.left < a.left);
        }""",
        timeout=10000,
    )
    page.locator("#btn-undo").click()
    page.wait_for_function(
        """() => {
            const a = document.querySelector('[data-canvas-node="btn_apply"]')?.getBoundingClientRect();
            const r = document.querySelector('[data-canvas-node="btn_reset"]')?.getBoundingClientRect();
            return Boolean(a && r && r.left > a.left);
        }""",
        timeout=10000,
    )

    # Verify Slider playground-aligned inspector: category tabs, tickPosition -> tickInterval visibleWhen, reset properties
    page.locator('[data-canvas-node="slider_scale"]').click()
    page.wait_for_selector('#inspector-body .insp-category-tabs [data-insp-tab="appearance"]', timeout=8000)
    page.locator('#inspector-body .insp-category-tabs [data-insp-tab="appearance"]').click()
    page.wait_for_selector('#inspector-body [data-prop-key="tickPosition"]', timeout=5000)
    if not page.locator('#inspector-body [data-property="tickInterval"]').is_hidden():
        raise RuntimeError("Expected Slider tickInterval to stay hidden while tickPosition is NoTicks")
    select_fluent_combo(page, "prop-combo-slider_scale-tickPosition", "TicksBothSides")
    page.wait_for_selector('#inspector-body [data-property="tickInterval"]:not([hidden])', timeout=5000)
    page.wait_for_timeout(180)
    page.screenshot(path=str(output_dir / "studio-wasm-inspector-slider.png"))
    if page.locator("#btn-reset-props").is_disabled():
        raise RuntimeError("Expected #btn-reset-props to be enabled after editing slider_scale")
    page.locator("#btn-reset-props").click()
    page.wait_for_function("() => document.querySelector('#btn-reset-props')?.disabled === true", timeout=5000)

    # Verify ?template=analytics deep link still works cleanly
    page.goto(base_url + "studio/?lang=zh&template=analytics", wait_until="domcontentloaded")
    wait_wasm_settled(page)
    page.wait_for_selector('[data-canvas-node="chart_line"]', timeout=15000)


def verify_loading_state(browser, base_url: str, output_dir: Path) -> None:
    loading_context = browser.new_context(viewport={"width": 1440, "height": 900})
    loading_page = loading_context.new_page()
    held_routes = []
    loading_errors: list[str] = []
    loading_page.on("pageerror", lambda err: loading_errors.append(f"pageerror: {err}"))

    def intercept_wasm(route):
        if route.request.method == "HEAD":
            route.continue_()
            return
        held_routes.append(route)

    loading_page.add_init_script("try { localStorage.setItem('fluent-qt-theme', 'light'); } catch (_) {}")
    loading_page.route("**/fluent_qt_gallery.wasm*", intercept_wasm)
    try:
        loading_page.goto(base_url + "studio/?lang=zh", wait_until="domcontentloaded")
        loading_page.wait_for_selector("#wasm-loader", state="visible", timeout=8000)
        layout_ok = loading_page.evaluate(
            """() => {
                const shell = document.querySelector('#canvas-shell');
                const loader = document.querySelector('#wasm-loader');
                const wasm = document.querySelector('#wasm-stage');
                const sch = document.querySelector('#schematic-stage');
                if (!shell || !loader || !wasm || !sch) return { ok: false, reason: 'missing stage nodes' };
                const s = shell.getBoundingClientRect();
                const l = loader.getBoundingClientRect();
                const w = wasm.getBoundingClientRect();
                const c = sch.getBoundingClientRect();
                const schOpacity = getComputedStyle(sch).opacity;
                return {
                    ok: shell.classList.contains('is-wasm-loading')
                        && !shell.classList.contains('is-wasm-ready')
                        && !shell.classList.contains('is-static-only')
                        && Math.abs(l.top - s.top) <= 2
                        && Math.abs(w.top - s.top) <= 2
                        && Math.abs(c.top - s.top) <= 2
                        && l.height >= 500
                        && schOpacity === '0',
                    shellTop: s.top,
                    loaderTop: l.top,
                    wasmTop: w.top,
                    schTop: c.top,
                    schOpacity,
                    loaderHeight: l.height,
                    cls: shell.className,
                };
            }"""
        )
        if not layout_ok.get("ok"):
            raise RuntimeError(f"WASM loading overlay layout mismatch: {layout_ok}")

        output_dir.mkdir(parents=True, exist_ok=True)
        loading_page.wait_for_timeout(200)
        loading_page.screenshot(path=str(output_dir / "studio-loading-light.png"))

        # Verify inherited theme updates loading overlay cleanly on storage event
        loading_page.evaluate(
            """() => {
                localStorage.setItem('fluent-qt-theme', 'dark');
                window.dispatchEvent(new StorageEvent('storage', { key: 'fluent-qt-theme', newValue: 'dark' }));
            }"""
        )
        loading_page.wait_for_function("() => document.documentElement.dataset.theme === 'dark'", timeout=5000)
        loading_page.wait_for_timeout(180)
        loading_page.screenshot(path=str(output_dir / "studio-loading-dark.png"))
        for _ in range(50):
            if held_routes:
                break
            loading_page.wait_for_timeout(100)
        if not held_routes:
            raise RuntimeError("Expected WASM GET request to be intercepted during loading verification")
        if loading_errors:
            raise RuntimeError(f"Loading state page errors: {loading_errors}")
    finally:
        for route in held_routes:
            try:
                route.abort()
            except Exception:
                pass
        try:
            loading_page.unroute_all(behavior="ignoreErrors")
        except Exception:
            pass
        loading_context.close()


def verify_platform_shortcuts(browser, base_url: str) -> None:
    for platform, lang, modifier, hint, redo in (
        ("Windows", "en", "Control", "Ctrl+K", "Ctrl+Shift+Z"),
        ("Linux", "zh", "Control", "Ctrl+K", "Ctrl+Shift+Z"),
        ("macOS", "en", "Meta", "⌘K", "⇧⌘Z"),
    ):
        page = browser.new_page()
        try:
            page.add_init_script(f"""Object.defineProperty(navigator, 'userAgentData',
                {{value: {{platform: {json.dumps(platform)}}}}});
                localStorage.setItem('fluent-qt-studio-intro-v1', 'seen');""")
            page.goto(base_url + f"studio/?renderer=schematic&lang={lang}")
            page.wait_for_selector('#runtime-badge[data-state="schematic"]')
            assert page.locator("#btn-ai kbd").inner_text() == hint, platform
            assert redo in page.locator("#btn-redo").get_attribute("title"), platform
            page.keyboard.press(modifier + "+k")
            page.locator("#ai-modal:not([hidden])").wait_for()
        finally:
            page.close()


def verify_batch_checkbox_exports(page, base_url, output_dir, *, wasm=False):
    children = [
        {"id": "alpha", "type": "CheckBox", "props": {"text": "Alpha", "checked": False, "checkState": "Unchecked"}},
        {"id": "beta", "type": "CheckBox", "props": {"text": "Beta", "checked": False}},
        {"id": "mixed", "type": "CheckBox", "props": {"text": "Mixed", "tristate": True, "checkState": "PartiallyChecked"}},
    ]
    doc = {"schemaVersion": 1, "root": {"id": "root", "type": "VBox", "children": children}}
    token = base64.urlsafe_b64encode(json.dumps(doc).encode()).decode().rstrip("=")
    page.goto("about:blank")
    page.goto(base_url + ("studio/?lang=en" if wasm else "studio/?renderer=schematic&lang=en") + "#state=v1." + token)
    if wasm:
        wait_wasm_settled(page)
    page.locator('[data-canvas-node="alpha"]').click()
    page.locator('[data-canvas-node="beta"]').click(modifiers=["Shift"])
    page.locator("#tab-props").click()
    page.locator('#inspector-body [data-prop-key="checked"]').evaluate("input => input.click()")
    if wasm:
        page.evaluate("""() => {
          window.checkedStates = {};
          window.addEventListener('message', e => {
            if (e.data?.state === 'studio-inspected') {
              const detail = e.data.detail;
              window.checkedStates[detail.nodeId] = detail.schema?.values?.checkState;
            }
          });
        }""")
        for item, expected in (("alpha", "Checked"), ("beta", "Checked"), ("mixed", "PartiallyChecked")):
            page.locator(f'[data-canvas-node="{item}"]').click()
            page.wait_for_function("([id, expected]) => window.checkedStates[id] === expected", arg=[item, expected])
    else:
        states = page.locator('#schematic-stage input[type=checkbox]').evaluate_all(
            "inputs => inputs.map(i => [i.checked, i.indeterminate])")
        assert states == [[True, False], [True, False], [False, True]], states
    page.locator("#btn-code").click()
    for fmt, ext in (("cpp", "cpp"), ("python", "py"), ("ui", "ui")):
        page.locator(f'[data-format="{fmt}"]').click()
        (output_dir / ("batch-checks." + ext)).write_text(page.locator("#code-output code").inner_text() + "\n")
    page.locator('[data-format="json"]').click()
    saved = json.loads(page.locator("#code-output code").inner_text())
    assert [c["props"]["checkState"] for c in saved["root"]["children"]] == ["Checked", "Checked", "PartiallyChecked"]


def verify_ai_controls(page, base_url, output_dir, wasm):
    source = "## Example\r\n\r\n````markdown\r\n```cpp\r\nint n;\r\n```\r\n~~~\r\n````\r\n\r\n~~~sh\necho ready"
    doc = {"root": {"id": "root", "type": "VBox", "children": [
        {"id": "notes", "type": "MarkdownView", "props": {"markdown": source}},
        {"id": "steps", "type": "ThoughtChain", "props": {"items": ["Read | Completed | 120 | Input"]}},
        {"id": "prompt", "type": "PromptComposer", "props": {"attachments": ["plan.md | MD"]}},
    ]}}
    token = base64.urlsafe_b64encode(json.dumps(doc).encode()).decode().rstrip("=")
    page.goto("about:blank")
    renderer = "" if wasm else "&renderer=schematic"
    page.goto(f"{base_url}studio/?lang=en{renderer}#state=v1.{token}")
    if wasm:
        wait_wasm_settled(page)
        for node in ("notes", "steps", "prompt"):
            page.locator(f'#canvas-shell.is-wasm-ready [data-canvas-node="{node}"]').wait_for()
    else:
        view = page.locator('#schematic-stage [data-sch-id="notes"]')
        view.locator("pre").first.wait_for(state="attached")
        blocks = view.locator(".sch-codeblock pre").all_text_contents()
        assert blocks == ["```cpp\nint n;\n```\n~~~", "echo ready"], blocks
        assert view.locator(".sch-lang-pill").all_text_contents() == ["MARKDOWN", "SH"]
        assert page.locator(".sch-thought-row.is-completed .sch-thought-title").inner_text() == "Read"
        assert "plan.md" in page.locator(".sch-composer-chip").inner_text()
    page.locator('[data-canvas-node="prompt"]').click()
    editor = page.locator('#inspector-body textarea[data-prop-key="text"]')
    editor.fill("Review the plan")
    editor.dispatch_event("change")
    page.locator("#canvas-shell").screenshot(path=str(output_dir / "ai-controls.png"))
    page.locator("#btn-code").click()
    page.locator('[data-format="json"]').click()
    saved = json.loads(page.locator("#code-output code").inner_text())
    assert saved["root"]["children"][2]["props"]["text"] == "Review the plan"


def verify_brand_token_download(page, base_url, output_dir, wasm):
    doc = {"design": {"theme": "dark"}, "root": {"id": "root", "type": "VBox"}}
    token = base64.urlsafe_b64encode(json.dumps(doc).encode()).decode().rstrip("=")
    page.goto("about:blank")
    page.goto(base_url + ("studio/?lang=en" if wasm else "studio/?renderer=schematic&lang=en") + "#state=v1." + token)
    if wasm:
        wait_wasm_settled(page)
    shell = page.locator("#canvas-shell")
    page.wait_for_selector('#canvas-shell[data-canvas-theme="dark"]')
    page.locator("#btn-code").click()
    page.locator('[data-format="dtcg"]').click()
    def download(name):
        with page.expect_download() as pending:
            page.locator("#btn-download-code").click()
        file = pending.value
        assert file.suggested_filename.endswith(".tokens.json")
        path = output_dir / name
        file.save_as(path)
        return json.loads(path.read_text())
    inherited = download("inherited.tokens.json")
    assert "brand" not in inherited and "color" not in inherited
    page.locator("#btn-close-drawer").click()
    page.locator('[data-artboard-accent="#8764B8"]').click()
    page.locator("#btn-code").click()
    page.locator('[data-format="dtcg"]').click()
    seeded = download("brand.tokens.json")
    def hex_color(value):
        assert value["colorSpace"] == "srgb"
        return "#" + "".join(f"{round(channel * 255):02X}" for channel in value["components"])
    assert hex_color(seeded["brand"]["seed"]["$value"]) == "#8764B8"
    assert hex_color(seeded["color"]["dark"]["accentDefault"]["$value"]) == shell.evaluate(
        "el => getComputedStyle(el).getPropertyValue('--accent').trim().toUpperCase()")
    page.emulate_media(forced_colors="active")
    try:
        page.wait_for_selector('#canvas-shell[data-canvas-theme="high-contrast"]')
        assert shell.evaluate("el => el.style.getPropertyValue('--accent')") == ""
        assert "contrast" not in seeded["color"]
        assert json.loads(page.locator("#code-output code").inner_text()) == seeded
    finally:
        page.emulate_media(forced_colors="none")


def verify_batch_numeric_editor(page, base_url):
    doc = {"root": {"id": "root", "type": "VBox", "children": [
        {"id": "slider", "type": "Slider", "props": {"minimum": 0, "maximum": 100, "value": 2}},
        {"id": "stars", "type": "RatingControl", "props": {"maxRating": 5, "value": 2}},
    ]}}
    token = base64.urlsafe_b64encode(json.dumps(doc).encode()).decode().rstrip("=")
    page.goto("about:blank")
    page.goto(base_url + "studio/?renderer=schematic&lang=en#state=v1." + token)
    for first, second in (("slider", "stars"), ("stars", "slider")):
        page.locator(f'[data-canvas-node="{first}"]').click()
        page.locator(f'[data-canvas-node="{second}"]').click(modifiers=["Shift"])
        page.locator("#tab-props").click()
        field = page.locator('#inspector-body input[data-prop-key="value"]')
        assert (field.get_attribute("min"), field.get_attribute("max")) == ("0", "5")
        field.fill("80")
        field.press("Tab")
    page.locator("#btn-code").click()
    page.locator('[data-format="json"]').click()
    saved = json.loads(page.locator("#code-output code").inner_text())
    assert [c["props"]["value"] for c in saved["root"]["children"]] == [2, 2]


def overlapping_buttons_url(base_url, wasm, lang="en"):
    buttons = [{"id": name, "type": "Button", "props": {"text": text, "fluentStyle": style, "anchorPosition": "Center"}}
               for name, text, style in (("back", "AAAA", "Accent"), ("front", "BBBB", "Standard"))]
    doc = {"schemaVersion": 1, "root": {"id": "root", "type": "AnchorBox", "children": buttons}}
    token = base64.urlsafe_b64encode(json.dumps(doc).encode()).decode().rstrip("=")
    renderer = "" if wasm else "&renderer=schematic"
    return base_url + "studio/?lang=" + lang + renderer + "#state=v1." + token


def verify_layout_audit(page, base_url, output_dir, wasm):
    renderer = "" if wasm else "&renderer=schematic"
    page.goto(base_url + "studio/?template=device-monitor&intro=0&audit=1&lang=en" + renderer)
    expect(page.locator("#audit-results section")).to_have_count(3, timeout=45000)
    expect(page.locator("#audit-results [data-target]")).to_have_count(0)
    expect(page.locator("#audit-status")).to_contain_text("Measured in Qt" if wasm else "Schematic estimate")
    page.keyboard.press("Escape")
    page.goto("about:blank")
    url = overlapping_buttons_url(base_url, wasm).replace("?lang=en", "?lang=en&intro=0&audit=1")
    page.goto(url, wait_until="domcontentloaded")
    dialog = page.locator("#layout-audit")
    expect(dialog).to_be_visible(timeout=45000)
    findings = dialog.locator('[data-target="front"]')
    expect(findings).to_have_count(3, timeout=12000)
    expect(dialog.locator("#audit-status")).to_contain_text("Measured in Qt" if wasm else "Schematic estimate")
    assert findings.evaluate_all("rows => rows.map(row => row.dataset.auditWidth)") == ["400", "620", "860"]
    expect(findings.first).to_contain_text("front / back")
    stage = page.locator("#wasm-stage" if wasm else "#schematic-stage")
    assert stage.evaluate("el => el.style.width") == ""
    expect(page.locator("#btn-undo")).to_be_disabled()
    output_dir.mkdir(parents=True, exist_ok=True)
    dialog.screenshot(path=str(output_dir / ("layout-qt.png" if wasm else "layout-estimate.png")))
    findings.first.click()
    expect(dialog).not_to_be_visible()
    expect(page.locator("#selected-id-pill")).to_have_text("#front")
    expect(page.locator('.viewport-group [data-width="400"]')).to_have_attribute("aria-pressed", "true")
    expect(page.locator("#btn-undo")).to_be_disabled()
    page.locator("#btn-audit").click()
    page.keyboard.press("Escape")
    expect(dialog).not_to_be_visible()
    expect(page.locator("#btn-audit")).to_be_enabled()
    assert stage.evaluate("el => el.style.width") == ""
    expect(page.locator("#selected-id-pill")).to_have_text("#front")
    page.locator("#btn-share-preview").click()
    shared = page.locator(".preview-share input[readonly]").input_value()
    assert "&view=" in shared
    page.goto("about:blank")
    page.goto(shared)
    if wasm:
        wait_wasm_settled(page)
    expect(page.locator("#selected-id-pill")).to_have_text("#front")
    expect(page.locator('#stage-frame.audit-width')).to_be_visible()
    assert stage.evaluate("el => el.clientWidth") == 400


def verify_narrow_layer_actions(page, base_url, wasm):
    initial_size = page.viewport_size
    try:
        for lang in ("ru", "es", "ja"):
            page.set_viewport_size({"width": 320, "height": 860})
            page.goto(overlapping_buttons_url(base_url, wasm, lang))
            if wasm:
                wait_wasm_settled(page)
            else:
                expect(page.locator("#schematic-banner")).to_be_visible()
            page.locator("#btn-layer-3d").click()
            for width in (320, 375):
                page.set_viewport_size({"width": width, "height": 860})
                for name, action in (("front", "lock"), ("back", "hide")):
                    page.locator(f'[data-layer-node-id="{name}"]').press("Shift+F10")
                    page.locator(f'[data-pick-node="{name}"] [data-action="{action}"]').press("Enter")
                    # The wrapped status buttons must not push the scene over the inspector.
                    page.locator("#tab-layers").click(timeout=5000)
                    expect(page.locator(f'.tree-row[data-node-id="{name}"] .is-flagged')).to_be_visible()
                    page.locator("#tab-props").click()
                page.locator("#btn-layer3d-show").click()
                page.locator("#btn-unlock-picking").click()
                page.locator("#tab-layers").click()
                expect(page.locator("#outline-tree .is-flagged")).to_have_count(0)
                page.locator("#tab-props").click()
    finally:
        page.set_viewport_size(initial_size)


def verify_overlap_picking(page, base_url, output_dir, wasm):
    page.goto("about:blank")
    page.goto(overlapping_buttons_url(base_url, wasm))
    if wasm:
        wait_wasm_settled(page)
    front = page.locator('[data-canvas-node="front"]')
    rear = page.locator('[data-canvas-node="back"]')
    picked = page.locator("#selected-id-pill")
    dialog = page.locator("#layer-picker")
    front.click()
    front.click(modifiers=["Alt"])
    assert picked.inner_text() == "#back"
    front.click(modifiers=["Alt"])
    assert picked.inner_text() == "#front"
    front.click(button="right")
    assert dialog.locator(".pick-row").evaluate_all("rs => rs.map(r => r.dataset.pickNode)") == ["front", "back"]
    page.keyboard.press("ArrowDown")
    assert rear.evaluate("n => n.classList.contains('is-pick-preview')")
    page.keyboard.press("Enter")
    assert picked.inner_text() == "#back"
    front.click(button="right")
    dialog.locator('[data-pick-node="front"] [data-action="lock"]').click()
    rear.click()
    assert picked.inner_text() == "#back"
    page.locator("#btn-unlock-picking").click()
    front.click()
    page.locator("#btn-layer-3d").click()
    if wasm:
        page.locator('#layer3d-stage[data-has-snapshot="1"]').wait_for()
    top = page.locator('.layer3d-card[data-layer-node-id="front"]')
    bottom = page.locator('.layer3d-card[data-layer-node-id="back"]')
    top.click(modifiers=["Alt"])
    assert picked.inner_text() == "#back"
    top.click(button="right")
    dialog.locator('[data-pick-node="back"] [data-action="select"]').hover()
    if wasm:
        # A layout reply can replace the snapshot while the picker is still open.
        image = page.evaluate("""() => {
            const frame = document.querySelector('#wasm-stage');
            const session = new URL(frame.src).searchParams.get('host-session');
            const stage = document.querySelector('#layer3d-stage');
            frame.contentWindow.postMessage({source: 'fluent-qt-site', type: 'studio-refresh', session}, location.origin);
            return stage.style.getPropertyValue('--layer3d-image');
        }""")
        page.wait_for_function("""previous => {
            const current = document.querySelector('#layer3d-stage').style.getPropertyValue('--layer3d-image');
            return current && current !== previous;
        }""", arg=image)
    assert bottom.evaluate("n => n.classList.contains('is-pick-preview')")
    page.keyboard.press("Escape")
    expect(dialog.locator(".pick-row")).to_have_count(0)
    expect(page.locator(".is-pick-preview")).to_have_count(0)
    assert top.is_visible()
    initial = top.evaluate("n => n.style.top")
    spread = page.locator("#btn-layer3d-spread")
    spread.click()
    assert top.evaluate("n => n.style.top") != bottom.evaluate("n => n.style.top")
    bottom.click()
    assert picked.inner_text() == "#back"
    page.locator("#canvas-shell").screenshot(path=str(output_dir / "studio-separated-layers.png"))
    spread.click()
    assert top.evaluate("n => n.style.top") == initial
    top.click(button="right")
    dialog.locator('[data-pick-node="front"] [data-action="hide"]').click()
    assert not top.count() and bottom.is_visible()
    page.locator("#mode-play").click()
    assert spread.is_hidden() and page.locator("#btn-layer3d-show").is_hidden()
    page.locator("#mode-edit").click()
    page.locator("#btn-layer3d-show").click()
    assert top.is_visible()
    # Removing a focused card should let keyboard navigation continue in the scene.
    top.focus()
    page.keyboard.press("Shift+F10")
    assert dialog.is_visible()
    # Reopen synchronously before the queued close event runs.
    top.evaluate("""card => new Promise(resolve => {
        const dialog = document.querySelector('#layer-picker');
        dialog.addEventListener('close', () => resolve(), {once: true});
        dialog.close();
        card.dispatchEvent(new KeyboardEvent('keydown', {key: 'F10', shiftKey: true, bubbles: true}));
    })""")
    expect(dialog.locator('[data-pick-node="front"]')).to_be_visible()
    page.keyboard.press("Escape")
    expect(dialog.locator(".pick-row")).to_have_count(0)
    assert top.evaluate("n => document.activeElement === n")
    for action, restore in [("hide", "#btn-layer3d-show"), ("lock", "#btn-unlock-picking")]:
        page.keyboard.press("Shift+F10")
        dialog.locator(f'[data-pick-node="front"] [data-action="{action}"]').press("Enter")
        expect(dialog.locator(".pick-row")).to_have_count(0)
        assert bottom.evaluate("n => document.activeElement === n")
        page.keyboard.press("Home")
        assert page.locator(".layer3d-card.is-root").evaluate("n => document.activeElement === n")
        page.locator(restore).press("Enter")
        assert top.evaluate("n => document.activeElement === n")
    assert page.locator("#btn-undo").is_disabled()


def verify_layer_snapshot_and_keyboard(page, base_url, output_dir):
    page.goto("about:blank")
    page.goto(overlapping_buttons_url(base_url, True))
    wait_wasm_settled(page)
    page.locator("#btn-layer-3d").click()
    back = page.locator('.layer3d-card.is-obscured[data-layer-node-id="back"]')
    front = page.locator('.layer3d-card.has-snapshot[data-layer-node-id="front"]')
    back.wait_for()
    front.wait_for()
    assert "Outline only" in back.inner_text()
    assert back.evaluate("el => getComputedStyle(el).backgroundImage") == "none"
    assert front.evaluate(r"""async node => {
      const url = getComputedStyle(node).backgroundImage.match(/^url\("(.*)"\)$/)[1];
      const image = await (await fetch(url)).blob();
      return image.type === 'image/png' && image.size > 0;
    }""")
    page.screenshot(path=str(output_dir / "studio-wasm-occluded-layer.png"))
    page.locator('.layer3d-card[tabindex="0"]').focus()
    page.keyboard.press("End")
    assert front.evaluate("node => document.activeElement === node && node.getAttribute('aria-pressed') === 'true'")
    assert front.evaluate("""node => {
      const depth = document.querySelector('#layer3d-depth');
      depth.value = '40'; depth.dispatchEvent(new Event('input', {bubbles:true}));
      return node.isConnected && getComputedStyle(node).transform.includes('40');
    }""")
    page.locator("#mode-play").click()
    frame = next(f for f in page.frames if "/gallery/" in f.url)
    frame.evaluate("""() => {
      window.captureRequests = 0;
      window.addEventListener('message', e => { if(e.data?.type === 'studio-snapshot') window.captureRequests++; });
    }""")
    for width in (620, 400, 860):
        page.locator(f'button[data-width="{width}"]').click()
        # Allow the debounced snapshot timer to fire if Play accidentally schedules one.
        page.wait_for_timeout(250)
    assert frame.evaluate("window.captureRequests") == 0
    page.locator("#mode-edit").click()
    front.wait_for()


def verify_layer_isolation(page, base_url, wasm):
    page.add_init_script("if (location.origin !== 'null') localStorage.setItem('fluent-qt-studio-intro-v1', 'seen')")
    page.goto(base_url + "studio/?lang=en" + ("" if wasm else "&renderer=schematic"))
    page.locator("#btn-templates").click()
    page.locator('#templates-grid [data-template-id="serial-console"]').click()
    if wasm:
        wait_wasm_settled(page)
    page.locator("#tab-layers").click()
    page.locator("#btn-layer-3d").click()
    stage = page.locator("#layer3d-stage")
    stage.wait_for()
    if wasm:
        page.locator('#layer3d-stage[data-has-snapshot="1"]').wait_for()
    scene = page.locator(".layer3d-scene")
    isolate = page.locator("#btn-layer3d-isolate")
    local = page.locator("#layer3d-stage.is-local-view")

    def select(node):
        page.locator(f'#outline-tree [data-node-id="{node}"] .tree-type').click()

    select("sc_main")
    page.locator("#btn-layer3d-focus").click()
    lit = page.locator(".layer3d-card:not(.is-dimmed)").evaluate_all("cards => cards.map(c => c.dataset.layerNodeId)")
    assert set(lit) == {"root", "sc_main"}, lit
    page.locator("#btn-layer3d-focus").click()
    stage.dispatch_event("wheel", {"deltaY": -6000})
    full_transform = scene.evaluate("e => e.style.transform")
    assert full_transform.startswith("scale(1.8)"), full_transform
    select("sc_wave")
    isolate.click()
    local.wait_for()
    assert isolate.get_attribute("aria-pressed") == "true"
    assert not page.locator('.layer3d-card[data-layer-node-id="root"]').count()
    stage.dispatch_event("wheel", {"deltaY": -6000})
    assert scene.evaluate("e => e.style.transform").startswith("scale(2.4)")
    select("root")
    isolate.click()
    local.wait_for(state="detached")
    assert page.locator("#selected-id-pill").inner_text() == "#sc_wave"
    assert scene.evaluate("e => e.style.transform") == full_transform
    page.keyboard.press("/")
    local.wait_for()
    page.keyboard.press("Escape")
    local.wait_for(state="detached")
    assert stage.is_visible()

    def flag_in_local_view(node, action):
        isolate.click()
        local.wait_for()
        page.locator(f'[data-layer-node-id="{node}"]').press("Shift+F10")
        page.locator(f'[data-pick-node="{node}"] [data-action="{action}"]').press("Enter")
        page.keyboard.press("Escape")
        local.wait_for(state="detached")

    count = node_count(page)
    wave = page.locator('#outline-tree [data-node-id="sc_wave"]')
    for action, restore in (("hide", "#btn-layer3d-show"), ("lock", "#btn-unlock-picking")):
        select("sc_wave")
        flag_in_local_view("sc_wave", action)
        expect(page.locator(".layer3d-card.is-root")).to_be_focused()
        expect(page.locator("#selected-id-pill")).to_have_text("#root")
        page.keyboard.press("Delete")
        # Explicit outline selection of an unavailable layer must not mutate the document either.
        select("sc_wave")
        page.keyboard.press("ControlOrMeta+d")
        assert node_count(page) == count
        expect(wave.locator(".is-flagged")).to_be_visible()
        page.locator(restore).click()

    # An unavailable ancestor excludes just its descendants from the saved multi-selection.
    select("sc_wave")
    row = wave.element_handle()
    page.locator('#outline-tree [data-node-id="sc_send"]').click(modifiers=["Shift"])
    assert row.evaluate("n => n.isConnected && n.classList.contains('is-multi-selected')")
    flag_in_local_view("sc_tx_card", "hide")
    expect(page.locator('.layer3d-card[data-layer-node-id="sc_wave"]')).to_be_focused()
    expect(page.locator('#outline-tree [aria-selected="true"]')).to_have_count(1)
    expect(wave).to_have_attribute("aria-selected", "true")
    page.locator("#btn-layer3d-show").click()
    isolate.click()
    local.wait_for()
    page.locator("#mode-play").click()
    assert isolate.is_hidden()
    page.keyboard.press("Escape")
    assert page.locator("#btn-layer-3d").get_attribute("aria-pressed") == "false"


def verify_cancelled_marquee(browser, base_url):
    page = browser.new_page(viewport={"width": 1440, "height": 900})
    page.add_init_script("localStorage.setItem('fluent-qt-studio-intro-v1', 'seen')")
    buttons = [{"id": name, "type": "Button", "props": {"text": name, "anchorPosition": "Center",
                "anchorOffsetX": offset}} for name, offset in (("first", -80), ("second", 80))]
    doc = {"schemaVersion": 1, "root": {"id": "root", "type": "AnchorBox", "children": buttons}}
    token = base64.urlsafe_b64encode(json.dumps(doc).encode()).decode().rstrip("=")
    try:
        for cancel in ("Escape", "pointercancel", "blur"):
            page.goto("about:blank")
            page.goto(base_url + "studio/?renderer=schematic&lang=en#state=v1." + token)
            page.locator('[data-canvas-node="first"]').click()
            shell = page.locator("#canvas-shell").bounding_box()
            page.mouse.move(shell["x"] + 8, shell["y"] + 8)
            if cancel == "pointercancel":
                page.keyboard.down("Shift")
            page.evaluate("window.addEventListener('pointerdown', e => window.testPointerId = e.pointerId, {once:true})")
            page.mouse.down()
            page.mouse.move(shell["x"] + shell["width"] - 12, shell["y"] + shell["height"] - 12, steps=6)
            page.locator('#multi-selection-layer:not([hidden]) [data-multi-node="second"]').wait_for()
            if cancel == "Escape":
                page.keyboard.press("Escape")
            elif cancel == "pointercancel":
                page.evaluate("window.dispatchEvent(new PointerEvent('pointercancel', {pointerId:window.testPointerId}))")
                page.keyboard.up("Shift")
            else:
                page.evaluate("window.dispatchEvent(new Event('blur'))")
            page.mouse.up()
            assert page.locator("#marquee-box").is_hidden() and page.locator("#multi-selection-layer").is_hidden()
            expect(page.locator('#selected-id-pill')).to_have_text("#first")
            assert page.locator('#inspector-body [data-prop-key="text"]').input_value() == "first"
            page.locator("#tab-layers").click()
            expect(page.locator('.tree-row.is-selected')).to_have_attribute("data-node-id", "first")
            page.keyboard.press("Delete")
            page.locator('[data-sch-id="first"]').wait_for(state="detached")
            assert page.locator('[data-sch-id="second"]').count() == 1
    finally:
        page.close()


def verify_responsive_setting_card(page, base_url: str, wasm: bool) -> None:
    doc = {"schemaVersion": 1, "root": {"id": "root", "type": "VBox", "children": [
        {"id": "settings", "type": "SettingCard", "props": {"title": "Preferences", "stackThreshold": 520},
         "children": [{"id": "action", "type": "Button", "props": {"text": "Apply"}}]}
    ]}}
    token = base64.urlsafe_b64encode(json.dumps(doc).encode()).decode().rstrip("=")
    renderer = "" if wasm else "&renderer=schematic"
    page.goto(f"{base_url}studio/?lang=en{renderer}#state=v1.{token}")
    if wasm:
        wait_wasm_settled(page)
    attribute = "data-canvas-node" if wasm else "data-sch-id"
    for width in (860, 400, 860):
        page.locator(f'button[data-width="{width}"]').click()
        page.wait_for_function("""({attribute, narrow}) => {
            const card = document.querySelector(`[${attribute}="settings"]`)?.getBoundingClientRect();
            const action = document.querySelector(`[${attribute}="action"]`)?.getBoundingClientRect();
            if (!card?.width || !action?.width) return false;
            return narrow ? action.x - card.x < card.width / 3 && action.y - card.y > 24
                          : action.x - card.x > card.width / 2;
        }""", arg={"attribute": attribute, "narrow": width == 400})


def verify_heat_map_editor(page, base_url: str, output_dir: Path, wasm: bool) -> None:
    renderer = "" if wasm else "&renderer=schematic"
    doc = {"schemaVersion": 1, "root": {"id": "root", "type": "VBox", "children": [
        {"id": "heat", "type": "HeatMapChart", "props": {
            "matrixRows": ["-1e308,0,1e308"], "cellValuesVisible": True, "colorScale": "Thermal"}}
    ]}}
    navigation = 0

    def open_document():
        nonlocal navigation
        navigation += 1
        token = base64.urlsafe_b64encode(json.dumps(doc).encode()).decode().rstrip("=")
        page.goto(f"{base_url}studio/?lang=en&case={navigation}{renderer}#state=v1.{token}")

    open_document()
    if wasm:
        wait_wasm_settled(page)
        page.locator('#canvas-shell.is-wasm-ready [data-canvas-node="heat"]').wait_for(state="visible")
        # Start editing as soon as the catalog field appears, before Qt returns its schema.
        page.evaluate("""() => {
            const observer = new MutationObserver(() => {
                const field = document.querySelector('textarea[data-prop-key="matrixRows"]');
                if (!field) return;
                observer.disconnect();
                field.focus();
            });
            observer.observe(document.querySelector('#inspector-body'), {childList: true});
            window.addEventListener('message', ({source, data}) => {
                if (source === document.querySelector('#wasm-stage').contentWindow &&
                    data?.state === 'studio-inspected' && data.detail?.nodeId === 'heat')
                    window.heatInspected = true;
            });
        }""")
    selector = '#schematic-stage [data-sch-id="heat"]'
    chart = page.locator(selector)
    if not wasm:
        chart.locator('canvas').wait_for()
        assert chart.locator('.sch-heat-map-value').all_text_contents() == ["-1e+308", "0", "1e+308"]
    page.locator('[data-canvas-node="heat"]').click()
    field = page.locator('textarea[data-prop-key="matrixRows"]')
    errors = page.locator('#studio-matrix-error')
    if wasm:
        page.wait_for_function("() => window.heatInspected")
        expect(field).to_be_focused()
    raw = " 61,62,63\n71,72 "
    field.fill(raw)
    errors.wait_for(state="visible")
    assert "Row 2, column 3" in errors.inner_text() and field.input_value() == raw
    assert field.get_attribute("aria-invalid") == "true"
    if wasm:
        assert page.locator("#wasm-stage").is_hidden()
    page.locator("#btn-code").click()
    if wasm:
        # Leaving the editor must still expose Qt's additional property groups.
        page.locator('#insp-tab-appearance').wait_for(state="attached")
        assert field.input_value() == raw
    for fmt in ("cpp", "python", "ui"):
        page.locator(f'.drawer-tab[data-format="{fmt}"]').click()
        assert page.locator("#btn-copy-code").is_disabled() and page.locator("#btn-download-code").is_disabled()
    page.locator('.drawer-tab[data-format="json"]').click()
    saved = json.loads(page.locator("#code-output").inner_text())
    assert saved["root"]["children"][0]["props"]["matrixRows"] == raw.splitlines()
    assert page.locator("#btn-download-code").is_enabled()
    page.locator('#btn-close-drawer').click()
    if wasm:
        page.evaluate("""() => document.addEventListener('input', () => {
            const frame = document.querySelector('#wasm-stage');
            const labels = document.querySelectorAll('#schematic-stage [data-sch-id="heat"] .sch-heat-map-value');
            window.repairedHeatMap = [getComputedStyle(frame).visibility, Array.from(labels, item => item.textContent)];
        }, {once: true})""")
    field.fill("0,5e-309,1e-308")
    errors.wait_for(state="hidden")
    if wasm:
        assert page.evaluate("window.repairedHeatMap") == ["hidden", ["0", "5e-309", "1e-308"]]
        page.locator("#wasm-stage").wait_for(state="visible")
        page.locator('#canvas-shell.is-wasm-ready [data-canvas-node="heat"]').wait_for(state="visible")
        page.locator("#canvas-shell").screenshot(path=str(output_dir / "heat-map-wasm-scientific.png"))
    else:
        assert chart.locator('.sch-heat-map-value').all_text_contents() == ["0", "5e-309", "1e-308"]
        colors = chart.locator("canvas").evaluate("""el => Array.from(el.getContext('2d').getImageData(0,0,3,1).data)""")
        assert colors[:4] == [22, 12, 51, 255] and colors[-4:] == [252, 243, 176, 255]
        for i, item in enumerate(chart.locator('.sch-heat-map-value').all()):
            color = item.evaluate("el => getComputedStyle(el).color")
            foreground = [int(channel) for channel in re.findall(r"\d+", color)[:3]]
            def luminance(channels):
                linear = [v/3294.6 if v <= 10 else ((v/255+.055)/1.055)**2.4 for v in channels]
                return .2126*linear[0]+.7152*linear[1]+.0722*linear[2]+.05
            ratio = luminance(colors[4*i:4*i+3]) / luminance(foreground)
            assert max(ratio, 1 / ratio) >= 4.5
        chart.screenshot(path=str(output_dir / "heat-map-scientific.png"))
        timings = []
        for size in (8, 64, 128):
            samples = []
            for repeat in range(4):
                lines = [",".join(str((r + c + repeat) % 10) for c in range(size)) for r in range(size)]
                elapsed = field.evaluate("""(el, lines) => {
                    const start = performance.now();
                    el.value = lines.join('\\n');
                    el.dispatchEvent(new Event('input', {bubbles:true}));
                    document.querySelector('#schematic-stage [data-sch-id="heat"]').getBoundingClientRect();
                    return performance.now() - start;
                }""", lines)
                if repeat:
                    samples.append(round(elapsed, 2))
            assert chart.locator("canvas").count() == 1 and chart.locator("*").count() < 80
            assert chart.locator("canvas").evaluate("el=>el.width") == size
            timings.append({"dimension": size, "median_ms": sorted(samples)[1], "elements": chart.locator("*").count()})
        (output_dir / "heat-map-edit-timing.json").write_text(json.dumps(timings, indent=2))
    field.fill("")
    if not wasm:
        assert chart.locator('.sch-heat-map-status').inner_text() == "No matrix data"
    page.locator("#btn-code").click()
    page.locator('.drawer-tab[data-format="ui"]').click()
    assert 'name="formMatrix" stdset="0"><string notr="true">[]' in page.locator("#code-output").inner_text()
    # A previously saved draft must reopen with the original editable text.
    doc = saved
    open_document()
    errors.wait_for(state="visible")
    page.locator('#tab-layers').click()
    page.locator('#outline-tree [data-node-id="heat"]').click()
    page.locator('#tab-props').click()
    assert field.input_value() == raw
    field.fill("10,20")
    field.press("Tab")
    errors.wait_for(state="hidden")
    page.locator("#btn-undo").click()
    errors.wait_for(state="visible")
    assert field.input_value() == raw
    page.locator("#btn-redo").click()
    errors.wait_for(state="hidden")
    assert field.input_value() == "10,20"
    if not wasm:
        props = doc["root"]["children"][0]["props"]
        props.update(matrixRows=["1,2"], loading=True)
        open_document()
        assert chart.locator('.sch-heat-map-status').inner_text() == "Preparing heat map"
        assert chart.locator("canvas").count() == 0
        props.update(matrixRows=["NaN,1", "3,2"], loading=False, colorScale="Accent", coordinateMode="Cartesian")
        doc["design"] = {"theme": "dark", "accentColor": "#a23b72"}
        page.set_viewport_size({"width": 940, "height": 1160})
        open_document()
        assert chart.locator(".sch-heat-map-value").all_text_contents() == ["3", "2", "", "1"]
        assert chart.locator("canvas").evaluate("el => el.getContext('2d').getImageData(0,1,1,1).data[3]") == 0
        chart.screenshot(path=str(output_dir / "heat-map-dark-cartesian.png"))


def run_schematic_checks(page, base_url: str, output_dir: Path) -> None:
    text = "Review <em>literal</em> & diagrams"
    document = {"schemaVersion": 1, "root": {"id": "root", "type": "VBox", "children": [
        {"id": "caption", "type": "TitleBar", "props": {"title": text}},
        {"id": "shell", "type": "Window", "props": {"title": text}},
        {"id": "qml", "type": "QmlView", "props": {"contextText": text}},
    ]}}
    token = base64.urlsafe_b64encode(json.dumps(document).encode()).decode().rstrip("=")
    page.goto(base_url + "studio/?renderer=schematic#state=v1." + token)
    stage = page.locator("#schematic-stage")
    stage.get_by_text(text, exact=True).first.wait_for()
    if stage.locator("em").count() or stage.inner_text().count(text) != 3:
        raise RuntimeError("Shared Studio captions must remain literal text")
    comparisons = [("same", "same"), ("", ""), ("old", "new")]
    document["root"]["children"] = [
        {"id": f"diff_{i}", "type": "DiffView", "props": {"originalText": before, "modifiedText": after,
         "viewMode": "Unified" if i == 1 else "SideBySide"}} for i, (before, after) in enumerate(comparisons)]
    token = base64.urlsafe_b64encode(json.dumps(document).encode()).decode().rstrip("=")
    page.goto("about:blank")
    page.goto(base_url + "studio/?renderer=schematic#state=v1." + token)
    for i, (before, after) in enumerate(comparisons):
        source = stage.locator(f'[data-sch-id="diff_{i}"] .sch-diff-body pre')
        source.first.wait_for(state="attached")
        assert source.all_text_contents() == ([before] if i == 1 else [before, after])
    page.goto(base_url + "studio/?lang=zh&renderer=schematic", wait_until="domcontentloaded")
    page.wait_for_selector('#runtime-badge[data-state="schematic"]', timeout=10000)
    page.wait_for_selector('#schematic-stage > .sch-anchor-box [data-sch-id="button_1"]', timeout=10000)
    if not page.locator("#wasm-loader").is_hidden():
        raise RuntimeError("#wasm-loader should stay hidden in schematic mode")
    verify_palette_size(page)

    shell_box = page.locator("#canvas-shell").bounding_box()
    sch_btn_box = page.locator('[data-sch-id="button_1"]').bounding_box()
    if not shell_box or not sch_btn_box:
        raise RuntimeError("Missing schematic starter geometry")
    if abs((sch_btn_box["x"] + sch_btn_box["width"] / 2) - (shell_box["x"] + shell_box["width"] / 2)) > 16:
        raise RuntimeError(f"Expected schematic starter button_1 centered horizontally: shell={shell_box}, btn={sch_btn_box}")
    if not page.locator("#tour-layer").is_visible():
        raise RuntimeError("Expected first-visit #tour-layer to appear directly on clean starter canvas")

    # Test Figma live WYSIWYG pointer drag-and-drop in schematic mode (including mid-drag preview + drag_to)
    ensure_palette_category_open(page, "basic-input")
    before = node_count(page)
    btn_item = page.locator('.palette-item[data-type="Button"]')
    btn_item.scroll_into_view_if_needed()
    b_box = btn_item.bounding_box()
    ov_box = page.locator("#edit-overlay").bounding_box()
    if b_box and ov_box:
        page.mouse.move(b_box["x"] + 40, b_box["y"] + b_box["height"] / 2)
        page.mouse.down()
        page.mouse.move(ov_box["x"] + 160, ov_box["y"] + 120, steps=6)
        page.wait_for_selector("#drag-preview-box:not([hidden])", timeout=5000)
        page.wait_for_selector("#drag-ghost.is-docked", timeout=5000)
        page.keyboard.press("Escape")
        page.wait_for_function("() => document.querySelector('#drag-preview-box')?.hidden", timeout=5000)

    btn_item.drag_to(page.locator("#edit-overlay"))
    page.wait_for_function(
        "prev => parseInt(document.querySelector('#node-count').textContent, 10) > prev",
        arg=before,
        timeout=8000,
    )

    # Test Undo / Redo
    page.locator("#btn-undo").click()
    if node_count(page) != before:
        raise RuntimeError("Undo did not revert dragged node in schematic mode")
    page.locator("#btn-redo").click()
    if node_count(page) <= before:
        raise RuntimeError("Redo did not restore dragged node in schematic mode")
    page.locator("#btn-undo").click()

    # Test Play mode interaction on starter button_1
    page.locator("#mode-play").click()
    page.locator('[data-sch-id="button_1"] button').click()
    page.wait_for_function(
        "() => document.querySelector('#event-pill').textContent.includes('button_1')",
        timeout=5000,
    )
    page.locator("#mode-edit").click()

    output_dir.mkdir(parents=True, exist_ok=True)
    page.screenshot(path=str(output_dir / "studio-schematic-light.png"))

    # Verify schematic responsive reflow across Compact (400) -> Desktop (860) on ?template=settings
    page.goto(base_url + "studio/?lang=zh&renderer=schematic&template=settings", wait_until="domcontentloaded")
    page.wait_for_selector('[data-sch-id="field_theme"]', timeout=10000)
    page.locator('.viewport-group [data-width="400"]').click()
    page.wait_for_function(
        """() => {
            const shell = document.querySelector('#canvas-shell');
            const t = document.querySelector('[data-sch-id="field_theme"]')?.getBoundingClientRect();
            const p = document.querySelector('[data-sch-id="field_port"]')?.getBoundingClientRect();
            return Boolean(shell && shell.dataset.viewportTier === 'compact' && t && p && p.top >= t.bottom - 4 && Math.abs(p.left - t.left) <= 8);
        }""",
        timeout=5000,
    )
    page.locator('.viewport-group [data-width="860"]').click()

    # Changing the artboard theme must leave the surrounding site theme alone.
    page.goto(base_url + "studio/?lang=zh&renderer=schematic", wait_until="domcontentloaded")
    page.wait_for_selector('#schematic-stage > .sch-anchor-box [data-sch-id="button_1"]', timeout=10000)
    page.locator("#artboard-bar").wait_for(state="visible", timeout=5000)
    initial_outer_theme = page.evaluate("() => document.documentElement.dataset.theme")
    page.locator("#artboard-theme-dark").click()
    page.wait_for_function(
        "() => document.querySelector('#canvas-shell')?.dataset.canvasTheme === 'dark'",
        timeout=5000,
    )
    if page.evaluate("() => document.documentElement.dataset.theme") != initial_outer_theme:
        raise RuntimeError("Artboard dark toggle leaked into outer document theme")
    page.locator("#artboard-theme-light").click()
    page.wait_for_function(
        "() => document.querySelector('#canvas-shell')?.dataset.canvasTheme === 'light'",
        timeout=5000,
    )
    page.locator('[data-canvas-node="button_1"]').click()
    page.locator("#sel-ai-refine").wait_for(state="visible", timeout=5000)
    page.locator("#sel-ai-refine").click()
    page.wait_for_selector("#ai-modal:not([hidden])", timeout=5000)
    if page.locator('.ai-mode-group [data-ai-mode="refine"]').get_attribute("aria-pressed") != "true":
        raise RuntimeError("Expected #sel-ai-refine to open AI modal directly in refine mode")
    page.locator('.ai-mode-group [data-ai-mode="create"]').click()
    if page.locator("#ai-settings-details").evaluate("el => el.open"):
        raise RuntimeError("Expected AI Config disclosure to start collapsed")
    page.screenshot(path=str(output_dir / "studio-ai-modal.png"))

    # Without Worker/Key configured, clicking Generate prompts user & auto-expands AI Config
    page.locator("#ai-prompt-input").fill("创建一个带左侧导航、延迟趋势图和节点状态表的云端监控台")
    page.locator("#btn-ai-run").click()
    page.wait_for_function(
        "() => document.querySelector('#ai-status')?.dataset.tone === 'info' && document.querySelector('#ai-settings-details')?.open",
        timeout=5000,
    )
    page.screenshot(path=str(output_dir / "studio-ai-modal-settings.png"))

    # Switch to Custom API, quick-fill DeepSeek preset, and mock OpenAI-compatible response
    page.locator('[data-ai-provider="custom"]').click()
    page.locator('[data-ai-preset="deepseek"]').click()
    page.locator("#ai-api-key").fill("sk-test-local-only")
    # One streamed page exercises navigation, charts, tables and editor controls.
    document = {
        "design": {"theme": "dark", "accentColor": "#00B7C3"},
        "root": {"id": "root", "type": "NavigationView", "children": [
            {"id": "overview", "type": "VBox", "children": [
                {"id": "areachart", "type": "AreaChart", "props": {"values": [38, 41, 36]}},
                {"id": "datagrid", "type": "DataGrid", "props": {"modelData": [["api-gateway-us", "Healthy"]]}},
                {"id": "tabs", "type": "TabView", "props": {"items": ["main.cpp", "README.md"]}},
                {"id": "files", "type": "TreeView", "props": {"items": ["src/", "  main.cpp"]}},
                {"id": "editor", "type": "TextEdit", "props": {"plainText": "int main() {}"}},
            ]},
        ]},
    }
    chunk = {
        "id": "studio-test", "object": "chat.completion.chunk", "model": "deepseek-chat",
        "choices": [{"index": 0, "delta": {"content": json.dumps(document)}, "finish_reason": "stop"}],
        "usage": {"prompt_tokens": 100, "completion_tokens": 20, "prompt_tokens_details": {"cached_tokens": 80}},
    }
    page.route("https://api.deepseek.com/v1/chat/completions", lambda route: route.fulfill(
        content_type="text/event-stream", body=f"data: {json.dumps(chunk)}\n\ndata: [DONE]\n\n",
    ))
    page.locator("#btn-ai-run").click()
    page.wait_for_function("() => document.querySelector('#ai-modal')?.hidden", timeout=5000)
    page.wait_for_selector('#schematic-stage .sch-navview', timeout=5000)
    page.wait_for_function(
        "() => document.querySelector('#canvas-shell')?.dataset.canvasTheme === 'dark'",
        timeout=5000,
    )
    if page.evaluate("() => document.documentElement.dataset.theme") != initial_outer_theme:
        raise RuntimeError("AI-generated dark design leaked into outer website theme")
    page.wait_for_selector('#schematic-stage .sch-status-pill.is-ok', timeout=5000)
    page.wait_for_selector('#schematic-stage [data-sch-id="areachart"] polygon', timeout=5000)
    grid_text = page.locator('#schematic-stage [data-sch-id="datagrid"] .sch-table').inner_text()
    if "api-gateway-us" not in grid_text or "BasicInput" in grid_text:
        raise RuntimeError(f"Expected DataGrid to render real custom modelData rows, got: {grid_text!r}")
    event_text = page.locator("#event-pill").inner_text()
    if "80%" not in event_text:
        raise RuntimeError(f"Expected cache hit rate telemetry in event pill, got: {event_text!r}")
    for selector in (".sch-tree", ".sch-textedit", ".sch-tabbar"):
        page.locator(f"#schematic-stage {selector}").wait_for(state="attached")
    page.screenshot(path=str(output_dir / "studio-ai-generated.png"))

    # Undo cleanly restores starter canvas (root + button_1)
    page.locator("#btn-undo").click()
    page.wait_for_selector('#schematic-stage > .sch-anchor-box [data-sch-id="button_1"]', timeout=5000)

    # Verify Templates Picker modal: opens cleanly, lists all 8 presets, loads dark/light presets without outer theme leak, closes on Escape
    page.locator("#tab-layers").click()
    target = page.locator('#outline-tree [data-node-id="button_1"]')
    target.click()
    if not page.locator("#templates-modal").is_hidden():
        raise RuntimeError("Expected #templates-modal to start hidden")
    page.locator("#btn-templates").click()
    page.wait_for_selector("#templates-modal[open]", timeout=5000)
    cards = page.locator("#templates-grid").get_by_role("button")
    assert cards.count() == 8
    cards.last.focus()
    page.keyboard.press("Tab")
    assert page.locator("#btn-close-templates").evaluate("(el) => el === document.activeElement")
    page.keyboard.press("Shift+Tab")
    assert cards.last.evaluate("(el) => el === document.activeElement")
    page.keyboard.press("Delete")
    assert target.count() == 1
    page.keyboard.press("Escape")
    page.wait_for_function("() => document.activeElement.id === 'btn-templates'")
    page.keyboard.press("Enter")
    page.wait_for_selector("#templates-modal[open]")
    if "模板" not in page.locator("#templates-modal-title").inner_text():
        raise RuntimeError(f"Expected localized Templates modal title, got {page.locator('#templates-modal-title').inner_text()!r}")
    if page.locator("#templates-grid .template-card").count() != 8:
        raise RuntimeError(f"Expected 8 template cards, got {page.locator('#templates-grid .template-card').count()}")
    page.locator('#templates-grid .template-card[data-template-id="device-monitor"]').click()
    page.wait_for_function("() => !document.querySelector('#templates-modal').open", timeout=5000)
    page.wait_for_function("() => document.querySelector('#canvas-shell')?.dataset.canvasTheme === 'dark'", timeout=5000)
    if page.evaluate("() => document.documentElement.dataset.theme") != initial_outer_theme:
        raise RuntimeError("Dark template preset leaked into outer website theme")
    if page.locator("#outline-tree .tree-row").count() <= 2:
        raise RuntimeError("Expected device-monitor template to populate outline rows")
    page.locator("#btn-templates").click()
    page.wait_for_selector("#templates-modal[open]", timeout=5000)
    assert page.locator('#templates-grid [aria-current="true"]').get_attribute("data-template-id") == "device-monitor"
    page.keyboard.press("Escape")
    page.locator("#btn-undo").click()
    page.locator("#btn-templates").click()
    assert not page.locator('#templates-grid [data-template-id="device-monitor"][aria-current="true"]').count()
    page.locator('#templates-grid .template-card[data-template-id="ai-workbench"]').click()
    page.wait_for_function("() => document.querySelector('#canvas-shell')?.dataset.canvasTheme === 'dark'", timeout=5000)
    page.locator("#btn-templates").click()
    page.locator('#templates-grid .template-card[data-template-id="serial-console"]').click()
    page.wait_for_function("() => document.querySelector('#canvas-shell')?.dataset.canvasTheme === 'light'", timeout=5000)

    # Verify direct First-Time 4-step Spotlight Tour (no redundant welcome card), persistence, and header replay
    page.evaluate("() => { localStorage.removeItem('fluent-qt-studio-intro-v1'); localStorage.setItem('fluent-qt-theme', 'light'); }")
    page.goto(base_url + "studio/?lang=zh&renderer=schematic", wait_until="domcontentloaded")
    page.wait_for_selector("#tour-layer:not([hidden])", timeout=5000)
    if page.locator("#studio-intro-card").count() != 0:
        raise RuntimeError("Expected redundant #studio-intro-card to be removed")
    if page.locator("#tour-step-badge").inner_text().strip() != "1 / 4":
        raise RuntimeError(f"Expected tour step 1 / 4 on first visit, got {page.locator('#tour-step-badge').inner_text()!r}")
    page.wait_for_timeout(280)
    page.screenshot(path=str(output_dir / "intro-tour-step1-light.png"))

    page.locator("#btn-tour-next").click()
    if page.locator("#tour-step-badge").inner_text().strip() != "2 / 4":
        raise RuntimeError("Expected tour step 2 / 4 after clicking Next")
    page.wait_for_timeout(280)
    page.screenshot(path=str(output_dir / "intro-tour-step2.png"))
    page.locator("#btn-tour-next").click()
    if page.locator("#tour-step-badge").inner_text().strip() != "3 / 4":
        raise RuntimeError("Expected tour step 3 / 4")
    page.locator("#btn-tour-next").click()
    if page.locator("#tour-step-badge").inner_text().strip() != "4 / 4":
        raise RuntimeError("Expected tour step 4 / 4")
    page.locator("#btn-tour-next").click()
    page.wait_for_function("() => document.querySelector('#tour-layer')?.hidden", timeout=5000)
    if page.evaluate("() => localStorage.getItem('fluent-qt-studio-intro-v1')") != "seen":
        raise RuntimeError("Finishing tour did not persist fluent-qt-studio-intro-v1 = 'seen'")

    # Reloading after 'seen' keeps tour hidden, while header #btn-intro replays the tour
    page.reload(wait_until="domcontentloaded")
    page.wait_for_selector('#schematic-stage > .sch-anchor-box [data-sch-id="button_1"]', timeout=5000)
    if not page.locator("#tour-layer").is_hidden():
        raise RuntimeError("Expected #tour-layer to remain hidden on returning visit")
    page.locator("#btn-intro").click()
    page.wait_for_selector("#tour-layer:not([hidden])", timeout=5000)
    page.keyboard.press("Escape")
    page.wait_for_function("() => document.querySelector('#tour-layer')?.hidden", timeout=5000)

    # Verify 3D Layer Inspector (depth slider + layer card selection + close)
    page.locator("#btn-layer-3d").click()
    page.wait_for_selector("#layer3d-stage:not([hidden])", timeout=5000)
    page.wait_for_selector("#layer3d-controls:not([hidden])", timeout=5000)
    if page.locator(".layer3d-card").count() < 2:
        raise RuntimeError("Expected >= 2 cards in 3D Layer Inspector")
    page.locator("#layer3d-depth").fill("42")
    page.locator("#layer3d-depth").dispatch_event("input")
    page.locator('.layer3d-card[data-layer-node-id="button_1"]').click()
    page.wait_for_selector('.layer3d-card[data-layer-node-id="button_1"].is-selected', timeout=5000)
    if "button_1" not in page.locator("#selected-id-pill").inner_text():
        raise RuntimeError("Clicking 3D layer card did not select button_1")
    page.locator("#btn-layer3d-focus").click()
    if page.locator("#btn-layer3d-focus").get_attribute("aria-pressed") != "true":
        raise RuntimeError("Expected #btn-layer3d-focus aria-pressed='true' in schematic 3D view")
    page.screenshot(path=str(output_dir / "studio-schematic-layer3d.png"))
    page.locator("#btn-layer3d-close").click()
    page.wait_for_function("() => document.querySelector('#layer3d-stage')?.hidden", timeout=5000)

    # Verify Play + 3D in schematic fallback mode
    page.locator("#mode-play").click()
    page.locator("#btn-layer-3d").click()
    page.wait_for_selector("#canvas-shell.is-play-3d", timeout=5000)
    if page.locator("#mode-play").get_attribute("aria-pressed") != "true":
        raise RuntimeError("Expected #mode-play to stay active in schematic Play + 3D")
    page.wait_for_function(
        "() => getComputedStyle(document.querySelector('#schematic-stage')).transform.startsWith('matrix3d(')",
        timeout=5000,
    )
    page.wait_for_timeout(140)
    sch_tf = page.evaluate("() => getComputedStyle(document.querySelector('#schematic-stage')).transform")
    if not sch_tf or not sch_tf.startswith("matrix3d("):
        raise RuntimeError(f"Expected 3D perspective transform on #schematic-stage in Play+3D, got {sch_tf!r}")
    page.evaluate("() => { document.querySelector('#event-pill').textContent = ''; }")
    page.locator('[data-sch-id="button_1"]').click()
    page.wait_for_function(
        "() => document.querySelector('#event-pill').textContent.includes('button_1')",
        timeout=5000,
    )
    page.wait_for_timeout(120)
    page.screenshot(path=str(output_dir / "studio-schematic-play-3d.png"))
    page.locator("#mode-edit").click()
    page.wait_for_selector("#layer3d-stage:not([hidden])", timeout=5000)
    page.locator("#btn-layer3d-close").click()
    page.wait_for_function("() => document.querySelector('#layer3d-stage')?.hidden", timeout=5000)

    # Verify Marquee Multi-Select & Shift-Click + Batch Mixed Property Editing + Single Undo
    ensure_palette_category_open(page, "basic-input")
    page.locator('.palette-item[data-type="Button"] .palette-add-btn').click()
    page.wait_for_selector('[data-sch-id="button_2"]', timeout=5000)
    page.locator('[data-canvas-node="button_1"]').click(modifiers=["Shift"])
    page.wait_for_selector("#multi-selection-layer:not([hidden])", timeout=5000)
    for hidden_id in ("#sel-ai-refine", "#sel-up", "#sel-down"):
        if page.locator(hidden_id).is_visible():
            raise RuntimeError(f"Expected single-node action {hidden_id} hidden during schematic multi-select")
    for visible_id in ("#sel-dup", "#sel-del"):
        if not page.locator(visible_id).is_visible():
            raise RuntimeError(f"Expected batch action {visible_id} visible during schematic multi-select")
    if page.locator("#multi-selection-layer .multi-sel-item").count() != 2:
        raise RuntimeError("Expected 2 selected items in #multi-selection-layer after Shift-click")
    if "2" not in page.locator("#selected-type-badge").inner_text():
        raise RuntimeError(f"Expected multi-select badge count '2', got {page.locator('#selected-type-badge').inner_text()!r}")
    if page.locator('#inspector-body [data-property="text"] .insp-mixed-pill').count() != 1:
        raise RuntimeError("Expected Mixed indicator on differing 'text' property")

    # Also exercise Marquee box drag selection across both widgets from empty canvas corner
    shell_box = page.locator("#canvas-shell").bounding_box()
    if not shell_box:
        raise RuntimeError("Missing canvas shell bounds for marquee test")
    page.locator("#canvas-shell").click(position={"x": 8, "y": 8})
    page.wait_for_function("() => document.querySelector('#multi-selection-layer')?.hidden", timeout=5000)
    page.mouse.move(shell_box["x"] + 8, shell_box["y"] + 8)
    page.mouse.down()
    page.mouse.move(shell_box["x"] + shell_box["width"] - 12, shell_box["y"] + shell_box["height"] - 12, steps=8)
    page.wait_for_selector("#marquee-box:not([hidden])", timeout=5000)
    page.mouse.up()
    page.wait_for_selector("#multi-selection-layer:not([hidden])", timeout=5000)
    if page.locator("#multi-selection-layer .multi-sel-item").count() != 2:
        raise RuntimeError("Expected marquee drag to select both widgets")

    batch_text = page.locator('#inspector-body [data-prop-key="text"]')
    batch_text.fill("Batch Sync")
    batch_text.dispatch_event("change")
    page.wait_for_function(
        """() => document.querySelector('[data-sch-id="button_1"]')?.textContent?.includes('Batch Sync')
            && document.querySelector('[data-sch-id="button_2"]')?.textContent?.includes('Batch Sync')""",
        timeout=5000,
    )
    if page.locator('#inspector-body [data-property="text"] .insp-mixed-pill').count() != 0:
        raise RuntimeError("Expected Mixed indicator to clear after batch edit")
    page.locator("#btn-undo").click()
    page.wait_for_function(
        """() => !document.querySelector('[data-sch-id="button_1"]')?.textContent?.includes('Batch Sync')
            && !document.querySelector('[data-sch-id="button_2"]')?.textContent?.includes('Batch Sync')""",
        timeout=5000,
    )

    # Dark theme + ?intro=1 directly enters Spotlight Tour Step 1 / 4
    page.evaluate("() => localStorage.setItem('fluent-qt-theme', 'dark')")
    page.goto(base_url + "studio/?lang=zh&renderer=schematic&intro=1", wait_until="domcontentloaded")
    page.wait_for_selector("#tour-layer:not([hidden])", timeout=5000)
    page.wait_for_timeout(280)
    page.screenshot(path=str(output_dir / "intro-tour-step1-dark.png"))
    page.keyboard.press("Escape")
    page.wait_for_function("() => document.querySelector('#tour-layer')?.hidden", timeout=5000)
    page.evaluate("() => localStorage.setItem('fluent-qt-theme', 'light')")

    # Verify website 9-locale inheritance (ja and zh-TW, plus referrer fallback, localized controls, and home return link)
    page.evaluate("() => localStorage.setItem('fluent-qt-studio-intro-v1', 'seen')")
    page.goto(base_url + "ja/", wait_until="domcontentloaded")
    page.wait_for_selector("html[data-i18n-ready]", timeout=10000)
    ja_href = page.locator('[data-i18n="nav.studio"]').get_attribute("href")
    if ja_href != "../studio/?lang=ja":
        raise RuntimeError(f"Expected Japanese Studio link '../studio/?lang=ja', got {ja_href!r}")
    page.goto(base_url + "studio/?lang=ja&renderer=schematic", wait_until="domcontentloaded")
    page.wait_for_selector('html[data-i18n-ready="1"]', timeout=10000)
    if page.evaluate("() => document.documentElement.lang") != "ja":
        raise RuntimeError("Expected document.documentElement.lang === 'ja'")
    if page.locator("#btn-code").inner_text().strip() != "コードを出力":
        raise RuntimeError(f"Expected Japanese Export Code label, got {page.locator('#btn-code').inner_text()!r}")
    if page.locator("#nav-home-link").get_attribute("href") != "../ja/":
        raise RuntimeError(f"Expected #nav-home-link href '../ja/', got {page.locator('#nav-home-link').get_attribute('href')!r}")
    for removed_sel in ("#btn-lang", "select"):
        if page.locator(removed_sel).count() != 0:
            raise RuntimeError(f"Expected zero {removed_sel} controls in localized Studio toolbar")
    ensure_palette_category_open(page, "basic-input")
    ja_cat = page.locator('.palette-cat[data-category-id="basic-input"] .palette-cat-label').inner_text().strip()
    ja_btn = page.locator('.palette-item[data-type="Button"] .palette-item-name').inner_text().strip()
    if ja_cat != "基本入力" or ja_btn != "ボタン Button":
        raise RuntimeError(f"Unexpected Japanese palette localization: cat={ja_cat!r}, btn={ja_btn!r}")
    page.locator("#btn-templates").click()
    page.wait_for_selector("#templates-modal[open]", timeout=5000)
    ja_tpl_title = page.locator('#templates-grid .template-card[data-template-id="device-monitor"] .template-card-title').inner_text().strip()
    if ja_tpl_title != "機器テレメトリ監視パネル":
        raise RuntimeError(f"Expected Japanese template title, got {ja_tpl_title!r}")
    page.keyboard.press("Escape")
    page.wait_for_function("() => !document.querySelector('#templates-modal').open", timeout=5000)

    # Verify Traditional Chinese entry link & localization (zh-TW/)
    page.goto(base_url + "zh-TW/", wait_until="domcontentloaded")
    page.wait_for_selector("html[data-i18n-ready]", timeout=10000)
    tw_href = page.locator('[data-i18n="nav.studio"]').get_attribute("href")
    if tw_href != "../studio/?lang=zh-TW":
        raise RuntimeError(f"Expected zh-TW Studio link '../studio/?lang=zh-TW', got {tw_href!r}")
    page.goto(base_url + "studio/?lang=zh-TW&renderer=schematic", wait_until="domcontentloaded")
    page.wait_for_selector('html[data-i18n-ready="1"]', timeout=10000)
    if page.evaluate("() => document.documentElement.lang") != "zh-TW":
        raise RuntimeError("Expected document.documentElement.lang === 'zh-TW'")
    if page.locator("#nav-home-link").get_attribute("href") != "../zh-TW/":
        raise RuntimeError(f"Expected #nav-home-link href '../zh-TW/', got {page.locator('#nav-home-link').get_attribute('href')!r}")
    if page.locator("#btn-code").inner_text().strip() != "匯出程式碼":
        raise RuntimeError(f"Expected zh-TW Export Code label, got {page.locator('#btn-code').inner_text()!r}")

    # Verify palette source badges, dismissible schematic banner, and upgraded Fluent schematic controls
    if page.locator('.palette-item[data-type="VBox"] .palette-item-tag.is-source-qt').count() != 1:
        raise RuntimeError("Expected Qt source badge on VBox in schematic mode")
    if page.locator('.palette-item[data-type="SpatialView"] .palette-item-tag.is-source-plugin').count() != 1:
        raise RuntimeError("Expected Plugin source badge on SpatialView in schematic mode")
    if page.locator('.palette-item[data-type="DatePicker"] .is-source-qt, .palette-item[data-type="DatePicker"] .is-source-plugin').count() != 0:
        raise RuntimeError("Core uilib DatePicker must not carry Qt/Plugin source badge")

    page.wait_for_selector("#schematic-banner:not([hidden])", timeout=5000)
    if page.locator("#schematic-banner-cmd").is_visible():
        raise RuntimeError("Expected local serve command hint hidden when ?renderer=schematic was explicitly requested")
    page.locator("#btn-dismiss-schematic-banner").click()
    page.wait_for_function("() => document.querySelector('#schematic-banner')?.hidden", timeout=5000)

    # Exercise actual date inputs and verify richer schematic controls.
    sch_upgrade_doc = {"schemaVersion": 1, "root": {"id": "root", "type": "VBox", "children": [
        {"id": "dp", "type": "DatePicker"},
        {"id": "tp", "type": "TimePicker"},
        {"id": "cdp", "type": "CalendarDatePicker", "props": {"date": "2031-03-14"}},
        {"id": "cv", "type": "CalendarView", "props": {"selectedDate": "2031-03-14"}},
        {"id": "cv_end", "type": "CalendarView", "props": {"selectedDate": "2031-03-21"}},
        {"id": "dtrp", "type": "DateTimeRangePicker", "props": {"startDateTime": "2031-03-10T08:00:00+08:00"}},
        {"id": "compact_range", "type": "DateTimeRangePicker",
         "props": {"startDateTime": "2031-03-14T22:10:00+0530", "endDateTime": "2031-03-15T10:20:00-03"}},
        {"id": "fdz", "type": "FileDropZone"},
        {"id": "spl", "type": "SplashScreen"},
        {"id": "trf", "type": "Transfer"},
        {"id": "sb", "type": "ScrollBar"},
        {"id": "asb", "type": "AnnotatedScrollBar"},
        {"id": "caption", "type": "Label", "props": {"text": "Original"}},
    ]}}
    sch_token = base64.urlsafe_b64encode(json.dumps(sch_upgrade_doc).encode()).decode().rstrip("=")
    page.clock.set_fixed_time(page.evaluate("new Date(2031, 2, 7, 12).toISOString()"))
    page.goto(base_url + "studio/?lang=zh&renderer=schematic#state=v1." + sch_token, wait_until="domcontentloaded")
    page.wait_for_selector('[data-sch-id="asb"] .sch-annotated-sb', timeout=10000)
    page.locator("#mode-play").click()
    date = page.locator('[data-sch-id="dp"] input[type=date]')
    time = page.locator('[data-sch-id="tp"] input[type=time]')
    calendar = page.locator('[data-sch-id="cdp"] input[type=date]')
    assert not date.input_value() and not time.input_value()
    calendar.click()
    calendar.press("Escape")
    assert calendar.input_value() == "2031-03-14"
    assert page.locator("#btn-undo").is_disabled()
    compact_start, compact_end = page.locator('[data-sch-id="compact_range"] input').all()
    assert compact_start.input_value() == "2031-03-14T22:10" and compact_end.input_value() == "2031-03-15T10:20"
    compact_start.fill("2031-03-14T22:45")
    date.fill("2032-02-29")
    time.fill("16:12")
    calendar.fill("2031-04-05")
    start, end = page.locator('[data-sch-id="dtrp"] input').all()
    assert start.input_value() == "2031-03-10T08:00"
    start.fill("2031-03-14T09:30")
    end.fill("2031-03-18T11:15")
    page.locator("#btn-code").click()
    page.locator('[data-format="json"]').click()
    values = {n["id"]: n.get("props", {}) for n in json.loads(page.locator("#code-output code").inner_text())["root"]["children"]}
    assert values["dp"]["date"] == "2032-02-29" and values["tp"]["time"] == "16:12"
    assert values["cdp"]["date"] == "2031-04-05"
    assert values["dtrp"]["startDateTime"] == "2031-03-14T09:30+08:00"
    assert values["dtrp"]["endDateTime"] == "2031-03-18T11:15"
    assert values["compact_range"]["startDateTime"] == "2031-03-14T22:45+0530"
    page.locator("#btn-close-drawer").click()
    for _ in range(3):
        page.locator("#btn-undo").click()
    assert calendar.input_value() == "2031-03-14"
    for sel in (
        '[data-sch-id="cv"] .sch-calendar-dow',
        '[data-sch-id="fdz"] .sch-dropzone',
        '[data-sch-id="spl"] .sch-splash',
        '[data-sch-id="trf"] .sch-transfer',
        '[data-sch-id="sb"] .sch-scrollbar',
        '[data-sch-id="asb"] .sch-annotated-sb',
    ):
        if page.locator(sel).count() != 1:
            raise RuntimeError(f"Expected schematic selector {sel} to render")
    cal_days = page.locator('[data-sch-id="cv"] .sch-calendar-day').count()
    assert cal_days in (28, 35, 42) and page.locator('[data-sch-id="cv"] .sch-calendar-dow span').count() == 7
    for node_id, day in (("cv", "14"), ("cv_end", "21")):
        calendar_grid = page.locator(f'[data-sch-id="{node_id}"] .sch-calendar-grid')
        assert calendar_grid.locator(".is-today").all_text_contents() == ["7"]
        selected = calendar_grid.locator(".is-selected")
        assert selected.all_text_contents() == [day] and selected.evaluate("el => getComputedStyle(el).outlineStyle") == "solid"
    original = date.element_handle()
    page.locator("#mode-edit").click()
    page.locator("#tab-layers").click()
    page.locator('#outline-tree [data-node-id="caption"]').click()
    page.locator("#tab-props").click()
    editor = page.locator('input[data-prop-key="text"]')
    editor.fill("Updated caption")
    editor.press("Tab")
    page.wait_for_function("document.querySelector('[data-sch-id=caption]').textContent.includes('Updated caption')")
    assert original.evaluate("(element) => element.isConnected"), "Editing a sibling rebuilt the date input"
    output_dir.mkdir(parents=True, exist_ok=True)
    page.locator("#canvas-shell").screenshot(path=str(output_dir / "studio-schematic-upgraded-controls.png"))


def verify_wasm_picker_values(page, base_url: str, output_dir: Path) -> None:
    children = [
        {"id": "empty_date", "type": "DatePicker"}, {"id": "empty_time", "type": "TimePicker"},
        {"id": "date", "type": "DatePicker", "props": {"date": "2031-03-14"}},
        {"id": "time", "type": "TimePicker", "props": {"time": "16:12"}},
        {"id": "calendar", "type": "CalendarDatePicker", "props": {"date": "2031-03-14"}},
        {"id": "range", "type": "DateTimeRangePicker",
         "props": {"startDateTime": "2031-03-14T09:30", "endDateTime": "2031-03-18T11:15"}},
        {"id": "sections", "type": "Accordion", "children": [
            {"id": "notes", "type": "Label", "props": {"text": "Release Notes"}}]},
        {"id": "rail", "type": "NavigationView", "props": {"items": [
            "Home", "System telemetry, diagnostics and deployment history across workspaces"]}},
    ]
    doc = {"schemaVersion": 1, "root": {"id": "root", "type": "VBox", "children": children}}
    token = base64.urlsafe_b64encode(json.dumps(doc).encode()).decode().rstrip("=")
    page.goto(base_url + "studio/?lang=en#state=v1." + token, wait_until="domcontentloaded")
    wait_wasm_settled(page)
    page.evaluate("""() => {
        window.pickerInspections = {};
        window.addEventListener('message', ({data, source}) => {
            if (source === document.querySelector('#wasm-stage').contentWindow && data?.state === 'studio-inspected')
                window.pickerInspections[data.detail.nodeId] = data.detail.schema?.values;
        });
    }""")
    page.locator("#tab-layers").click()
    for node_id, key, expected in [
        ("empty_date", "date", None), ("empty_time", "time", None),
        ("calendar", "date", "2031-03-14"), ("date", "date", "2031-03-14"),
        ("range", "startDateTime", "2031-03-14T09:30:00"), ("range", "endDateTime", "2031-03-18T11:15:00"),
        ("time", "time", "16:12:00"),
    ]:
        page.locator(f'#outline-tree [data-node-id="{node_id}"]').click()
        page.wait_for_function("id => Object.hasOwn(window.pickerInspections, id)", arg=node_id)
        values = page.evaluate("id => window.pickerInspections[id]", node_id)
        assert values[key] == expected, (node_id, values[key])
    page.locator("#mode-play").click()
    page.locator("#canvas-shell").screenshot(path=str(output_dir / "studio-wasm-pickers-and-navigation.png"))
    hidden = page.locator('#schematic-stage [data-sch-id="time"] input').element_handle()
    page.locator("#mode-edit").click()
    page.locator("#tab-props").click()
    editor = page.locator('#inspector-body input[data-prop-key="time"]')
    editor.fill("18:24")
    editor.press("Tab")
    assert hidden.evaluate("(element) => element.isConnected && element.value.startsWith('16:12')")
    frame = page.frame_locator("#wasm-stage").locator("body")
    frame.evaluate("""() => parent.postMessage({source:'fluent-qt-gallery', state:'error',
      session:new URL(location.href).searchParams.get('host-session')}, location.origin)""")
    page.wait_for_selector('#canvas-shell.is-static-only')
    assert page.locator('#schematic-stage [data-sch-id="time"] input').input_value().startswith("18:24")



def verify_missing_wasm_fallback_banner(browser, base_url: str) -> None:
    """When WASM is unavailable without ?renderer=schematic, the banner surfaces the local serve.py hint."""
    page = browser.new_page(viewport={"width": 1440, "height": 900})
    page.route("**/gallery/fluent_qt_gallery.wasm", lambda route: route.fulfill(status=404, body=""))
    page.add_init_script("localStorage.setItem('fluent-qt-studio-intro-v1', 'seen');")
    page_errors: list[str] = []
    page.on("pageerror", lambda err: page_errors.append(f"pageerror: {err}"))
    try:
        page.goto(base_url + "studio/?lang=zh", wait_until="domcontentloaded")
        page.wait_for_selector('#runtime-badge[data-state="schematic"]', timeout=10000)
        page.wait_for_selector("#schematic-banner:not([hidden])", timeout=5000)
        page.wait_for_selector("#schematic-banner-cmd:not([hidden])", timeout=5000)
        if "serve.py" not in page.locator("#schematic-banner-cmd").inner_text():
            raise RuntimeError("Expected #schematic-banner-cmd to mention serve.py")
        if page_errors:
            raise RuntimeError(f"Missing-WASM fallback page errors: {page_errors}")
    finally:
        page.close()


def verify_locale_startup(browser, base_url):
    page = browser.new_page()
    page.add_init_script("localStorage.setItem('fluent-qt-studio-intro-v1', 'seen')")
    pending = []
    pattern = "**/studio/locales/ja.json"
    try:
        page.route(pattern, lambda route: pending.append(route))
        page.goto(base_url + "studio/?lang=ja&renderer=schematic", wait_until="commit")
        page.wait_for_function("document.body?.inert")
        assert page.locator("#outline-tree [data-node-id]").count() == 0
        with page.expect_response(pattern):
            # Fetch the real staged bundle and deliver it after the editor has begun booting.
            route = pending[0]
            route.fulfill(response=route.fetch())
        page.wait_for_selector('html[lang="ja"][data-i18n-ready="1"]')
        assert not page.locator("body").evaluate("(el) => el.inert")
        page.locator("#tab-layers").click()
        page.locator('#outline-tree [data-node-id="button_1"]').click()
        page.locator("#tab-props").click()
        editor = page.locator('input[data-prop-key="text"]')
        editor.fill("入力中")
        assert editor.evaluate("(el) => document.activeElement === el && el.value === '入力中'")

        page.unroute(pattern)
        page.route(pattern, lambda route: route.fulfill(status=404, body=""))
        page.reload(wait_until="domcontentloaded")
        page.wait_for_selector('html[lang="en"][data-i18n-ready="1"]')
        assert page.locator("#btn-code").inner_text().strip() == "Export Code"
        assert page.locator("#nav-home-link").get_attribute("href") == "../ja/"
    finally:
        page.close()


def verify_compact_share(browser, base_url, output):
    page = browser.new_page(viewport={"width": 844, "height": 390})
    errors = []
    page.on("pageerror", lambda err: errors.append(str(err)))
    try:
        page.goto(base_url + "studio/?renderer=schematic&lang=en&intro=0")
        target = page.locator('#edit-overlay [data-canvas-node="button_1"]')
        target.click()
        editor = page.locator('#inspector-body [data-prop-key="text"]').first
        editor.fill("Review revised design")
        editor.click()
        expect(editor).to_be_focused()
        expect(target).to_be_in_viewport(ratio=0.85)
        expect(editor).to_be_in_viewport(ratio=0.85)
        page.screenshot(path=str(output / "landscape-edit.png"))
        palette = page.locator('#btn-palette-toggle')
        palette.click()
        expect(page.locator('#palette-panel')).to_be_visible()
        page.keyboard.press("Escape")
        expect(page.locator('#inspector-panel')).to_be_visible()
        page.set_viewport_size({"width": 1440, "height": 900})
        page.locator('.viewport-group [data-width="620"]').click()
        page.locator('#btn-layer-3d').click()
        depth = page.locator('#layer3d-depth')
        depth.focus()
        page.keyboard.press("ArrowRight")
        page.keyboard.press("ArrowRight")
        expect(depth).to_have_value('28')
        page.locator('#btn-share-preview').click()
        dialog = page.locator('.preview-share')
        field = dialog.locator('input[readonly]')
        private_link = field.input_value()
        assert private_link and 'view=' in private_link
        dialog.locator('[type=checkbox]').check()
        shared = field.input_value()
        assert shared and shared != private_link
        for href, content in ((private_link, False), (shared, True)):
            page.goto('about:blank')
            page.goto(href)
            expect(page.locator('#btn-layer-3d')).to_have_attribute('aria-pressed', 'true')
            expect(depth).to_have_value('28')
            expect(page.locator('.viewport-group [aria-pressed="true"]')).to_have_attribute('data-width', '620')
            page.locator('#btn-layer3d-close').click()
            if content:
                expect(editor).to_have_value('Review revised design')
            else:
                expect(editor).not_to_have_value('Review revised design')
        editor.fill('A' * 8500)
        page.locator('#btn-share-preview').click()
        expect(dialog.get_by_role('button', name='Copy link')).to_be_enabled()
        dialog.locator('[type=checkbox]').check()
        expect(dialog.get_by_role('button', name='Copy link')).to_be_disabled()
        expect(dialog.get_by_role('button', name='Save file')).to_be_enabled()
        expect(dialog.get_by_role('status')).to_contain_text('Too long')
        assert not errors, errors
    finally:
        page.close()


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--url", default="http://127.0.0.1:8765/")
    parser.add_argument("--site-root", type=Path, help="Serve this local website on an ephemeral loopback port")
    parser.add_argument("--wasm", action="store_true")
    parser.add_argument("--output", type=Path, default=Path("build/site-studio-browser"))
    args = parser.parse_args()

    url = args.url if args.url.endswith("/") else args.url + "/"
    errors: list[str] = []

    with ExitStack() as stack:
        if args.site_root:
            server = ThreadingHTTPServer(("127.0.0.1", 0), partial(SimpleHTTPRequestHandler, directory=args.site_root))
            stack.callback(server.server_close)
            Thread(target=server.serve_forever, daemon=True).start()
            stack.callback(server.shutdown)
            url = f"http://127.0.0.1:{server.server_port}/"
        p = stack.enter_context(sync_playwright())
        browser = p.chromium.launch()
        context = browser.new_context(viewport={"width": 1440, "height": 900})
        # Homepage navigation is part of this test. Its live download metadata is independent.
        context.route("https://api.github.com/repos/calvinhxx/Fluent-Qt/releases/latest",
                      lambda route: route.fulfill(json={"tag_name": "v1.0.0", "assets": []}))
        page = context.new_page()
        page.on("pageerror", lambda err: errors.append(f"pageerror: {err}"))
        page.on("console", lambda msg: errors.append(f"console.error: {msg.text} ({msg.location['url']})")
                if msg.type == "error" else None)

        if args.wasm:
            verify_loading_state(browser, url, args.output)
            run_wasm_checks(page, url, args.output)
            verify_wasm_picker_values(page, url, args.output)
            verify_layer_snapshot_and_keyboard(page, url, args.output)
            verify_batch_checkbox_exports(page, url, args.output, wasm=True)
        else:
            verify_compact_share(browser, url, args.output)
            verify_locale_startup(browser, url)
            verify_platform_shortcuts(browser, url)
            verify_cancelled_marquee(browser, url)
            verify_missing_wasm_fallback_banner(browser, url)
            run_schematic_checks(page, url, args.output)
            verify_batch_checkbox_exports(page, url, args.output)
            verify_batch_numeric_editor(page, url)

        verify_ai_controls(page, url, args.output, args.wasm)
        verify_brand_token_download(page, url, args.output, args.wasm)
        verify_layer_isolation(page, url, args.wasm)
        verify_layout_audit(page, url, args.output, args.wasm)
        verify_overlap_picking(page, url, args.output, args.wasm)
        verify_narrow_layer_actions(page, url, args.wasm)
        verify_heat_map_editor(page, url, args.output, args.wasm)
        verify_responsive_setting_card(page, url, args.wasm)
        browser.close()

    if errors:
        print("\n".join(errors), file=sys.stderr)
        return 1
    print(f"Studio browser verification passed ({'WASM' if args.wasm else 'schematic'})")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
