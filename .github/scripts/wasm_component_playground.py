"""Verify the real website editor with the shared, already-built WASM payload."""

import importlib.util
from pathlib import Path
import subprocess
import sys


PLAYGROUND_GROUPS = ("playground-1", "playground-2", "playground-3")
# Button, loading, layout and entry points cost about six typical editors
# in full Chromium runs. Count two extra units per route for setup and reset.
SHARED_EDITOR_WEIGHT = 60


def editor_weight(component):
    return 2 + len(component["properties"])


def playground_selection(components, group):
    """Balance editor work while preserving catalog order within every group."""
    if group == "all":
        return True, [item["component"] for item in components]
    index = PLAYGROUND_GROUPS.index(group)
    loads = [0] * len(PLAYGROUND_GROUPS)
    loads[0] = SHARED_EDITOR_WEIGHT
    routes = []
    for item in components:
        target = loads.index(min(loads))
        loads[target] += editor_weight(item)
        if target == index:
            routes.append(item["component"])
    return index == 0, routes


def run_component_playground_contract(browser, _base_url, artifact_dir, group="all"):
    project = Path(__file__).resolve().parents[2]
    # This renders documents only. Native captures and C++ compilation stay in
    # their existing jobs; the editor itself is tested against the real binary.
    subprocess.run([sys.executable, str(project / 'tools/site/generate_api_reference.py')],
                   cwd=project, check=True)
    path = project / 'tools/site/test_input_playgrounds_browser.py'
    spec = importlib.util.spec_from_file_location('input_playgrounds_browser', path)
    inputs = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(inputs)
    editor = inputs.load_browser_contract()
    shared_editor, routes = playground_selection(inputs.registered_components(), group)
    output = artifact_dir if group == "all" else artifact_dir / group
    with editor.website_server(artifact_dir.parent) as url:
        if shared_editor:
            editor.run(browser, url, output)
        results = inputs.run(browser, url, output / 'inputs', screenshots=True, routes=routes)
        if [result['route'] for result in results] != routes:
            raise AssertionError(f"{group} did not exercise its assigned playground routes")
