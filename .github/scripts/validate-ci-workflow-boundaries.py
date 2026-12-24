#!/usr/bin/env python3

"""Keep the top-level CI workflow free of C++ and PySide6 implementation."""

from __future__ import annotations

import json
import re
import sys
from textwrap import dedent
from pathlib import Path

from ci_action_policy import (
    PAGES_PIPELINE_ACTIONS,
    immutable_action_errors,
    normalize_action_references,
    required_action_errors,
)
from wasm_component_playground import PLAYGROUND_GROUPS


ROOT = Path(__file__).resolve().parents[2]
WORKFLOWS = ROOT / ".github" / "workflows"
# Includes the independent website module, its required publication/gate
# dependencies, and full validation for release pull requests.
MAX_ORCHESTRATOR_ACTIVE_LINES = 320
EMSDK_REPOSITORY_REVISION = "2514ec738de72cebbba7f4fdba0cf2fabcb779a5"
ACTION_TEMPLATE_PATHS = (
    ROOT / "tools/onboarding/starters/cpp-common/.github/workflows/ci.yml.in",
    ROOT / "tools/onboarding/starters/cpp-existing-qt/.github/workflows/ci.yml.in",
    ROOT / "tools/onboarding/starters/pyside6-common/.github/workflows/ci.yml.in",
    ROOT / "tools/onboarding/starters/pyside6-existing-qt/.github/workflows/ci.yml.in",
)
CANONICAL_WORKFLOW_LEVEL_ENTRY = re.compile(
    r"^(?P<name>[a-z][a-z0-9-]*):(?P<value>.*)$"
)
CANONICAL_JOB_ID_ENTRY = re.compile(
    r"^  (?P<name>[A-Za-z0-9_-]+):$"
)
CANONICAL_JOB_LEVEL_ENTRY = re.compile(
    r"^    (?P<name>[a-z][a-z0-9-]*):(?P<value>.*)$"
)
ALLOWED_WORKFLOW_LEVEL_KEYS = {
    "concurrency",
    "defaults",
    "env",
    "jobs",
    "name",
    "on",
    "permissions",
    "run-name",
}
ALLOWED_JOB_LEVEL_KEYS = {
    "env",
    "environment",
    "if",
    "name",
    "needs",
    "outputs",
    "permissions",
    "runs-on",
    "steps",
    "strategy",
    "timeout-minutes",
    "uses",
    "with",
    "continue-on-error",
}

EXPECTED_JOBS = {
    "ci.yml": {
        "plan",
        "cpp",
        "python",
        "wasm",
        "site",
        "pages",
        "contracts",
        "ci-gate",
        "release-ready",
    },
    "ci-cpp.yml": {"plan", "build", "integration"},
    "ci-wasm.yml": {"build", "browser", "pages-payload"},
    "ci-site.yml": {"build"},
    "ci-python.yml": {
        "plan",
        "pyside6_linux",
        "pyside6_spatial",
        "pyside6_windows",
        "pyside6_macos",
        "pyside6_release",
        "pyside6_release_bundle",
        "pyside6_platform_summary",
    },
    "python-release.yml": {
        "preflight",
        "prepare",
        "publish_testpypi",
        "verify_testpypi",
        "publish_pypi",
        "verify_pypi",
    },
    "desktop-release-candidate.yml": {"plan", "package", "windows_arm64_install", "linux_debs", "linux_rpms", "arch", "assemble"},
    "package-win10-compat-test.yml": {"plan", "package"},
    "release-candidate.yml": {"plan", "desktop", "python", "ready"},
    "release.yml": {
        "preflight",
        "desktop_candidate",
        "source-package",
        "python_candidate",
        "publish",
        "publish_python",
        "queue_vcpkg",
    },
    "vcpkg-registry.yml": {"resolve", "validate_vcpkg", "submit_vcpkg"},
    "pages.yml": {"authorize", "wasm", "site", "deploy"},
}
UNCONDITIONAL_JOBS = {
    "ci-python.yml": {"plan"},
    "ci-wasm.yml": {"build", "browser", "pages-payload"},
    "ci-site.yml": {"build"},
    "pages.yml": {"authorize"},
}
SOURCE_PACKAGE_CMAKE_ENTRIES = (
    "uilib/CMakeLists.txt",
    "plugin/CMakeLists.txt",
    "plugin/plugin_extension/CMakeLists.txt",
    "cmake/FluentQtPluginModules.cmake",
    "cmake/FluentQtInterfaceZoom.cmake",
    "cmake/FluentQtRuntime.cmake",
    "cmake/FluentQtWasmAccessibility.cmake",
    "cmake/wasm-accessibility/CMakeLists.txt",
    "tools/wasm/qt_accessibility_overlay.py",
    "cmake/FluentQtHelloWorldExamples.cmake",
    "cmake/FluentQtPluginExtensionExample.cmake",
    "cmake/FluentQtQmlBridgeExample.cmake",
    "examples/hello_world/CMakeLists.txt",
    "examples/plugin_extension/CMakeLists.txt",
    "examples/qml_bridge/CMakeLists.txt",
)


def read_workflow(name: str) -> str:
    return (WORKFLOWS / name).read_text(encoding="utf-8")


def job_section(contents: str, job_id: str) -> str:
    match = re.search(
        rf"^  {re.escape(job_id)}:\n(?P<body>.*?)(?=^  [A-Za-z0-9_-]+:\n|\Z)",
        contents,
        re.MULTILINE | re.DOTALL,
    )
    return match.group(0) if match else ""


def named_step_section(job: str, step_name: str) -> str:
    match = re.search(
        rf"^      - name: {re.escape(step_name)}\n"
        rf"(?P<body>.*?)(?=^      - name: |\Z)",
        job,
        re.MULTILINE | re.DOTALL,
    )
    return match.group(0) if match else ""


def workflow_step_headers(job: str) -> list[str]:
    """Return every top-level step entry, including unnamed run/uses steps."""
    return [
        line
        for line in uncommented_workflow_lines(job)
        if leading_space_count(line) == 6 and line.lstrip().startswith("- ")
    ]


def pages_deployment_boundary_errors(contents: str) -> list[str]:
    """Restrict privileged Pages deployment to full artifacts from main."""
    errors = immutable_action_errors("pages.yml", contents)
    contents = normalize_action_references(contents)
    workflow_header = contents.split("\njobs:\n", 1)[0]
    expected_workflow_header = [
        "name: Pages",
        "on:",
        "  workflow_call:",
        "  workflow_dispatch:",
        "permissions:",
        "  contents: read",
        "concurrency:",
        "  group: pages",
        "  cancel-in-progress: false",
    ]
    if uncommented_workflow_lines(workflow_header) != expected_workflow_header:
        errors.append(
            "pages.yml workflow header must exactly expose reusable/manual triggers, "
            "read-only defaults, and serialized deployment"
        )

    authorize = job_section(contents, "authorize")
    expected_authorize_job_levels = [
        "    name: Authorize Pages source",
        "    runs-on: ubuntu-latest",
        "    timeout-minutes: 5",
        "    steps:",
    ]
    if job_level_lines(authorize) != expected_authorize_job_levels:
        errors.append(
            "pages.yml authorize job must keep its exact unprivileged job shape"
        )
    authorization_step = named_step_section(
        authorize, "Require the main branch deployment source"
    )
    authorization_lines = uncommented_workflow_lines(authorization_step)
    expected_authorization = [
        "      - name: Require the main branch deployment source",
        "        env:",
        "          DEPLOY_EVENT_NAME: ${{ github.event_name }}",
        "          DEPLOY_REF: ${{ github.ref }}",
        "        shell: bash",
        "        run: |",
        "          set -euo pipefail",
        '          if [[ "$DEPLOY_REF" != "refs/heads/main" ]]; then',
        '            echo "::error::Pages deployment is restricted to refs/heads/main."',
        "            exit 1",
        "          fi",
        '          case "$DEPLOY_EVENT_NAME" in',
        "            push|workflow_dispatch) ;;",
        "            *)",
        '              echo "::error::Unsupported Pages deployment event: $DEPLOY_EVENT_NAME"',
        "              exit 1",
        "              ;;",
        "          esac",
    ]
    if authorization_lines != expected_authorization:
        errors.append(
            "pages.yml source authorization must exactly reject non-main refs and "
            "unsupported caller events"
        )

    wasm = job_section(contents, "wasm")
    expected_wasm_job = [
        "  wasm:",
        "    name: Build C++ Web Gallery",
        "    needs: authorize",
        "    if: ${{ github.event_name == 'workflow_dispatch' }}",
        "    permissions:",
        "      actions: read",
        "      contents: read",
        "    uses: ./.github/workflows/ci-wasm.yml",
        "    with:",
        "      mode: full",
    ]
    if uncommented_workflow_lines(wasm) != expected_wasm_job:
        errors.append(
            "pages.yml manual WASM recovery job must exactly depend on authorization "
            "and run only for workflow_dispatch"
        )

    site = job_section(contents, "site")
    expected_site_job = [
        "  site:",
        "    name: Build website and component documents",
        "    needs: authorize",
        "    if: ${{ github.event_name == 'workflow_dispatch' }}",
        "    uses: ./.github/workflows/ci-site.yml",
    ]
    if uncommented_workflow_lines(site) != expected_site_job:
        errors.append("pages.yml manual site recovery must require authorization")

    deploy = job_section(contents, "deploy")
    active_deploy = "\n".join(uncommented_workflow_lines(deploy)) + "\n"
    expected_deploy_job_levels = [
        "    name: Deploy GitHub Pages",
        "    needs: [authorize, wasm, site]",
        "    if: >-",
        "    permissions:",
        "    runs-on: ubuntu-latest",
        "    environment:",
        "    steps:",
    ]
    if job_level_lines(deploy) != expected_deploy_job_levels:
        errors.append(
            "pages.yml deploy job must keep its exact authorized job-level structure"
        )
    expected_deploy_steps = [
        "      - name: Checkout",
        "      - name: Configure Pages",
        "      - name: Download generated website",
        "      - name: Verify generated website provenance",
        "      - name: Download C++ Web Gallery",
        "      - name: Verify C++ Web Gallery provenance",
        "      - name: Assemble Pages site",
        "      - name: Upload static site and C++ Web Gallery",
        "      - name: Deploy",
    ]
    if workflow_step_headers(deploy) != expected_deploy_steps:
        errors.append(
            "pages.yml deploy steps must be the exact audited set in provenance order"
        )

    deploy_lines = uncommented_workflow_lines(deploy)
    expected_deploy_condition = [
        "    if: >-",
        "      ${{",
        "        always() &&",
        "        needs.authorize.result == 'success' &&",
        "        ((github.event_name == 'workflow_dispatch' && needs.wasm.result == 'success' && needs.site.result == 'success') ||",
        "         (github.event_name == 'push' && needs.wasm.result == 'skipped' && needs.site.result == 'skipped'))",
        "      }}",
    ]
    condition_lines: list[str] = []
    try:
        condition_start = deploy_lines.index("    if: >-")
    except ValueError:
        condition_start = -1
    if condition_start >= 0:
        condition_lines.append(deploy_lines[condition_start])
        for line in deploy_lines[condition_start + 1 :]:
            if leading_space_count(line) <= 4:
                break
            condition_lines.append(line)
    if condition_lines != expected_deploy_condition:
        errors.append(
            "pages.yml deployment condition must exactly require authorization and the "
            "approved push/manual WASM result"
        )

    permissions_match = re.search(
        r"^    permissions:\n(?P<body>(?:^      [^\n]+\n)*)",
        active_deploy,
        re.MULTILINE,
    )
    actual_deploy_permissions = (
        permissions_match.group(0).rstrip() if permissions_match else ""
    )
    expected_deploy_permissions = "\n".join(
        (
            "    permissions:",
            "      actions: read",
            "      contents: read",
            "      pages: write",
            "      id-token: write",
        )
    )
    if actual_deploy_permissions != expected_deploy_permissions:
        errors.append(
            "pages.yml deploy job must use the exact least-privilege permissions"
        )

    checkout_lines = uncommented_workflow_lines(
        named_step_section(deploy, "Checkout")
    )
    expected_checkout = [
        "      - name: Checkout",
        "        uses: actions/checkout@<commit>",
        "        with:",
        "          ref: ${{ github.sha }}",
        "          persist-credentials: false",
    ]
    if checkout_lines != expected_checkout:
        errors.append(
            "pages.yml deploy checkout must exactly use the current commit without "
            "persisted credentials"
        )

    download_lines = uncommented_workflow_lines(
        named_step_section(deploy, "Download C++ Web Gallery")
    )
    expected_download = [
        "      - name: Download C++ Web Gallery",
        "        uses: actions/download-artifact@<commit>",
        "        with:",
        "          name: fluentqt-wasm-pages",
        "          path: build/wasm-pages",
        "          github-token: ${{ github.token }}",
        "          run-id: ${{ github.run_id }}",
    ]
    if download_lines != expected_download:
        errors.append(
            "pages.yml artifact download must exactly use the current run and token"
        )

    site_download = named_step_section(deploy, "Download generated website")
    expected_site_download = [
        "      - name: Download generated website",
        "        uses: actions/download-artifact@<commit>",
        "        with:",
        "          name: fluentqt-site-pages",
        "          path: build/site-pages",
        "          github-token: ${{ github.token }}",
        "          run-id: ${{ github.run_id }}",
    ]
    if uncommented_workflow_lines(site_download) != expected_site_download:
        errors.append("pages.yml site artifact download must exactly use the current run and token")
    expected_site_verification = [
        "      - name: Verify generated website provenance",
        "        env:",
        "          EXPECTED_COMMIT: ${{ github.sha }}",
        '        run: python3 tools/site/build_site.py --verify build/site-pages --commit "$EXPECTED_COMMIT"',
    ]
    if uncommented_workflow_lines(named_step_section(deploy, "Verify generated website provenance")) != expected_site_verification:
        errors.append("pages.yml must verify generated website integrity and source commit")

    configure_lines = uncommented_workflow_lines(
        named_step_section(deploy, "Configure Pages")
    )
    expected_configure = [
        "      - name: Configure Pages",
        "        uses: actions/configure-pages@<commit>",
    ]
    if configure_lines != expected_configure:
        errors.append("pages.yml Configure Pages step must remain exact")

    deploy_step_lines = uncommented_workflow_lines(
        named_step_section(deploy, "Deploy")
    )
    expected_deploy_step = [
        "      - name: Deploy",
        "        id: deployment",
        "        uses: actions/deploy-pages@<commit>",
    ]
    if deploy_step_lines != expected_deploy_step:
        errors.append(
            "pages.yml final Deploy step must exactly invoke the audited action"
        )

    provenance_step = named_step_section(
        deploy, "Verify C++ Web Gallery provenance"
    )
    provenance_lines = uncommented_workflow_lines(provenance_step)
    expected_provenance = [
        "      - name: Verify C++ Web Gallery provenance",
        "        env:",
        "          EXPECTED_COMMIT: ${{ github.sha }}",
        "        shell: bash",
        "        run: |",
        "          set -euo pipefail",
        '          metadata="build/wasm-pages/build-info.json"',
        '          actual_commit="$(jq -er \'.commit\' "$metadata")"',
        '          validation_mode="$(jq -er \'.validation_mode\' "$metadata")"',
        '          if [[ "$actual_commit" != "$EXPECTED_COMMIT" ]]; then',
        '            echo "::error::WASM artifact commit $actual_commit does not match $EXPECTED_COMMIT."',
        "            exit 1",
        "          fi",
        '          if [[ "$validation_mode" != "full" ]]; then',
        '            echo "::error::Pages requires a full WASM validation artifact."',
        "            exit 1",
        "          fi",
    ]
    if provenance_lines != expected_provenance:
        errors.append(
            "pages.yml must exactly verify the downloaded WASM artifact commit and "
            "full-validation provenance before upload"
        )

    assemble_lines = uncommented_workflow_lines(
        named_step_section(deploy, "Assemble Pages site")
    )
    expected_assemble = [
        "      - name: Assemble Pages site",
        "        shell: bash",
        "        run: |",
        "          mkdir -p build/pages/gallery",
        "          cp -R build/site-pages/. build/pages/",
        "          cp -R build/wasm-pages/. build/pages/gallery/",
        "          test -f build/pages/index.html",
        "          test -f build/pages/zh-CN/index.html",
        "          test -f build/pages/zh-TW/index.html",
        "          test -f build/pages/ja/index.html",
        "          test -f build/pages/ko/index.html",
        "          test -f build/pages/de/index.html",
        "          test -f build/pages/ru/index.html",
        "          test -f build/pages/es/index.html",
        "          test -f build/pages/fr/index.html",
        "          test -f build/pages/api/index.html",
        "          test -f build/pages/api/catalog.json",
        "          test -f build/pages/sitemap.xml",
        "          test -f build/pages/gallery/index.html",
        "          test -f build/pages/gallery/build-info.json",
    ]
    if assemble_lines != expected_assemble:
        errors.append("pages.yml site assembly step must remain exact")

    upload_lines = uncommented_workflow_lines(
        named_step_section(deploy, "Upload static site and C++ Web Gallery")
    )
    expected_upload = [
        "      - name: Upload static site and C++ Web Gallery",
        "        uses: actions/upload-pages-artifact@<commit>",
        "        with:",
        "          path: build/pages",
    ]
    if upload_lines != expected_upload:
        errors.append("pages.yml artifact upload step must remain exact")
    return errors


def wasm_supply_chain_errors(contents: str) -> list[str]:
    """Keep Emscripten installation on the audited emsdk repository revision."""
    errors = immutable_action_errors("ci-wasm.yml", contents)
    contents = normalize_action_references(contents)
    build = job_section(contents, "build")
    browser = job_section(contents, "browser")
    publish = job_section(contents, "pages-payload")
    active_build = "\n".join(uncommented_workflow_lines(build)) + "\n"
    build_env_match = re.search(
        r"^    env:\n(?P<body>(?:^      [^\n]+\n)*)",
        active_build,
        re.MULTILINE,
    )
    actual_build_env = build_env_match.group(0).rstrip() if build_env_match else ""
    expected_build_env = "\n".join(
        (
            "    env:",
            "      QT_VERSION: 6.9.3",
            "      EMSCRIPTEN_VERSION: 3.1.70",
            f"      EMSDK_REPOSITORY_REVISION: {EMSDK_REPOSITORY_REVISION}",
        )
    )
    if actual_build_env != expected_build_env:
        errors.append("ci-wasm.yml must use the exact audited Qt and emsdk versions")
    expected_step_headers = [
        "      - name: Checkout",
        "      - name: Configure runner paths",
        "      - name: Validate browser tier",
        "      - name: Set up Python",
        "      - name: Validate browser checks",
        "      - name: Install Qt installer",
        "      - name: Cache Qt WebAssembly and host kits",
        "      - name: Install Qt WebAssembly and host kits",
        "      - name: Verify Qt kits",
        "      - name: Cache Emscripten SDK",
        "      - name: Install and activate Emscripten",
        "      - name: Cache Emscripten system libraries",
        "      - name: Cache pinned Qt accessibility sources",
        "      - name: Fetch and verify pinned Qt accessibility sources",
        "      - name: Fingerprint WebAssembly build inputs",
        "      - name: Restore exact WebAssembly build",
        "      - name: Verify restored WebAssembly build",
        "      - name: Prepare WebAssembly compiler cache",
        "      - name: Restore WebAssembly compiler cache",
        "      - name: Configure and build WebAssembly targets",
        "      - name: Install WebAssembly development SDK",
        "      - name: Verify installed FluentQt WebAssembly consumer",
        "      - name: Package reusable WebAssembly build",
        "      - name: Save trusted WebAssembly build",
        "      - name: Save WebAssembly compiler cache",
        "      - name: Stage browser payload",
        "      - name: Upload browser input",
    ]
    if workflow_step_headers(build) != expected_step_headers:
        errors.append(
            "ci-wasm.yml build steps must be the exact audited set and order"
        )
    for job, step_names in (
        (browser, ("Checkout", "Download browser input", "Verify browser input", "Set up Python",
                   "Install browser test dependencies", "Cache Chromium", "Install Chromium runtime", "Run browser smoke",
                   "Verify Studio with the built WebAssembly Gallery", "Check wide viewport", "Upload browser smoke diagnostics", "Run Spatial software fallback smoke",
                   "Upload Spatial fallback evidence")),
        (publish, ("Download tested browser input", "Upload WebAssembly Pages payload")),
    ):
        if workflow_step_headers(job) != [f"      - name: {name}" for name in step_names]:
            errors.append("ci-wasm.yml browser and publication steps must preserve the audited order")
    if ("    needs: build" not in job_level_lines(browser)
            or "    needs: [build, browser]" not in job_level_lines(publish)):
        errors.append("ci-wasm.yml must publish only after the build and every browser group pass")
    full_groups = json.dumps(["gallery", "interaction", *PLAYGROUND_GROUPS], separators=(",", ":"))
    matrix = """        group: ${{ fromJSON(inputs.mode == 'full' && '%s' || '["gallery"]') }}""" % full_groups
    if matrix not in uncommented_workflow_lines(browser):
        errors.append("ci-wasm.yml full mode must run every browser group and fast mode only Gallery")
    runtime_matrix = """        runtime: ${{ fromJSON(inputs.compare_chromium && '["host","image"]' || '["host"]') }}"""
    active_browser = "\n".join(uncommented_workflow_lines(browser)) + "\n"
    container = re.search(r"^    container:\n((?:^      .+\n)*)", active_browser, re.MULTILINE)
    pinned_image = r"mcr\.microsoft\.com/playwright/python@sha256:[0-9a-f]{64}"
    expected_container = (
        r"      image: \$\{\{ matrix\.runtime == 'image' && '" + pinned_image + r"' \|\| '' \}\}\n"
        r"      options: --init --shm-size=1g\n"
    )
    if (runtime_matrix not in active_browser.splitlines() or not container
            or not re.fullmatch(expected_container, container[1])):
        errors.append("ci-wasm.yml must compare a pinned Chromium image only on request alongside the hosted baseline")
    for job, step, path in ((browser, "Download browser input", "build/wasm/app"),
                            (publish, "Download tested browser input", "build/wasm-pages")):
        if uncommented_workflow_lines(named_step_section(job, step))[1:] != [
            "        uses: actions/download-artifact@<commit>",
            "        with:",
            "          name: fluentqt-wasm-input-${{ needs.build.outputs.payload_attempt }}",
            f"          path: {path}",
            "          github-token: ${{ github.token }}",
            "          run-id: ${{ github.run_id }}",
        ]:
            errors.append("ci-wasm.yml must use the same build attempt's browser input from this run")
    for job, step, name, overwrite in (
        (build, "Upload browser input", "fluentqt-wasm-input-${{ github.run_attempt }}", False),
        (publish, "Upload WebAssembly Pages payload", "fluentqt-wasm-pages", True),
    ):
        expected = ["        uses: actions/upload-artifact@<commit>", "        with:",
                    f"          name: {name}", "          path: build/wasm-pages"]
        if overwrite:
            expected.append("          overwrite: true")
        expected.extend(["          if-no-files-found: error", "          retention-days: 7"])
        if uncommented_workflow_lines(named_step_section(job, step))[1:] != expected:
            errors.append("ci-wasm.yml must keep its untested input separate from the tested Pages artifact")
    revision_mapping = f"EMSDK_REPOSITORY_REVISION: {EMSDK_REPOSITORY_REVISION}"
    if revision_mapping not in active_build:
        errors.append(
            f"ci-wasm.yml must map emsdk revision {EMSDK_REPOSITORY_REVISION}"
        )

    install_step = named_step_section(build, "Install and activate Emscripten")
    expected_install_step = [
        "      - name: Install and activate Emscripten",
        "        shell: bash",
        "        run: |",
        "          set -euo pipefail",
        '          if [[ ! -d "$EMSDK_ROOT/.git" ]]; then',
        '            mkdir -p "$EMSDK_ROOT"',
        '            git -C "$EMSDK_ROOT" init',
        '            git -C "$EMSDK_ROOT" remote add origin \\',
        "              https://github.com/emscripten-core/emsdk.git",
        "          fi",
        '          remote_url="$(git -C "$EMSDK_ROOT" remote get-url origin)"',
        '          if [[ "$remote_url" != "https://github.com/emscripten-core/emsdk.git" ]]; then',
        '            echo "::error::Unexpected emsdk origin: $remote_url"',
        "            exit 1",
        "          fi",
        '          git -C "$EMSDK_ROOT" fetch --depth 1 origin \\',
        '            "refs/tags/$EMSCRIPTEN_VERSION"',
        '          fetched_revision="$(git -C "$EMSDK_ROOT" rev-parse FETCH_HEAD)"',
        '          if [[ "$fetched_revision" != "$EMSDK_REPOSITORY_REVISION" ]]; then',
        '            echo "::error::Emscripten tag resolved to unexpected revision: $fetched_revision"',
        "            exit 1",
        "          fi",
        '          git -C "$EMSDK_ROOT" checkout --detach "$EMSDK_REPOSITORY_REVISION"',
        '          if [[ ! -x "$EMSDK_ROOT/upstream/emscripten/emcc" ]]; then',
        '            "$EMSDK_ROOT/emsdk" install "$EMSCRIPTEN_VERSION"',
        "          fi",
        '          "$EMSDK_ROOT/emsdk" activate "$EMSCRIPTEN_VERSION"',
    ]
    if uncommented_workflow_lines(install_step) != expected_install_step:
        errors.append(
            "ci-wasm.yml must exactly install and activate the audited emsdk revision"
        )

    source_paths = named_step_section(build, "Configure runner paths")
    source_cache_env = '          echo "FLUENT_QT_WASM_SOURCE_CACHE=$RUNNER_TEMP/fluentqt-qt-source-cache" >> "$GITHUB_ENV"'
    if uncommented_workflow_lines(source_paths).count(source_cache_env) != 1:
        errors.append("ci-wasm.yml must share its pinned Qt source cache with build and installed consumer")

    source_cache = named_step_section(build, "Cache pinned Qt accessibility sources")
    expected_source_cache = [
        "      - name: Cache pinned Qt accessibility sources",
        "        uses: actions/cache@<commit>",
        "        with:",
        "          path: ${{ env.FLUENT_QT_WASM_SOURCE_CACHE }}",
        "          key: fluentqt-qt-wasm-source-6.9.3-be09b211-${{ hashFiles('src/compatibility/private/wasm/qt-6.9.3/manifest.json') }}",
    ]
    if uncommented_workflow_lines(source_cache) != expected_source_cache:
        errors.append("ci-wasm.yml must key the pinned Qt source cache by version, revision and manifest")

    source_fetch = named_step_section(build, "Fetch and verify pinned Qt accessibility sources")
    expected_source_fetch = [
        "      - name: Fetch and verify pinned Qt accessibility sources",
        "        shell: bash",
        "        run: |",
        "          python tools/wasm/test_qt_accessibility_overlay.py",
        '          python tools/wasm/qt_accessibility_overlay.py fetch --cache "$FLUENT_QT_WASM_SOURCE_CACHE"',
    ]
    if uncommented_workflow_lines(source_fetch) != expected_source_fetch:
        errors.append("ci-wasm.yml must explicitly verify and fetch pinned Qt sources before offline configure")

    cache_steps = {
        "Prepare WebAssembly compiler cache": '''
            id: wasm-objects
            if: ${{ steps.wasm-reuse.outputs.usable != 'true' && inputs.object_cache != 'disabled' }}
            shell: bash
            run: |
              if ! command -v ccache >/dev/null && ! sudo apt-get install -y --no-install-recommends ccache; then
                echo "::warning::ccache unavailable. Continuing with a clean build."
                exit 0
              fi
              export CCACHE_DIR="$RUNNER_TEMP/wasm-ccache"
              if ! mkdir -p "$CCACHE_DIR" || ! ccache --zero-stats; then
                echo "::warning::Could not initialize ccache. Continuing with a clean build."
                exit 0
              fi
              prefix="fluentqt-wasm-objects-v2-$ImageOS-$RUNNER_ARCH-qt$QT_VERSION-$EMSDK_REPOSITORY_REVISION-"
              echo "prefix=$prefix" >> "$GITHUB_OUTPUT"
              echo "key=$prefix$(date -u +%G-W%V)" >> "$GITHUB_OUTPUT"
              echo "enabled=true" >> "$GITHUB_OUTPUT"
        ''',
        "Restore WebAssembly compiler cache": '''
            id: restore-objects
            if: ${{ steps.wasm-objects.outputs.enabled == 'true' }}
            continue-on-error: true
            uses: actions/cache/restore@<commit>
            with:
              path: ${{ runner.temp }}/wasm-ccache
              key: ${{ steps.wasm-objects.outputs.key }}
              restore-keys: ${{ steps.wasm-objects.outputs.prefix }}
        ''',
        "Save WebAssembly compiler cache": '''
            if: ${{ steps.wasm-objects.outputs.enabled == 'true' && steps.restore-objects.outputs.cache-hit != 'true' && (github.ref == 'refs/heads/main' || (github.event_name == 'workflow_dispatch' && github.ref_type == 'branch')) && github.event_name != 'pull_request' }}
            continue-on-error: true
            uses: actions/cache/save@<commit>
            with:
              path: ${{ runner.temp }}/wasm-ccache
              key: ${{ steps.wasm-objects.outputs.key }}
        ''',
        "Validate browser checks": '''
            run: |
              python .github/scripts/test_wasm_build_cache.py
              python .github/scripts/test_wasm_browser_smoke.py
              python .github/scripts/test_wasm_spatial_smoke.py
        ''',
        "Fingerprint WebAssembly build inputs": '''
            id: wasm-inputs
            shell: bash
            run: |
              set -euo pipefail
              digest="$(python .github/scripts/wasm_build_cache.py fingerprint)"
              echo "digest=$digest" >> "$GITHUB_OUTPUT"
        ''',
        "Restore exact WebAssembly build": '''
            id: wasm-cache
            continue-on-error: true
            uses: actions/cache/restore@<commit>
            with:
              path: build/wasm-reusable
              key: fluentqt-wasm-build-v1-${{ steps.wasm-inputs.outputs.digest }}-${{ vars.FLUENTQT_WASM_CACHE_EPOCH || '0' }}
        ''',
        "Verify restored WebAssembly build": '''
            id: wasm-reuse
            shell: bash
            run: |
              usable=false
              if [[ "${{ steps.wasm-cache.outputs.cache-hit }}" == "true" ]] &&
                 python .github/scripts/wasm_build_cache.py verify; then
                usable=true
              else
                if [[ "${{ steps.wasm-cache.outputs.cache-hit }}" == "true" ]]; then
                  echo "::warning::Invalid exact WASM cache. Rotate FLUENTQT_WASM_CACHE_EPOCH if this persists."
                fi
                echo "::notice::No valid exact-input build cache; compiling from source."
              fi
              echo "usable=$usable" >> "$GITHUB_OUTPUT"
        ''',
        "Install WebAssembly development SDK": r'''
            if: ${{ steps.wasm-reuse.outputs.usable != 'true' }}
            shell: bash
            run: |
              cmake --install build/wasm \
                --prefix "$RUNNER_TEMP/fluentqt-wasm-install" \
                --component Development
        ''',
        "Package reusable WebAssembly build": r'''
            if: ${{ steps.wasm-reuse.outputs.usable != 'true' }}
            shell: bash
            run: |
              python .github/scripts/wasm_build_cache.py pack \
                --sdk "$RUNNER_TEMP/fluentqt-wasm-install" \
                --mode "${{ inputs.mode }}" --commit "$GITHUB_SHA"
        ''',
        "Save trusted WebAssembly build": '''
            if: ${{ success() && github.ref == 'refs/heads/main' && (github.event_name == 'push' || github.event_name == 'schedule' || github.event_name == 'workflow_dispatch') && steps.wasm-cache.outputs.cache-hit != 'true' }}
            continue-on-error: true
            uses: actions/cache/save@<commit>
            with:
              path: build/wasm-reusable
              key: fluentqt-wasm-build-v1-${{ steps.wasm-inputs.outputs.digest }}-${{ vars.FLUENTQT_WASM_CACHE_EPOCH || '0' }}
        ''',
        "Stage browser payload": r'''
            shell: bash
            run: |
              python .github/scripts/wasm_build_cache.py stage \
                --mode "${{ inputs.mode }}" --commit "$GITHUB_SHA"
        ''',
    }
    for name, body in cache_steps.items():
        expected = [f"      - name: {name}"] + ["        " + line for line in dedent(body).strip().splitlines()]
        if uncommented_workflow_lines(named_step_section(build, name)) != expected:
            errors.append(f"ci-wasm.yml exact-input build cache contract changed: {name}")

    configure_step = named_step_section(
        build, "Configure and build WebAssembly targets"
    )
    expected_configure_step = [
        "      - name: Configure and build WebAssembly targets",
        "        if: ${{ steps.wasm-reuse.outputs.usable != 'true' }}",
        "        shell: bash",
        "        run: |",
        '          source "$EMSDK_ROOT/emsdk_env.sh"',
        '          em++ --version',
        '          if [[ "${{ steps.wasm-objects.outputs.enabled }}" == "true" ]]; then',
        '            export EM_COMPILER_WRAPPER=ccache CCACHE_DIR="$RUNNER_TEMP/wasm-ccache"',
        '            export CCACHE_MAXSIZE=512M CCACHE_COMPILERCHECK=content',
        '            ccache --zero-stats',
        '          fi',
        '          cmake --preset wasm',
        '          cmake --build --preset wasm --parallel 4',
        '          if [[ -n "${EM_COMPILER_WRAPPER:-}" ]]; then',
        '            ccache --show-stats',
        '          fi',
    ]
    if uncommented_workflow_lines(configure_step) != expected_configure_step:
        errors.append(
            "ci-wasm.yml configure/build step must exactly consume the audited emsdk root"
        )

    consumer_step = named_step_section(
        build, "Verify installed FluentQt WebAssembly consumer"
    )
    expected_consumer_step = [
        "      - name: Verify installed FluentQt WebAssembly consumer",
        "        shell: bash",
        "        run: |",
        '          source "$EMSDK_ROOT/emsdk_env.sh"',
        '          install_prefix="$RUNNER_TEMP/fluentqt-wasm-install"',
        '          if [[ "${{ steps.wasm-reuse.outputs.usable }}" == "true" ]]; then',
        '            install_prefix="$GITHUB_WORKSPACE/build/wasm-reusable/sdk"',
        "          fi",
        '          "$QT_WASM_ROOT/bin/qt-cmake" ' + "\\",
        "            -S examples/hello_world \\",
        "            -B build/wasm-installed-consumer \\",
        "            -G Ninja \\",
        '            -DQT_HOST_PATH="$QT_HOST_ROOT" ' + "\\",
        '            -DFluentQt_DIR="$install_prefix/lib/cmake/FluentQt"',
        "          cmake --build build/wasm-installed-consumer --parallel 4",
        "          test -f build/wasm-installed-consumer/fluentqt_hello_world.wasm",
    ]
    if uncommented_workflow_lines(consumer_step) != expected_consumer_step:
        errors.append(
            "ci-wasm.yml installed-consumer step must exactly consume the audited SDK"
        )

    browser_evidence = named_step_section(browser, "Upload browser smoke diagnostics")
    expected_browser_evidence = [
        "      - name: Upload browser smoke diagnostics",
        "        if: ${{ always() }}",
        "        uses: actions/upload-artifact@<commit>",
        "        with:",
        "          name: fluentqt-wasm-browser-diagnostics-${{ matrix.group }}-${{ github.run_attempt }}${{ matrix.runtime == 'image' && '-image' || '' }}",
        "          path: |",
        "            build/wasm/command-palette-validation",
        "            build/wasm/command-menu-validation",
        "            build/wasm/form-validation",
        "            build/wasm/data-grid-validation",
        "            build/wasm/list-detail-validation",
        "            build/wasm/auto-suggest-validation",
        "            build/wasm/gallery-search-validation",
        "            build/wasm/tag-input-validation",
        "            build/wasm/tree-select-validation",
        "            build/wasm/chart-workbench-validation",
        "            build/wasm/diagnostics-validation",
        "            build/wasm/component-playground-validation",
        "          if-no-files-found: ignore",
        "          retention-days: 7",
    ]
    if uncommented_workflow_lines(browser_evidence) != expected_browser_evidence:
        errors.append("ci-wasm.yml must retain bounded browser failure diagnostics")

    fallback_step = named_step_section(browser, "Run Spatial software fallback smoke")
    expected_fallback_step = [
        "      - name: Run Spatial software fallback smoke",
        "        if: ${{ matrix.group == 'gallery' }}",
        "        shell: bash",
        "        run: |",
        "          python .github/scripts/run-wasm-spatial-smoke.py \\",
        "            --root build/wasm \\",
        "            --software-gl \\",
        "            --device-scale-factor 2 \\",
        "            --output build/spatial-validation/ci-software-fallback",
    ]
    if uncommented_workflow_lines(fallback_step) != expected_fallback_step:
        errors.append(
            "ci-wasm.yml must run the fail-closed Spatial software fallback contract"
        )
    evidence_step = named_step_section(browser, "Upload Spatial fallback evidence")
    expected_evidence_step = [
        "      - name: Upload Spatial fallback evidence",
        "        if: ${{ always() && matrix.group == 'gallery' }}",
        "        uses: actions/upload-artifact@<commit>",
        "        with:",
        "          name: fluentqt-wasm-spatial-software-fallback${{ matrix.runtime == 'image' && '-image' || '' }}",
        "          path: build/spatial-validation/ci-software-fallback",
        "          overwrite: true",
        "          if-no-files-found: ignore",
        "          retention-days: 7",
    ]
    if uncommented_workflow_lines(evidence_step) != expected_evidence_step:
        errors.append("ci-wasm.yml must retain Spatial fallback failure evidence")

    active_install = "\n".join(uncommented_workflow_lines(install_step))
    active_without_install = active_build.replace(active_install, "", 1)
    if 'git -C "$EMSDK_ROOT"' in active_without_install:
        errors.append(
            "ci-wasm.yml must not mutate the emsdk checkout outside its audited install step"
        )

    emsdk_sources = [
        line.strip()
        for line in uncommented_workflow_lines(build)
        if "emsdk_env.sh" in line
    ]
    if emsdk_sources != [
        'source "$EMSDK_ROOT/emsdk_env.sh"',
        'source "$EMSDK_ROOT/emsdk_env.sh"',
    ]:
        errors.append(
            "ci-wasm.yml must source only the audited emsdk environment"
        )

    cache_step = named_step_section(build, "Cache Emscripten SDK")
    expected_cache_step = [
        "      - name: Cache Emscripten SDK",
        "        uses: actions/cache@<commit>",
        "        with:",
        "          path: ${{ runner.temp }}/emsdk",
        "          key: fluentqt-emsdk-${{ runner.os }}-${{ runner.arch }}-3.1.70-2514ec738de72cebbba7f4fdba0cf2fabcb779a5",
    ]
    if uncommented_workflow_lines(cache_step) != expected_cache_step:
        errors.append(
            "ci-wasm.yml must exactly cache emsdk by the audited repository revision"
        )

    system_cache_step = named_step_section(
        build, "Cache Emscripten system libraries"
    )
    expected_system_cache_step = [
        "      - name: Cache Emscripten system libraries",
        "        uses: actions/cache@<commit>",
        "        with:",
        "          path: ${{ runner.temp }}/emscripten-cache",
        "          key: fluentqt-em-cache-${{ runner.os }}-${{ runner.arch }}-3.1.70-2514ec738de72cebbba7f4fdba0cf2fabcb779a5",
    ]
    if uncommented_workflow_lines(system_cache_step) != expected_system_cache_step:
        errors.append(
            "ci-wasm.yml must exactly cache Emscripten system libraries by the "
            "audited repository revision"
        )
    return errors


def release_input_boundary_errors(contents: str) -> list[str]:
    """Keep manual release inputs out of generated shell source."""
    errors: list[str] = []
    step = named_step_section(job_section(contents, "preflight"), "Resolve release tag")
    if not step:
        return ["release.yml is missing the Resolve release tag step"]
    marker = "        run: |\n"
    if marker not in step:
        return ["release.yml Resolve release tag must use a block run script"]
    step_config, run_script = step.split(marker, 1)
    for required in (
        "RELEASE_EVENT_NAME: ${{ github.event_name }}",
        "RELEASE_TAG_INPUT: ${{ inputs.tag }}",
        "RELEASE_DRAFT_INPUT: ${{ inputs.draft }}",
        "RELEASE_REQUIRE_CI_INPUT: ${{ inputs.require_ci }}",
        "RELEASE_PACKAGE_SET_INPUT: ${{ inputs.package_set }}",
        "RELEASE_PUBLISH_INPUT: ${{ inputs.publish }}",
    ):
        if required not in step_config:
            errors.append(
                f"release.yml Resolve release tag must map input through env: {required}"
            )
    if re.search(r"\$\{\{\s*(?:inputs|github\.event\.inputs)\.", run_script):
        errors.append(
            "release.yml Resolve release tag must not interpolate workflow inputs "
            "directly into its shell script"
        )
    if "${{ github.event_name }}" in run_script:
        errors.append(
            "release.yml Resolve release tag must read the event name from env"
        )
    return errors


def uncommented_workflow_lines(contents: str) -> list[str]:
    """Return non-empty YAML/shell lines while preserving indentation."""
    lines: list[str] = []
    for raw_line in contents.splitlines():
        output: list[str] = []
        quote = ""
        index = 0
        while index < len(raw_line):
            character = raw_line[index]
            if quote:
                output.append(character)
                if quote == '"' and character == "`" and index + 1 < len(raw_line):
                    index += 1
                    output.append(raw_line[index])
                elif character == quote:
                    if quote == "'" and index + 1 < len(raw_line) and raw_line[index + 1] == "'":
                        index += 1
                        output.append(raw_line[index])
                    else:
                        quote = ""
                index += 1
                continue
            if character == "#":
                break
            if character in {'"', "'"}:
                quote = character
            output.append(character)
            index += 1
        active = "".join(output).rstrip()
        if active.strip():
            lines.append(active)
    return lines


def leading_space_count(line: str) -> int:
    return len(line) - len(line.lstrip(" "))


def workflow_job_map_errors(
    name: str,
    contents: str,
    expected_jobs: set[str],
) -> list[str]:
    """Require one canonical workflow root and one canonical key per job."""
    active = uncommented_workflow_lines(contents)
    errors: list[str] = []
    root_keys: list[str] = []
    for line in active:
        if leading_space_count(line) != 0:
            continue
        match = CANONICAL_WORKFLOW_LEVEL_ENTRY.fullmatch(line)
        if not match or match.group("name") not in ALLOWED_WORKFLOW_LEVEL_KEYS:
            errors.append(
                f"{name} must use an allowed plain workflow-level key: {line}"
            )
            continue
        root_keys.append(match.group("name"))

    for key in sorted(set(root_keys)):
        if root_keys.count(key) > 1:
            errors.append(f"{name} must not repeat workflow-level key: {key}")
    if root_keys.count("jobs") != 1 or "jobs:" not in active:
        errors.append(f"{name} must contain exactly one plain top-level jobs: mapping")
        return errors

    jobs_index = active.index("jobs:")
    job_map: list[str] = []
    for line in active[jobs_index + 1 :]:
        if leading_space_count(line) == 0:
            break
        job_map.append(line)
    if not job_map:
        errors.append(f"{name} jobs mapping must not be empty")
        return errors
    if min(leading_space_count(line) for line in job_map) != 2:
        errors.append(f"{name} job ids must use exactly two spaces of indentation")
        return errors

    job_ids: list[str] = []
    for line in job_map:
        if leading_space_count(line) != 2:
            continue
        match = CANONICAL_JOB_ID_ENTRY.fullmatch(line)
        if not match:
            errors.append(f"{name} must use a plain canonical job id: {line.strip()}")
            continue
        job_ids.append(match.group("name"))

    for job_id in sorted(set(job_ids)):
        if job_ids.count(job_id) > 1:
            errors.append(f"{name} must not repeat job id: {job_id}")
    actual_jobs = set(job_ids)
    if actual_jobs != expected_jobs or len(job_ids) != len(expected_jobs):
        errors.append(
            f"{name} jobs must be {sorted(expected_jobs)}, got {sorted(job_ids)}"
        )
    return errors


def job_level_lines(job: str) -> list[str]:
    return [
        line
        for line in uncommented_workflow_lines(job)
        if leading_space_count(line) == 4
    ]


def canonical_job_level_errors(job: str, context: str) -> list[str]:
    errors: list[str] = []
    active = uncommented_workflow_lines(job)
    body = active[1:]
    if body and min(leading_space_count(line) for line in body) != 4:
        errors.append(
            f"{context} job-level keys must use exactly four spaces of indentation"
        )
        return errors
    seen: set[str] = set()
    allowed = ALLOWED_JOB_LEVEL_KEYS | ({"container"} if context == "ci-wasm.yml browser" else set())
    if context == "vcpkg-registry.yml submit_vcpkg":
        allowed = allowed | {"concurrency"}
    for line in job_level_lines(job):
        match = CANONICAL_JOB_LEVEL_ENTRY.fullmatch(line)
        if not match or match.group("name") not in allowed:
            errors.append(
                f"{context} job must use an allowed plain job-level key: {line.strip()}"
            )
            continue
        name = match.group("name")
        if name in seen:
            errors.append(f"{context} job must not repeat job-level key: {name}")
        seen.add(name)
    return errors


def job_level_controls(job: str) -> list[str]:
    controls: list[str] = []
    for line in job_level_lines(job):
        match = CANONICAL_JOB_LEVEL_ENTRY.fullmatch(line)
        if not match or match.group("name") not in {"if", "continue-on-error"}:
            continue
        value = match.group("value").strip()
        controls.append(
            f"{match.group('name')}: {value}" if value else f"{match.group('name')}:"
        )
    return controls


def validate_bounded_matrix_build(name: str, job: str) -> list[str]:
    """Keep matrix builds from falling back to an unbounded native parallel level."""
    errors = []
    step = named_step_section(job, "Build")
    if not step:
        return [f"{name} matrix build must have a Build step with memory-bounded jobs"]
    active = "\n".join(uncommented_workflow_lines(step))
    # Makefile generators turn a bare --parallel into `make -j`, which starts
    # as many ready compilation tasks as the dependency graph permits.
    if '+= "--parallel"' in active or re.search(r"^\s*cmake @buildArgs\s*$", active, re.MULTILINE):
        errors.append(f"{name} must not build with an unbounded native parallel level")
    for required in (
        '$jobs = "${{ matrix.build_parallel }}"',
        'if (-not $jobs) { $jobs = "auto" }',
        "tools/dev/fluent_qt_build.py --jobs $jobs",
        'if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }',
    ):
        if required not in active:
            errors.append(f"{name} matrix build must use memory-bounded jobs: {required}")
    return errors


def validate_cpp_execution_contract(cpp: str) -> list[str]:
    raw_build = job_section(cpp, "build")
    active_cpp = "\n".join(uncommented_workflow_lines(cpp)) + "\n"
    build = job_section(active_cpp, "build")
    errors = canonical_job_level_errors(build, "ci-cpp.yml build")
    if "<#" in raw_build or "#>" in raw_build:
        errors.append(
            "ci-cpp.yml build job must not use PowerShell block comments"
        )
    test_step = named_step_section(build, "Test")
    if not test_step:
        return [*errors, "ci-cpp.yml build job must contain the matrix Test step"]
    forbidden_job_keys = job_level_controls(build)
    if forbidden_job_keys:
        errors.append(
            "ci-cpp.yml build job must not be disabled or made fail-open: "
            + ", ".join(forbidden_job_keys)
        )

    step_lines = uncommented_workflow_lines(test_step)
    expected_prelude = [
        "      - name: Test",
        "        if: ${{ matrix.build == true && matrix.test == true }}",
        "        shell: pwsh",
        "        env:",
        "          QT_QPA_PLATFORM: ${{ matrix.qt_qpa_platform || 'offscreen' }}",
        "          SKIP_VISUAL_TEST: 1",
        "          FLUENT_QT_SPATIAL_EVIDENCE: ${{ github.workspace }}/build/${{ matrix.preset }}/Testing/SpatialEvidence",
        "          ASAN_OPTIONS: ${{ matrix.asan_options || '' }}",
        "          UBSAN_OPTIONS: ${{ matrix.ubsan_options || '' }}",
        "        run: |",
    ]
    expected_script = [
        '$testArgs = @(',
        '"--preset", "${{ matrix.preset }}",',
        '"--output-on-failure",',
        '"--timeout", "${{ matrix.ctest_timeout }}",',
        '"--parallel", "${{ matrix.ctest_parallel }}",',
        '"--no-tests=error"',
        ')',
        '$testLabels = "${{ matrix.test_labels }}"',
        '$excludeLabels = "${{ matrix.exclude_labels }}"',
        'if ($testLabels) {',
        '$testArgs += @("-L", $testLabels)',
        '}',
        'if ($excludeLabels) {',
        '$testArgs += @("-LE", $excludeLabels)',
        '}',
        "ctest @testArgs",
    ]
    if step_lines[: len(expected_prelude)] != expected_prelude:
        errors.append(
            "ci-cpp.yml matrix Test step prelude must match the fail-closed contract"
        )
    script_lines = [
        line.strip() for line in step_lines[len(expected_prelude) :]
    ]
    if script_lines != expected_script:
        errors.append(
            "ci-cpp.yml matrix Test script must exactly execute the approved "
            "ctest argument sequence"
        )
    return errors


CPP_COMPILER_CACHE_SAVE_GUARD = (
    "success() && env.CCACHE_DIR != '' && steps.compiler_cache.outputs.cache-hit != 'true' && "
    "matrix.compiler_cache == matrix.id && "
    "github.ref == 'refs/heads/main' && (github.event_name == 'push' || github.event_name == 'schedule')"
)
CPP_COMPILER_CACHE_STEPS = {
    "Select compiler cache key": (
        "        if: ${{ matrix.compiler_cache != '' }}",
        "        continue-on-error: true",
        "          CACHE_LANE: ${{ matrix.compiler_cache }}",
        "          CACHE_QT_VERSION: ${{ matrix.qt_version }}",
        "prefix=\"fluentqt-ccache-v2-$CACHE_LANE-$RUNNER_OS-$RUNNER_ARCH-qt$CACHE_QT_VERSION-$compiler_id-\"",
        "echo \"key=$prefix$(date -u '+%G-%V')\"",
    ),
    "Restore compiler cache": (
        "        if: ${{ steps.compiler_cache_key.outputs.key != '' }}",
        "        continue-on-error: true",
        "        uses: actions/cache/restore@<commit>",
        "          path: ${{ runner.temp }}/ccache",
        "          key: ${{ steps.compiler_cache_key.outputs.key }}",
        "          restore-keys: ${{ steps.compiler_cache_key.outputs.prefix }}",
    ),
    "Enable compiler cache": (
        "        if: ${{ steps.compiler_cache.outcome == 'success' }}",
        "          CCACHE_DIR: ${{ runner.temp }}/ccache",
        "          CCACHE_MAXSIZE: ${{ matrix.compiler_cache_max_size }}",
        '          CCACHE_NOHASHDIR: "1"',
        'echo "::warning::ccache is unavailable. Compiling normally."',
        'if ! mkdir -p "$CCACHE_DIR" || ! ccache --zero-stats; then',
        'echo "CMAKE_CXX_COMPILER_LAUNCHER=ccache"',
    ),
    "Report compiler cache usage": (
        "        continue-on-error: true",
    ),
    "Save compiler cache": (
        "        continue-on-error: true",
        "        uses: actions/cache/save@<commit>",
        "          path: ${{ runner.temp }}/ccache",
        "          key: ${{ steps.compiler_cache_key.outputs.key }}",
    ),
}


def step_condition(step: str) -> str:
    """Return a step-level if expression without its ${{ }} wrapper."""
    match = re.search(
        r"^        if: (?:>-\n)?(?P<condition>.*?)(?=^        [A-Za-z-]+:|\Z)",
        step,
        re.MULTILINE | re.DOTALL,
    )
    condition = " ".join(match.group("condition").split()) if match else ""
    if condition.startswith("${{") and condition.endswith("}}"):
        condition = condition[3:-2].strip()
    return condition


def validate_cpp_compiler_cache_contract(cpp: str) -> list[str]:
    """Keep ccache optional, main-written, and configured before CMake runs."""
    active_cpp = "\n".join(uncommented_workflow_lines(normalize_action_references(cpp))) + "\n"
    build = job_section(active_cpp, "build")
    errors: list[str] = []
    headers = [header.strip() for header in workflow_step_headers(build)]
    positions = {}
    for name, required in CPP_COMPILER_CACHE_STEPS.items():
        step = named_step_section(build, name)
        if not step:
            errors.append(f"ci-cpp.yml build job is missing compiler cache step: {name}")
            continue
        positions[name] = headers.index(f"- name: {name}")
        lines = step.splitlines()
        script = {line.strip() for line in lines}
        for line in required:
            # Step keys keep their YAML indentation; script fragments may move.
            if (line in lines) if line.startswith(" ") else (line in script):
                continue
            errors.append(f"ci-cpp.yml {name} must keep: {line.strip()}")
    save = named_step_section(build, "Save compiler cache")
    if save and step_condition(save) != CPP_COMPILER_CACHE_SAVE_GUARD:
        errors.append(
            "ci-cpp.yml Save compiler cache must write only owner snapshots from "
            "successful main pushes or schedules"
        )
    enable = named_step_section(build, "Enable compiler cache")
    if enable and enable.find("ccache --zero-stats") > enable.find("COMPILER_LAUNCHER=ccache"):
        errors.append("ci-cpp.yml must enable compiler launchers only after ccache initializes")
    # base_dir hands the compiler relative paths, which changes __FILE__ in
    # tests that locate repository sources from it.
    if re.search(r"CCACHE_BASEDIR|base_dir", build):
        errors.append("ci-cpp.yml must keep absolute compiler paths; do not set ccache base_dir")
    # A combined actions/cache step would also save from pull requests.
    for step in re.split(r"^      - ", build, flags=re.MULTILINE)[1:]:
        if re.search(r"uses: actions/cache@", step) and "/ccache" in step:
            errors.append("ci-cpp.yml must restore and save the compiler cache in separate steps")
    if len(positions) == len(CPP_COMPILER_CACHE_STEPS):
        order = list(CPP_COMPILER_CACHE_STEPS)
        if [positions[name] for name in order] != sorted(positions.values()):
            errors.append("ci-cpp.yml compiler cache steps must keep select, restore, enable, report, save order")
        for configure in ("Configure", "Configure Windows ARM64 cross-build"):
            name = f"- name: {configure}"
            if name in headers and headers.index(name) < positions["Enable compiler cache"]:
                errors.append(f"ci-cpp.yml must enable the compiler cache before {configure}")
        for producer in ("Test", "Build Linux Gallery package"):
            name = f"- name: {producer}"
            if name in headers and headers.index(name) > positions["Report compiler cache usage"]:
                errors.append(f"ci-cpp.yml must report and save the compiler cache after {producer}")
    trial = named_step_section(build, "Record installed C++ first-window trial")
    if "Remove-Item Env:CMAKE_C_COMPILER_LAUNCHER, Env:CMAKE_CXX_COMPILER_LAUNCHER" not in trial:
        errors.append("ci-cpp.yml first-window trial must time an uncached application build")
    return errors


def validate_cpp_plan_contract(cpp: str) -> list[str]:
    """Keep C++ catalog and repository-quality validation fail closed."""
    errors = immutable_action_errors("ci-cpp.yml", cpp)
    cpp = normalize_action_references(cpp)
    active_cpp = "\n".join(uncommented_workflow_lines(cpp)) + "\n"
    plan = job_section(active_cpp, "plan")
    errors.extend(canonical_job_level_errors(plan, "ci-cpp.yml plan"))
    controls = job_level_controls(plan)
    if controls:
        errors.append(
            "ci-cpp.yml plan job must not be disabled or made fail-open: "
            + ", ".join(controls)
        )
    step_headers = [
        line
        for line in uncommented_workflow_lines(plan)
        if leading_space_count(line) == 6 and line.lstrip().startswith("- ")
    ]
    expected_step_headers = [
        "      - name: Checkout",
        "      - name: Install C++ formatter",
        "      - name: Validate C++ CI catalogs",
        "      - name: Check changed C++ formatting",
        "      - name: Select C++ validation matrix",
    ]
    if step_headers != expected_step_headers:
        errors.append(
            "ci-cpp.yml plan must contain exactly the approved checkout, formatter, catalog, "
            "and matrix-selection steps"
        )

    checkout = named_step_section(plan, "Checkout")
    checkout_lines = uncommented_workflow_lines(checkout)
    if checkout_lines != [
        "      - name: Checkout",
        "        uses: actions/checkout@<commit>",
        "        with:",
        "          fetch-depth: 2",
    ]:
        errors.append(
            "ci-cpp.yml checkout step must retain the PR merge parents for changed-file checks"
        )

    formatter = named_step_section(plan, "Install C++ formatter")
    expected_formatter = [
        "      - name: Install C++ formatter",
        "        shell: bash",
        "        run: |",
        "          set -euo pipefail",
        "          python3 -m venv .venv-format",
        "          .venv-format/bin/python -m pip install --disable-pip-version-check clang-format==22.1.8",
    ]
    if (uncommented_workflow_lines(formatter) != expected_formatter
            or plan.find("- name: Install C++ formatter") > plan.find("- name: Validate C++ CI catalogs")):
        errors.append("ci-cpp.yml must install the pinned C++ formatter before its contract tests")

    catalog = named_step_section(plan, "Validate C++ CI catalogs")
    if not catalog:
        return [
            *errors,
            "ci-cpp.yml plan job must contain the C++ catalog validation step",
        ]
    catalog_lines = uncommented_workflow_lines(catalog)
    catalog_prelude = [
        "      - name: Validate C++ CI catalogs",
        "        shell: bash",
        "        run: |",
    ]
    catalog_script = [
        "python3 .github/scripts/test_validate_ci_cpp_matrix.py",
        "python3 .github/scripts/test_validate_package_matrix.py",
        "python3 .github/scripts/validate-package-matrix.py",
        "python3 .github/scripts/validate-project-metadata.py",
        "python3 tools/quality/test_check_cpp_format.py",
        "python3 tools/quality/validate_component_api.py --project-root . --self-test",
        "python3 tools/quality/validate_visual_evidence_inventory.py --project-root . --self-test",
    ]
    if catalog_lines[: len(catalog_prelude)] != catalog_prelude:
        errors.append(
            "ci-cpp.yml C++ catalog validation step prelude must match the "
            "fail-closed contract"
        )
    script_lines = [
        line.strip() for line in catalog_lines[len(catalog_prelude) :]
    ]
    if script_lines != catalog_script:
        errors.append(
            "ci-cpp.yml C++ catalog validation script must exactly execute the "
            "approved catalog and quality validators"
        )

    format_check = named_step_section(plan, "Check changed C++ formatting")
    format_check_lines = uncommented_workflow_lines(format_check)
    expected_format_check = [
        "      - name: Check changed C++ formatting",
        "        if: ${{ github.event_name == 'pull_request' }}",
        "        env:",
        "          PR_BASE_SHA: ${{ github.event.pull_request.base.sha }}",
        "        shell: bash",
        "        run: |",
        "          set -euo pipefail",
        '          changed_files="$(',
        '            git diff --name-only --diff-filter=ACMR "$PR_BASE_SHA...HEAD" --',
        '          )"',
        "          if grep -Eiq '\\.(c|cc|cpp|cxx|h|hh|hpp|hxx)$' <<< \"$changed_files\"; then",
        '            python3 tools/quality/check_cpp_format.py --changed-from "$PR_BASE_SHA"',
        "          else",
        '            echo "No changed C++ files require formatting checks."',
        "          fi",
    ]
    if format_check_lines != expected_format_check:
        errors.append(
            "ci-cpp.yml changed-file format check must exactly use the pinned formatter"
        )

    selection = named_step_section(plan, "Select C++ validation matrix")
    if not selection:
        return [
            *errors,
            "ci-cpp.yml plan job must contain the matrix-selection step",
        ]
    # Keep the wiring fail-closed. The selector tests exercise the resulting jobs.
    if uncommented_workflow_lines(selection) != [
        "      - name: Select C++ validation matrix",
        "        id: matrix",
        "        env:",
        "          VALIDATION_MODE: ${{ inputs.mode }}",
        "          CPP_TEST_SCOPE: ${{ inputs.cpp_test_scope }}",
        "          CPP_TEST_LABEL_REGEX: ${{ inputs.cpp_test_label_regex }}",
        "          CPP_TEST_TARGETS: ${{ inputs.cpp_test_targets }}",
        "          CANDIDATE_OWNS_WINDOWS_ARM64: ${{ inputs.candidate_owns_windows_arm64 }}",
        "          CANDIDATE_OWNS_LINUX_DEBS: ${{ inputs.candidate_owns_linux_debs }}",
        "        shell: bash",
        "        run: |",
        "          set -euo pipefail",
        '          matrix="$(python3 .github/scripts/select_ci_cpp_matrix.py)"',
        '          echo "matrix=$matrix" >> "$GITHUB_OUTPUT"',
        '          echo "mode=$VALIDATION_MODE" >> "$GITHUB_OUTPUT"',
    ]:
        errors.append("ci-cpp.yml must run the C++ matrix selector with the classified PR inputs")
    return errors


def validate_cpp_integration_contract(cpp: str) -> list[str]:
    """Keep package and installed-consumer validation unconditional."""
    active_cpp = "\n".join(uncommented_workflow_lines(cpp)) + "\n"
    integration = job_section(active_cpp, "integration")
    errors = canonical_job_level_errors(integration, "ci-cpp.yml integration")
    controls = job_level_controls(integration)
    if controls:
        errors.append(
            "ci-cpp.yml integration job must not be disabled or made fail-open: "
            + ", ".join(controls)
        )
    source_package = named_step_section(
        integration, "Verify FluentQt library source package"
    )
    inventory_match = re.search(
        r"^          for source_file in \\\n(?P<entries>.*?); do\n",
        source_package,
        re.MULTILINE | re.DOTALL,
    )
    inventory = (
        {
            line.strip().rstrip("\\").strip()
            for line in inventory_match.group("entries").splitlines()
        }
        if inventory_match else set()
    )
    for path in SOURCE_PACKAGE_CMAKE_ENTRIES:
        if path not in inventory:
            errors.append(
                "ci-cpp.yml source-package inventory must require " + path
            )
    membership_gate = "\n".join((
        'if ! grep -x "FluentQt-ci-source/$source_file" \\',
        '<<< "$archive_entries" > /dev/null; then',
        'echo "::error::Missing source-package file: $source_file"',
        "exit 1",
        "fi",
    ))
    source_script = "\n".join(
        line.strip() for line in uncommented_workflow_lines(source_package)
    )
    if membership_gate not in source_script:
        errors.append(
            "ci-cpp.yml source-package inventory must fail on missing archive files"
        )
    return errors


def validate_job_level_contracts(name: str, contents: str) -> list[str]:
    """Reject fail-open controls outside workflows with specialized checks."""
    errors: list[str] = []
    unconditional_jobs = UNCONDITIONAL_JOBS.get(name, set())
    for job_id in sorted(EXPECTED_JOBS[name]):
        context = f"{name} {job_id}"
        job = job_section(contents, job_id)
        errors.extend(canonical_job_level_errors(job, context))
        controls = job_level_controls(job)
        if any(
            control.startswith("continue-on-error:") for control in controls
        ):
            errors.append(f"{context} job must not continue on error")
        if job_id in unconditional_jobs and any(
            control.startswith("if:") for control in controls
        ):
            errors.append(f"{context} job must not be conditional")
    return errors


def validate_pr_change_classification_contract(orchestrator: str) -> list[str]:
    """Require trusted PR and non-release push inputs to reach the classifier."""
    active = "\n".join(uncommented_workflow_lines(orchestrator)) + "\n"
    plan = job_section(active, "plan")
    step = named_step_section(plan, "Classify changes")
    if not step:
        return ["ci.yml plan job must contain the change classification step"]
    tier = plan.find("      - name: Select validation tier")
    if tier < 0 or tier > plan.find(step):
        return ["ci.yml must select the validation tier before classifying changes"]

    lines = uncommented_workflow_lines(step)
    expected_prelude = [
        "      - name: Classify changes",
        "        id: changes",
        "        env:",
        "          GH_TOKEN: ${{ github.token }}",
        "          PR_NUMBER: ${{ github.event.pull_request.number }}",
        "          PR_CHANGED_FILES: ${{ github.event.pull_request.changed_files }}",
        "        shell: bash",
        "        run: |",
    ]
    expected_script = [
        "set -euo pipefail",
        "classification=$'should_build=true\\nshould_build_pyside=true\\nshould_build_wasm=true\\ncpp_test_scope=none\\ncpp_test_label_regex=\\ncpp_test_targets='",
        'if [[ "${{ github.event_name }}" == "pull_request" ]]; then',
        'changed_files_json="$(',
        "gh api --paginate --slurp \\",
        '"repos/${GITHUB_REPOSITORY}/pulls/${PR_NUMBER}/files?per_page=100" \\',
        '--header "X-GitHub-Api-Version: 2022-11-28"',
        ')"',
        'if [[ -z "$changed_files_json" ]]; then',
        'echo "::error::The pull request did not report any changed files."',
        "exit 1",
        "fi",
        'classification="$(',
        "python3 .github/scripts/classify_ci_changes.py --github-files-json \\",
        '--expected-count "$PR_CHANGED_FILES" \\',
        '<<< "$changed_files_json"',
        ')"',
        'elif [[ "${{ github.event_name }}" == "push" && "${{ steps.mode.outputs.release_candidate_expected }}" != "true" ]]; then',
        'classification="$(python3 .github/scripts/classify_ci_changes.py --push-event "$GITHUB_EVENT_PATH")"',
        "fi",
        'output_value() { sed -n "s/^$1=//p" <<< "$classification"; }',
        'should_build="$(output_value should_build)"',
        'should_build_pyside="$(output_value should_build_pyside)"',
        'should_build_wasm="$(output_value should_build_wasm)"',
        'cpp_test_scope="$(output_value cpp_test_scope)"',
        'cpp_test_label_regex="$(output_value cpp_test_label_regex)"',
        'cpp_test_targets="$(output_value cpp_test_targets)"',
        'for value in "$should_build" "$should_build_pyside" "$should_build_wasm"; do',
        '[[ "$value" == "true" || "$value" == "false" ]] || {',
        'echo "::error::Invalid CI change classification value: $value"',
        "exit 1",
        "}",
        "done",
        'if [[ "$should_build" == "false" && "$should_build_pyside" == "true" ]]; then',
        'echo "::error::PySide6 validation cannot run when native validation is skipped."',
        "exit 1",
        "fi",
        "label_pattern='^[a-z0-9_^$()|]*$'",
        "target_pattern='^[a-z0-9_ ]*$'",
        '[[ "$cpp_test_label_regex" =~ $label_pattern &&',
        '"$cpp_test_targets" =~ $target_pattern ]] || {',
        'echo "::error::Unsafe C++ test selection output."',
        "exit 1",
        "}",
        'case "$cpp_test_scope" in',
        "none)",
        '[[ -z "$cpp_test_label_regex" && -z "$cpp_test_targets" ]] || exit 1',
        ";;",
        "selected)",
        '[[ -n "$cpp_test_label_regex" && -n "$cpp_test_targets" &&',
        '"$should_build" == "true" ]] || exit 1',
        ";;",
        "all)",
        '[[ "$cpp_test_label_regex" == \'^qt$\' &&',
        '"$cpp_test_targets" == \'fluent_qt_all_tests\' &&',
        '"$should_build" == "true" ]] || exit 1',
        ";;",
        "*)",
        'echo "::error::Invalid C++ test scope: $cpp_test_scope"',
        "exit 1",
        ";;",
        "esac",
        "printf '%s\\n' \"$classification\" >> \"$GITHUB_OUTPUT\"",
        'echo "CI selection: native=$should_build, PySide6=$should_build_pyside, WebAssembly=$should_build_wasm, C++ tests=$cpp_test_scope."',
    ]
    errors: list[str] = []
    if lines[: len(expected_prelude)] != expected_prelude:
        errors.append(
            "ci.yml change classification prelude must bind PR_CHANGED_FILES "
            "to github.event.pull_request.changed_files"
        )
    script = [line.strip() for line in lines[len(expected_prelude) :]]
    if script != expected_script:
        errors.append(
            "ci.yml change classification script must exactly fetch every PR API "
            "page, pass --expected-count \"$PR_CHANGED_FILES\", and classify only "
            "non-release-candidate pushes from the event payload"
        )
    return errors


def validate_ci_source_contracts_contract(orchestrator: str) -> list[str]:
    """Keep isolated font checks and the existing source preflight unconditional."""
    active = "\n".join(uncommented_workflow_lines(orchestrator)) + "\n"
    contracts = job_section(active, "contracts")
    if job_level_controls(contracts):
        return ["ci.yml source contracts must run unconditionally"]
    prepare = named_step_section(contracts, "Generate documentation inputs")
    if uncommented_workflow_lines(prepare) != [
        "      - name: Generate documentation inputs",
        "        run: python3 -m venv .venv-format && .venv-format/bin/python -m pip install --disable-pip-version-check clang-format==22.1.8 && python3 tools/site/build_site.py --prepare",
    ] or contracts.find(prepare) > contracts.find("      - name: Validate CI orchestration contracts"):
        return ["ci.yml must generate catalog inputs before source validation"]
    step = named_step_section(contracts, "Validate CI orchestration contracts")
    lines = uncommented_workflow_lines(step)
    expected_prefix = [
        "      - name: Validate CI orchestration contracts",
        "        shell: bash",
        "        run: |",
        "          python3 .github/scripts/check-ci-source-contracts.py",
    ]
    step_keys = [line.strip() for line in lines if leading_space_count(line) == 8]
    if lines[:len(expected_prefix)] != expected_prefix or step_keys != ["shell: bash", "run: |"]:
        return ["ci.yml source contracts must unconditionally execute the isolated typography and preflight entry point"]
    return []


def validate_ci_gate_execution_contract(orchestrator: str) -> list[str]:
    """Keep orchestration failures and missing classification outputs closed."""
    active = "\n".join(uncommented_workflow_lines(orchestrator)) + "\n"
    errors: list[str] = []
    plan = job_section(active, "plan")
    plan_conditions = [
        value
        for value in job_level_controls(plan)
        if value.startswith("if:")
    ]
    if plan_conditions:
        errors.append("ci.yml plan job must not be conditional")
    for job_id in EXPECTED_JOBS["ci.yml"]:
        job = job_section(active, job_id)
        errors.extend(canonical_job_level_errors(job, f"ci.yml {job_id}"))
        controls = job_level_controls(job)
        if any(value.startswith("continue-on-error:") for value in controls):
            errors.append(
                f"ci.yml {job_id} job must not continue on error"
            )

    gate = job_section(active, "ci-gate")
    if "    needs: [plan, cpp, python, wasm, site]" not in job_level_lines(gate):
        errors.append("ci.yml CI Gate must wait for website generation and the runtime modules")
    site = job_section(active, "site")
    if uncommented_workflow_lines(site) != [
        "  site:", "    name: Website validation", "    needs: [plan, contracts]",
        "    uses: ./.github/workflows/ci-site.yml",
    ]:
        errors.append("ci.yml website generation must run after planning without a conditional skip")
    controls = job_level_controls(gate)
    gate_conditions = [value for value in controls if value.startswith("if:")]
    if gate_conditions != ["if: ${{ always() }}"]:
        errors.append(
            "ci.yml CI Gate must run with exactly if: ${{ always() }}"
        )
    step = named_step_section(gate, "Verify required validation")
    if not step:
        errors.append("ci.yml CI Gate must contain its verification step")
        return errors

    lines = uncommented_workflow_lines(step)
    expected_prelude = [
        "      - name: Verify required validation",
        "        env:",
        "          PLAN_RESULT: ${{ needs.plan.result }}",
        "          CPP_RESULT: ${{ needs.cpp.result }}",
        "          PYTHON_RESULT: ${{ needs.python.result }}",
        "          WASM_RESULT: ${{ needs.wasm.result }}",
        "          SITE_RESULT: ${{ needs.site.result }}",
        "          SHOULD_BUILD: ${{ needs.plan.outputs.should_build }}",
        "          SHOULD_BUILD_PYSIDE: ${{ needs.plan.outputs.should_build_pyside }}",
        "          SHOULD_BUILD_WASM: ${{ needs.plan.outputs.should_build_wasm }}",
        "        shell: bash",
        "        run: |",
    ]
    expected_script = [
        "set -euo pipefail",
        'if [[ "$PLAN_RESULT" != "success" ]]; then',
        'echo "::error::CI planning finished with result: $PLAN_RESULT"',
        "exit 1",
        "fi",
        'if [[ "$SITE_RESULT" != "success" ]]; then',
        'echo "::error::Website generation finished with result: $SITE_RESULT"',
        "exit 1",
        "fi",
        'for value in "$SHOULD_BUILD" "$SHOULD_BUILD_PYSIDE" "$SHOULD_BUILD_WASM"; do',
        '[[ "$value" == "true" || "$value" == "false" ]] || {',
        'echo "::error::Invalid or missing CI classification output: $value"',
        "exit 1",
        "}",
        "done",
        'if [[ "$SHOULD_BUILD" == "true" && "$CPP_RESULT" != "success" ]]; then',
        'echo "::error::The C++ validation module finished with result: $CPP_RESULT"',
        "exit 1",
        "fi",
        'if [[ "$SHOULD_BUILD" != "true" && "$CPP_RESULT" != "skipped" ]]; then',
        'echo "::error::C++ validation should have been skipped, got: $CPP_RESULT"',
        "exit 1",
        "fi",
        'if [[ "$SHOULD_BUILD_PYSIDE" == "true" && "$PYTHON_RESULT" != "success" ]]; then',
        'echo "::error::The PySide6 validation module finished with result: $PYTHON_RESULT"',
        "exit 1",
        "fi",
        'if [[ "$SHOULD_BUILD_PYSIDE" != "true" && "$PYTHON_RESULT" != "skipped" ]]; then',
        'echo "::error::PySide6 validation should have been skipped, got: $PYTHON_RESULT"',
        "exit 1",
        "fi",
        'if [[ "$SHOULD_BUILD_WASM" == "true" && "$WASM_RESULT" != "success" ]]; then',
        'echo "::error::The WebAssembly validation module finished with result: $WASM_RESULT"',
        "exit 1",
        "fi",
        'if [[ "$SHOULD_BUILD_WASM" != "true" && "$WASM_RESULT" != "skipped" ]]; then',
        'echo "::error::WebAssembly validation should have been skipped, got: $WASM_RESULT"',
        "exit 1",
        "fi",
        'echo "Required CI validation passed."',
    ]
    if lines[: len(expected_prelude)] != expected_prelude:
        errors.append(
            "ci.yml CI Gate prelude must bind every result and classification output"
        )
    script = [line.strip() for line in lines[len(expected_prelude) :]]
    if script != expected_script:
        errors.append(
            "ci.yml CI Gate script must exactly reject failed modules and invalid or "
            "missing classification outputs"
        )
    return errors


def cmake_argument_errors(contents: str) -> list[str]:
    """Reject two -D settings accidentally combined into one quoted argument."""
    errors = []
    for line in uncommented_workflow_lines(contents):
        for match in re.finditer(r'''(["'])(-D[A-Za-z_][^\r\n]*?)\1''', line):
            if re.search(r"\s-D[A-Za-z_][A-Za-z0-9_]*(?::[A-Za-z]+)?=", match.group(2)):
                errors.append("CMake -D settings must be separate arguments: " + match.group(2))
    return errors


def site_generation_errors(contents: str) -> list[str]:
    """Require fresh, tested website output before uploading it for deployment."""
    errors = immutable_action_errors("ci-site.yml", contents)
    build = job_section(contents, "build")
    prepare = named_step_section(build, "Generate documentation inputs")
    if uncommented_workflow_lines(prepare) != [
        "      - name: Generate documentation inputs",
        '        run: python tools/site/build_site.py --prepare --catalog-stamp "$RUNNER_TEMP/site-catalogs.sha256"',
    ] or build.find(prepare) > build.find("      - name: Identify preview inputs"):
        errors.append("ci-site.yml must generate catalog inputs before preview discovery")
    job_environment = build.split("    steps:\n", 1)[0]
    for setting in ('QT_QPA_PLATFORM: xcb', 'QT_SCALE_FACTOR: "2"', 'LIBGL_ALWAYS_SOFTWARE: "1"'):
        if setting not in job_environment:
            errors.append("ci-site.yml must share the capture environment across lookup, capture and generation: " + setting)
    for step, commands in {
        "Generate and validate website": [
            'python tools/site/build_site.py --output build/site-pages --commit "$GITHUB_SHA" --catalog-stamp "$RUNNER_TEMP/site-catalogs.sha256"',
            "python tools/site/test_build_site.py",
            "python tools/site/test_site_assets.py",
            "node --test tools/site/test_hero_particles.mjs tools/site/test_spatial_showcase.mjs",
            "python tools/site/test_generate_api_reference.py",
            "python tools/site/test_theme_browser_runner.py",
            "node --test tools/site/test_support.mjs",
            "node --test tools/site/test_studio.mjs",
        ],
    }.items():
        section = named_step_section(build, step)
        active = uncommented_workflow_lines(section)
        if any(line.strip().startswith(("if:", "continue-on-error:")) for line in active):
            errors.append("ci-site.yml website generation checks must be unconditional")
        for command in commands:
            if not any(line.strip() in (command, "run: " + command) for line in active):
                errors.append("ci-site.yml must generate and validate the website: " + command)
    browser = named_step_section(build, "Verify website browser themes")
    if uncommented_workflow_lines(browser) != [
        "      - name: Verify website browser themes",
        "        shell: bash",
        "        run: python tools/site/test_theme_browser.py --site-root build/site-pages --output build/site-theme-browser",
    ] or not (build.find("      - name: Generate and validate website")
              < build.find("      - name: Verify website browser themes")
              < build.find("      - name: Upload generated website")):
        errors.append("ci-site.yml must unconditionally verify browser themes on the generated artifact before upload")
    # Hard-coded versions in cache keys would restore an older Qt kit or older captures.
    for step in ("Cache matching native previews", "Cache Qt native kit"):
        keys = [line for line in uncommented_workflow_lines(named_step_section(build, step))
                if line.strip().startswith("key:")]
        if len(keys) != 1 or "${{ env.QT_VERSION }}" not in keys[0]:
            errors.append(f"ci-site.yml {step} key must include env.QT_VERSION")
    upload = normalize_action_references(named_step_section(build, "Upload generated website"))
    if uncommented_workflow_lines(upload) != [
        "      - name: Upload generated website",
        "        uses: actions/upload-artifact@<commit>",
        "        with:",
        "          name: fluentqt-site-pages",
        "          path: build/site-pages",
        "          include-hidden-files: true",
        "          if-no-files-found: error",
        "          retention-days: 7",
    ]:
        errors.append("ci-site.yml must upload the generated website with missing files treated as errors")
    return errors


def validate_pyside_scheduling(contents: dict[str, str]) -> list[str]:
    """Keep all wheel producers eligible to start in the first wave."""
    errors: list[str] = []
    python = "\n".join(uncommented_workflow_lines(contents["ci-python.yml"])) + "\n"
    cap = re.search(r"^      release_max_parallel:\n(?:        .+\n)+", python, re.MULTILINE)
    if not cap or "        default: 5\n" not in cap[0] or "        type: number\n" not in cap[0]:
        errors.append("ci-python.yml must default to five dynamic wheel jobs")
    for name, job_id in (
        ("ci.yml", "python"),
        ("release-candidate.yml", "python"),
        ("release.yml", "python_candidate"),
    ):
        caller = uncommented_workflow_lines(job_section(contents[name], job_id))
        if any(line.strip().startswith("release_max_parallel:") for line in caller):
            errors.append(f"{name} must inherit the shared wheel concurrency limit")
    release = job_section(python, "pyside6_release").splitlines()
    for entry in (
        "fail-fast: false",
        "max-parallel: ${{ inputs.release_max_parallel }}",
        "matrix: ${{ fromJson(needs.plan.outputs.pyside_release_matrix) }}",
    ):
        if f"      {entry}" not in release:
            errors.append(f"ci-python.yml release matrix must keep {entry}")
    return errors


def validate_boundaries() -> list[str]:
    errors: list[str] = []
    contents: dict[str, str] = {}
    for name, expected_jobs in EXPECTED_JOBS.items():
        try:
            contents[name] = read_workflow(name)
        except OSError as error:
            errors.append(f"unable to read {name}: {error}")
            continue
        errors.extend(
            workflow_job_map_errors(name, contents[name], expected_jobs)
        )

    action_paths = (
        tuple(sorted((*WORKFLOWS.glob("*.yml"), *WORKFLOWS.glob("*.yaml"))))
        + ACTION_TEMPLATE_PATHS
    )
    for path in action_paths:
        name = str(path.relative_to(ROOT))
        try:
            action_contents = path.read_text(encoding="utf-8")
        except OSError as error:
            errors.append(f"unable to read {name}: {error}")
            continue
        errors.extend(immutable_action_errors(name, action_contents))

    for name in PAGES_PIPELINE_ACTIONS:
        if name in contents:
            errors.extend(required_action_errors(name, contents[name]))

    if errors:
        return errors

    orchestrator = contents["ci.yml"]
    cpp = contents["ci-cpp.yml"]
    wasm = contents["ci-wasm.yml"]
    python = contents["ci-python.yml"]
    errors.extend(cmake_argument_errors(python))
    python_release = normalize_action_references(contents["python-release.yml"])
    desktop_candidate = contents["desktop-release-candidate.yml"]
    release_candidate = contents["release-candidate.yml"]
    release = contents["release.yml"]
    pages = contents["pages.yml"]
    errors.extend(release_input_boundary_errors(release))
    registry = contents["vcpkg-registry.yml"]
    consumer = job_section(registry, "validate_vcpkg")
    submission = job_section(registry, "submit_vcpkg")
    if ("    needs: resolve" not in job_level_lines(consumer)
            or "    uses: ./.github/workflows/vcpkg-port.yml" not in job_level_lines(consumer)
            or "    needs: [resolve, validate_vcpkg]" not in job_level_lines(submission)
            or job_level_controls(submission) != ["if: ${{ github.repository == 'calvinhxx/Fluent-Qt' }}"]):
        errors.append("vcpkg registry submission must follow successful published-overlay validation")
    errors.extend(wasm_supply_chain_errors(wasm))
    errors.extend(pages_deployment_boundary_errors(pages))
    errors.extend(site_generation_errors(contents["ci-site.yml"]))
    active_orchestrator_lines = uncommented_workflow_lines(orchestrator)
    active_orchestrator = "\n".join(active_orchestrator_lines) + "\n"
    errors.extend(validate_pr_change_classification_contract(orchestrator))
    errors.extend(validate_ci_source_contracts_contract(orchestrator))
    errors.extend(validate_ci_gate_execution_contract(orchestrator))
    for name in sorted(EXPECTED_JOBS.keys() - {"ci.yml", "ci-cpp.yml"}):
        errors.extend(validate_job_level_contracts(name, contents[name]))

    if len(active_orchestrator_lines) > MAX_ORCHESTRATOR_ACTIVE_LINES:
        errors.append(
            "ci.yml must remain a compact orchestration-only workflow with no more "
            f"than {MAX_ORCHESTRATOR_ACTIVE_LINES} active lines"
        )
    for required in (
        "uses: ./.github/workflows/ci-cpp.yml",
        "uses: ./.github/workflows/ci-python.yml",
        "uses: ./.github/workflows/ci-wasm.yml",
        "uses: ./.github/workflows/pages.yml",
        "name: CI Gate",
        "name: Release ready",
        "python_release_bundle:",
        "cpp_test_scope: ${{ steps.changes.outputs.cpp_test_scope }}",
        "cpp_test_label_regex: ${{ steps.changes.outputs.cpp_test_label_regex }}",
        "cpp_test_targets: ${{ steps.changes.outputs.cpp_test_targets }}",
        "cpp_test_scope: ${{ needs.plan.outputs.cpp_test_scope }}",
        "cpp_test_label_regex: ${{ needs.plan.outputs.cpp_test_label_regex }}",
        "cpp_test_targets: ${{ needs.plan.outputs.cpp_test_targets }}",
        'python_release_bundle="true"',
        "build_release_bundle: ${{ needs.plan.outputs.python_release_bundle == 'true' }}",
        "run_compatibility_validation: true",
        "run_macos_release_validation: ${{ needs.plan.outputs.release_candidate_expected != 'true' }}",
        "candidate_owns_windows_arm64: ${{ needs.plan.outputs.release_candidate_expected == 'true' }}",
        "candidate_owns_linux_debs: ${{ needs.plan.outputs.release_candidate_expected == 'true' }}",
        'refs/tags/$tag^{tag}',
        'docs/releases/$tag.md',
        "Require a current main base for release pull requests",
        ".github/scripts/check-release-branch-freshness.py",
        "RELEASE_PULL_REQUEST: ${{ github.event_name == 'pull_request' && "
        "github.base_ref == 'main' && startsWith(github.head_ref, 'release/') && "
        "github.event.pull_request.head.repo.full_name == github.repository }}",
        "python3 tools/site/generate_api_reference.py --check",
        "uses: ./.github/workflows/ci-site.yml",
        "actions: read",
    ):
        if required not in active_orchestrator:
            errors.append(f"ci.yml is missing orchestration contract: {required}")
    if active_orchestrator.count('python_release_bundle="true"') != 1:
        errors.append(
            "ci.yml must reserve the complete Python bundle for scheduled validation; "
            "the release-candidate workflow owns stable promotion artifacts"
        )
    for forbidden in (
        "cmake --build",
        "install-qt-action",
        "PySide6==",
        "vcpkg-",
        "emsdk",
        "playwright",
    ):
        if forbidden in active_orchestrator:
            errors.append(f"ci.yml contains module implementation detail: {forbidden}")
    pages_call = job_section(active_orchestrator, "pages")
    expected_pages_call = [
        "  pages:",
        "    name: Deploy validated WebAssembly Gallery",
        "    needs: [plan, wasm, site]",
        "    if: ${{ github.event_name == 'push' && needs.wasm.result == 'success' && needs.site.result == 'success' }}",
        "    permissions:",
        "      actions: read",
        "      contents: read",
        "      pages: write",
        "      id-token: write",
        "    uses: ./.github/workflows/pages.yml",
    ]
    if uncommented_workflow_lines(pages_call) != expected_pages_call:
        errors.append(
            "ci.yml automatic Pages caller must exactly require a successful push WASM "
            "run with least-privilege permissions"
        )
    release_ready = job_section(active_orchestrator, "release-ready")
    for required in (
        "needs: [plan, ci-gate]",
        "github.event_name != 'pull_request'",
        # A classified push skips lanes, so only a release-candidate push is evidence.
        "(github.event_name != 'push' || needs.plan.outputs.release_candidate_expected == 'true')",
        "CI_GATE_RESULT: ${{ needs.ci-gate.result }}",
    ):
        if required not in release_ready:
            errors.append(f"ci.yml Release ready is missing gate contract: {required}")

    for name, module in (
        ("ci-cpp.yml", cpp),
        ("ci-python.yml", python),
        ("ci-wasm.yml", wasm),
    ):
        if "workflow_call:" not in module:
            errors.append(f"{name} must be a reusable workflow")
        if "needs.plan.outputs.should_build" in module:
            errors.append(f"{name} must not depend on orchestrator classification outputs")

    for required in (
        "Qt 6.9.3 / Emscripten 3.1.70",
        "wasm_singlethread",
        "aqtinstall==3.3.0",
        "playwright==1.58.0",
        "Pillow==",
        "cmake --preset wasm",
        "cmake --build --preset wasm --parallel",
        "Verify installed FluentQt WebAssembly consumer",
        "build/wasm-installed-consumer",
        ".github/scripts/run-wasm-browser-smoke.py",
        ".github/scripts/wasm_build_cache.py",
        "name: fluentqt-wasm-pages",
    ):
        if required not in wasm:
            errors.append(f"ci-wasm.yml is missing browser validation contract: {required}")
    for forbidden in ("VCPKG_ROOT", "PySide6==", "shiboken6_generator=="):
        if forbidden in wasm:
            errors.append(f"ci-wasm.yml contains unrelated module detail: {forbidden}")

    for required in (
        "uses: ./.github/workflows/ci-wasm.yml",
        "workflow_call:",
        "workflow_dispatch:",
        "mode: full",
        "name: fluentqt-wasm-pages",
        "path: build/pages",
    ):
        if required not in pages:
            errors.append(f"pages.yml is missing WebAssembly deployment contract: {required}")
    if re.search(r"^  push:\s*$", pages, re.MULTILINE):
        errors.append("pages.yml must not rebuild WASM automatically outside main CI")

    cpp_build = job_section(cpp, "build")
    for name in ("ci-python.yml", "desktop-release-candidate.yml", "release-candidate.yml",
                 "release.yml", "package-win10-compat-test.yml", "python-release.yml"):
        active = "\n".join(uncommented_workflow_lines(contents[name]))
        if re.search(r"""^\s*(?:(?:key|restore-keys):\s*)?["']?fluentqt-ccache-""", active, re.MULTILINE):
            errors.append(f"{name} must not restore the C++ CI compiler cache")
    errors.extend(validate_cpp_plan_contract(cpp))
    errors.extend(validate_cpp_execution_contract(cpp))
    errors.extend(validate_cpp_compiler_cache_contract(cpp))
    errors.extend(validate_cpp_integration_contract(cpp))
    for required in (
        "name: Smoke adaptive build parallelism",
        "tools/dev/fluent_qt_build.py --print-jobs",
        "--jobs auto",
        "--dry-run",
        'if ("${{ runner.os }}" -eq "Windows") { "python" } else { "python3" }',
    ):
        if required not in cpp_build:
            errors.append(
                f"ci-cpp.yml build matrix is missing adaptive build smoke: {required}"
            )
    for forbidden in ("pip install PySide6", "shiboken6_generator==", "pyside6_release:"):
        if forbidden in cpp:
            errors.append(f"ci-cpp.yml contains PySide6 execution detail: {forbidden}")
    errors.extend(validate_bounded_matrix_build("ci-cpp.yml", cpp_build))
    errors.extend(validate_bounded_matrix_build(
        "desktop-release-candidate.yml", job_section(desktop_candidate, "package")))
    errors.extend(validate_bounded_matrix_build(
        "package-win10-compat-test.yml", job_section(contents["package-win10-compat-test.yml"], "package")))

    if "bindings/pyside6/wheel-matrix.json" not in python:
        errors.append("ci-python.yml must own the PySide6 wheel matrix catalog")
    if "build_release_bundle:" not in python:
        errors.append("ci-python.yml must expose the optional Python release-bundle input")
    if "run_compatibility_validation:" not in python:
        errors.append("ci-python.yml must expose its representative compatibility lanes")
    if "run_macos_release_validation:" not in python:
        errors.append("ci-python.yml must expose its macOS representative lane")
    errors.extend(validate_pyside_scheduling(contents))
    if python.count("inputs.build_release_bundle") < 4:
        errors.append(
            "ci-python.yml must gate matrix selection, release jobs, bundle, and summary"
        )
    pyside_release = job_section(python, "pyside6_release")
    for required in (
        '--scenario "${{ matrix.id }}"',
        "contains(matrix.test_python_versions, '3.12')",
        "contains(matrix.test_python_versions, '3.13')",
    ):
        if required not in pyside_release:
            errors.append(
                "ci-python.yml release lanes must smoke-test each stable-ABI "
                f"wheel on every catalog interpreter: {required}"
            )
    release_bundle = job_section(python, "pyside6_release_bundle")
    for required in (
        "- pyside6_macos",
        "needs.pyside6_macos.result == 'success'",
    ):
        if required not in release_bundle:
            errors.append(
                f"ci-python.yml release bundle is missing macOS artifact dependency: {required}"
            )
    for job_id in ("pyside6_linux", "pyside6_windows"):
        compatibility_job = job_section(python, job_id)
        if "if: ${{ inputs.run_compatibility_validation }}" not in compatibility_job:
            errors.append(
                f"ci-python.yml {job_id} must honor run_compatibility_validation"
            )
        if "FLUENT_QT_BUILD_PYSIDE6_GALLERY=ON" not in compatibility_job:
            errors.append(
                f"ci-python.yml {job_id} must test the Gallery on the Qt 6.2 baseline"
            )
    macos_job = job_section(python, "pyside6_macos")
    spatial_job = job_section(python, "pyside6_spatial")
    for required in (
        "inputs.mode == 'full' && inputs.run_compatibility_validation",
        "-DFLUENT_QT_BUILD_SPATIAL=ON",
        "assert SPATIAL_AVAILABLE",
        "-L '^pyside$'",
        "-L '^pyside_native$'",
        "^test_pyside6_gallery_spatial_backdrop_native$",
        "--no-tests=error",
    ):
        if required not in spatial_job:
            errors.append(f"ci-python.yml optional Spatial validation is missing: {required}")
    if "if: ${{ inputs.run_macos_release_validation }}" not in macos_job:
        errors.append(
            "ci-python.yml pyside6_macos must honor run_macos_release_validation"
        )
    if "inputs.run_compatibility_validation" in macos_job:
        errors.append(
            "ci-python.yml pyside6_macos must remain independent of legacy compatibility lanes"
        )
    for required in (
        "actions: read",
        "name: Verify Python candidate platform coverage",
        ".github/scripts/verify-pyside-platform-artifacts.py",
        'verification_scope="release"',
        '--scope "$verification_scope"',
        ".github/scripts/select-pyside-release-matrix.py",
        ".github/scripts/assemble-pyside-release-bundle.py",
        "Prioritized representative scenarios:",
        "name: Test representative PySide6 bindings\n        if: ${{ runner.os != 'Linux' && matrix.extended_acceptance == true }}",
        "fluentqt-pyside6-qt624-cp310-linux-x64",
        "fluentqt-pyside6-qt624-cp310-windows-x64",
        "fluentqt-pyside6-qt693-cp311-abi3-macos-arm64",
        "name: PySide6 compatibility / Linux x64 / CPython 3.10 / Qt 6.2.4",
        "name: PySide6 compatibility / Windows x64 / CPython 3.10 / Qt 6.2.4",
        "name: PySide6 release / macOS ARM64 / CPython 3.11-3.13 abi3 / Qt 6.9.3",
        "name: Assemble canonical Python release bundle",
        "name: fluentqt-python-release-bundle",
        "Linux x64|linux|x64",
        "Linux ARM64|linux|arm64",
        "Windows x64|windows|x64",
        "Windows ARM64|windows|arm64",
        "macOS x64|macos|x64",
        "macOS ARM64|macos|arm64",
    ):
        if required not in python:
            errors.append(f"ci-python.yml is missing platform summary: {required}")
    for contract, expected_count in (
        ("Run extended installed-wheel acceptance", 1),
        ("name: Test stable-ABI wheel on every supported CPython", 2),
        (".github/scripts/smoke-pyside-wheel-interpreters.py", 2),
        ("update-environment: false", 4),
    ):
        actual_count = python.count(contract)
        if actual_count != expected_count:
            errors.append(
                f"ci-python.yml must contain {expected_count} occurrence(s) of "
                f"{contract!r}, found {actual_count}"
            )
    for forbidden in ("VCPKG_BINARY_SOURCES", "fluent_qt_ci_full_tests", "Library integration"):
        if forbidden in python:
            errors.append(f"ci-python.yml contains C++ matrix detail: {forbidden}")

    for required in (
        "workflow_call:",
        "source_ref:",
        "source_commit:",
        "package_set:",
        ".github/package-matrix.json",
        "name: fluentqt-desktop-package-${{ matrix.id }}",
        "name: fluentqt-desktop-release-candidate",
        ".github/scripts/assemble-desktop-release-candidate.py assemble",
        ".github/scripts/assemble-desktop-release-candidate.py verify",
        "for attempt in 1 2 3",
        "smoke-launch-macos-gallery.sh",
        'verify-packaged-gallery.py $package.FullName --expected-qt "${{ matrix.qt_version }}"',
        "smoke-installed-windows-gallery.ps1",
        "-RequireQt6SpatialRuntime",
        "runs-on: windows-11-arm",
        "name: fluentqt-desktop-package-windows-arm64-qt693",
        '-D "QT_HOST_PATH=$qtHost" -DFLUENT_QT_REQUIRE_INTERFACE_ZOOM=ON',
        "needs: [plan, package, windows_arm64_install, linux_debs, linux_rpms, arch]",
        "uses: ./.github/workflows/linux-debs.yml",
        "uses: ./.github/workflows/linux-rpms.yml",
        "uses: ./.github/workflows/arch-gallery.yml",
        "needs.linux_debs.result == 'success' && needs.linux_rpms.result == 'success' && needs.arch.result == 'success'",
        "pattern: arch-*-x86_64",
        "needs.windows_arm64_install.result == 'success'",
        "needs.plan.outputs.windows_arm64 == 'false' && needs.windows_arm64_install.result == 'skipped'",
        "id: upload-package",
        "continue-on-error: true",
        "name: Retry package artifact upload",
        "steps.upload-package.outcome == 'failure'",
        "compression-level: 0",
        "overwrite: true",
        "failure() && steps.upload-package.outcome != 'failure'",
        "timeout-minutes: 3",
        "diagnostics-desktop-release-${{ matrix.id }}-${{ github.run_attempt }}",
    ):
        if required not in desktop_candidate:
            errors.append(
                "desktop-release-candidate.yml is missing packaging contract: "
                f"{required}"
            )
    if "workflow_dispatch:" in desktop_candidate or "push:" in desktop_candidate:
        errors.append(
            "desktop-release-candidate.yml must remain reusable-only"
        )

    for required in (
        "name: Release Candidate",
        "branches:\n      - main",
        "workflow_dispatch:",
        "uses: ./.github/workflows/desktop-release-candidate.yml",
        "uses: ./.github/workflows/ci-python.yml",
        "build_release_bundle: true",
        "run_compatibility_validation: false",
        "run_macos_release_validation: true",
        "name: Release Candidate ready",
        "refs/tags/$tag^{tag}",
        "docs/releases/$tag.md",
        "name: fluentqt-desktop-release-candidate",
        "name: fluentqt-python-release-bundle",
        "name: fluentqt-release-candidate-receipt",
        ".github/scripts/assemble-desktop-release-candidate.py verify",
        ".source.ci_run_id == $run_id",
        "cancel-in-progress: true",
    ):
        if required not in release_candidate:
            errors.append(
                f"release-candidate.yml is missing promotion contract: {required}"
            )
    for forbidden in ("contents: write", "id-token: write", "gh release"):
        if forbidden in release_candidate:
            errors.append(
                f"release-candidate.yml may not publish external state: {forbidden}"
            )

    for required in (
        "workflow_dispatch:",
        "name: Publish to TestPyPI",
        "name: Publish to PyPI",
        "environment:\n      name: ${{ matrix.environment_name }}",
        "uses: pypa/gh-action-pypi-publish@<commit>",
        "name: fluentqt-python-release-bundle",
        "name: fluentqt-python-core-publish-candidate",
        "name: fluentqt-python-gallery-publish-candidate",
        "dist/fluentqt-*.whl",
        "dist/fluentqt_gallery-*.whl",
        ".github/scripts/verify-python-package-index.py",
        ".github/scripts/install-python-release-from-index.py",
        "attestations: true",
        "skip-existing: ${{ needs.preflight.outputs.stage == 'all' || needs.preflight.outputs.recovery == 'true' }}",
        "- all",
        "needs.preflight.outputs.stage == 'all'",
        "source_tag:",
        "SOURCE_TAG: ${{ inputs.source_tag }}",
        "source_run_id:",
        "SOURCE_RUN_ID: ${{ inputs.source_run_id }}",
        "source_run_attempt:",
        "SOURCE_RUN_ATTEMPT: ${{ inputs.source_run_attempt }}",
        "source_run_id and source_run_attempt are reserved for stage=all.",
        '"$candidate_name" == "Release"',
        '"$candidate_path" == ".github/workflows/release.yml"',
        '"$candidate_name" == "Release Candidate"',
        '"$candidate_path" == ".github/workflows/release-candidate.yml"',
        "source_ref: ${{ steps.resolve.outputs.source_ref }}",
        "source_tag is only valid for manual TestPyPI recovery.",
        "TestPyPI source_tag recovery requires a published stable GitHub Release.",
        "ref: ${{ needs.preflight.outputs.source_ref }}",
        "for discovery_attempt in {1..12}",
        "Release evidence is not fully visible yet; retrying in 10 seconds.",
        'candidate_name" != "CI full"',
        'candidate_path" != ".github/workflows/ci.yml"',
    ):
        if required not in python_release:
            errors.append(
                f"python-release.yml is missing publication contract: {required}"
            )
    smoke_anchor = "run: &verify_published_wheels |"
    smoke_alias = "run: *verify_published_wheels"
    smoke_order = [line.strip() for line in uncommented_workflow_lines(python_release)
                   if line.strip() in (smoke_anchor, smoke_alias)]
    if smoke_order != [smoke_anchor, smoke_alias]:
        errors.append("python-release.yml must define the wheel smoke anchor before its alias")
    smoke_tests = {}
    for index, step, run in (
        ("testpypi", "Install and smoke-test TestPyPI wheels", smoke_anchor),
        ("pypi", "Install and smoke-test public PyPI wheels", smoke_alias),
    ):
        verify_job = job_section(python_release, "verify_" + index)
        job_settings = uncommented_workflow_lines(verify_job.partition("    steps:")[0])
        if '      FLUENTQT_REQUIRE_CHART_TOOLS: "1"' not in job_settings:
            errors.append(f"python-release.yml must require ChartTools in verify_{index}")
        smoke = named_step_section(verify_job, step)
        lines = [line.strip() for line in uncommented_workflow_lines(smoke)]
        smoke_tests[index] = lines
        if f"VERIFY_INDEX: {index}" not in lines or run not in lines or any(
            line.startswith(("if:", "continue-on-error:")) for line in lines
        ):
            errors.append(f"python-release.yml must verify {index} wheels in its own environment")
    for command in (
        "index_args=(--index-url https://test.pypi.org/simple --no-deps)",
        "index_args=(--index-url https://pypi.org/simple)",
        '"$smoke_python" -m pip check',
        '"$smoke_python" bindings/pyside6/tests/test_wheel_smoke.py',
        '"$smoke_python" bindings/pyside6/gallery/tests/test_gallery_wheel_smoke.py --project-root .',
    ):
        if command not in smoke_tests["testpypi"]:
            errors.append(f"python-release.yml is missing published wheel validation: {command}")
    if "workflow_call:" in python_release:
        errors.append(
            "python-release.yml must remain a top-level Trusted Publisher workflow"
        )
    if python_release.count("id-token: write") != 2:
        errors.append(
            "python-release.yml must grant id-token: write to exactly two matrix publish jobs"
        )
    for required in (
        "actions: write",
        "name: Build Python release candidate",
        "uses: ./.github/workflows/ci-python.yml",
        "build_release_bundle: true",
        "run_macos_release_validation: true",
        "name: Resolve immutable release candidate",
        "name: fluentqt-desktop-release-candidate",
        "run-id: ${{ needs.preflight.outputs.candidate_run_id }}",
        "needs.preflight.outputs.promote_candidate == 'true'",
        "A manual stable publication must dispatch release.yml from $tag.",
        "name: Dispatch synchronized Python publication",
        'repos/$GITHUB_REPOSITORY/actions/workflows/python-release.yml/dispatches',
        "'inputs[stage]=all'",
        'source_run_id="$(jq -r',
        'source_run_attempt="$(jq -r',
        "SOURCE_RUN_ID: ${{ steps.candidate.outputs.source_run_id }}",
        "SOURCE_RUN_ATTEMPT: ${{ steps.candidate.outputs.source_run_attempt }}",
        '"inputs[source_run_id]=$SOURCE_RUN_ID"',
        '"inputs[source_run_attempt]=$SOURCE_RUN_ATTEMPT"',
        "--jq '.workflow_run_id'",
        "RUN_ID: ${{ steps.python_release.outputs.run_id }}",
        'gh api "repos/$GITHUB_REPOSITORY/actions/runs/$RUN_ID"',
    ):
        if required not in release:
            errors.append(f"release.yml is missing Python publication orchestration: {required}")
    stable_publish = job_section(release, "publish")
    for required in (
        "needs: [preflight, desktop_candidate, source-package, python_candidate]",
        "always()",
        "needs.desktop_candidate.result == 'skipped'",
        "needs.desktop_candidate.result == 'success'",
        "needs.source-package.result == 'success'",
        "needs.preflight.outputs.promote_candidate == 'true'",
        "needs.preflight.outputs.promote_candidate != 'true'",
        "needs.python_candidate.result == 'success'",
        ".github/scripts/assemble-desktop-release-candidate.py verify",
        "name: release-source",
    ):
        if required not in stable_publish:
            errors.append(
                "release.yml stable publish must promote or build a complete candidate: "
                f"{required}"
            )
    for required in (
        "find release-dist -maxdepth 1 -type f -print0 | LC_ALL=C sort -z",
        "python3 scripts/release/publish_github.py",
        "mapfile -d '' release_assets",
        '"${release_assets[@]}"',
    ):
        if required not in stable_publish:
            errors.append(
                f"release.yml is missing scoped release asset handling: {required}"
            )
    if "name: diagnostics-desktop-release-${{ matrix.id }}-${{ github.run_attempt }}" not in desktop_candidate:
        errors.append(
            "desktop-release-candidate.yml must keep diagnostics outside the candidate namespace"
        )
    for forbidden in (
        "name: release-diagnostics-${{ matrix.id }}",
        "release-dist/*",
    ):
        if forbidden in release:
            errors.append(
                f"release.yml may publish unintended release assets: {forbidden}"
            )
    if "id-token: write" in release:
        errors.append("release.yml must dispatch the top-level publisher, not receive OIDC")
    publisher_contracts = {
        "publish_testpypi": (
            "environment_name: testpypi",
            "environment_name: testpypi-gallery",
        ),
        "publish_pypi": (
            "environment_name: pypi",
            "environment_name: pypi-gallery",
        ),
    }
    for job_id, environments in publisher_contracts.items():
        section = job_section(python_release, job_id)
        if not section:
            errors.append(f"python-release.yml is missing job {job_id}")
            continue
        if "id-token: write" not in section:
            errors.append(f"{job_id} must receive the short-lived OIDC permission")
        for required in (
            "distribution: FluentQt",
            "distribution: FluentQt-Gallery",
            "candidate_artifact: fluentqt-python-core-publish-candidate",
            "candidate_artifact: fluentqt-python-gallery-publish-candidate",
            "name: ${{ matrix.candidate_artifact }}",
            "packages-dir: publisher-candidate/",
            *environments,
        ):
            if required not in section:
                errors.append(f"{job_id} is missing scoped publisher contract: {required}")
        for forbidden in ("actions/checkout", ".github/scripts/", "run:"):
            if forbidden in section:
                errors.append(
                    f"{job_id} must not execute repository code: {forbidden}"
                )
    for forbidden in (
        "PYPI_API_TOKEN",
        "TEST_PYPI_API_TOKEN",
        "secrets.PYPI",
        "password:",
    ):
        if forbidden in python_release:
            errors.append(
                f"python-release.yml must not use long-lived publishing credentials: {forbidden}"
            )

    return errors


def main() -> int:
    errors = validate_boundaries()
    if errors:
        for error in errors:
            print(f"error: {error}", file=sys.stderr)
        return 1
    print("Validated modular CI workflow boundaries.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
