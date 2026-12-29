#!/usr/bin/env python3
"""Check type discovery in the installed-header API index."""

import unittest
import xml.etree.ElementTree as ET
import copy
import html
import hashlib
import json
import os
import io
import re
import sys
from contextlib import redirect_stdout
import struct
import zlib
from html.parser import HTMLParser
import posixpath
from urllib.parse import urlsplit, unquote
from pathlib import Path
import tempfile
from unittest.mock import patch

from generate_api_reference import _declarations, _property_reference
from generate_api_reference import generate_reference, _encoded
import generate_api_reference
import component_docs
import release_pages
import component_inventory
import generate_component_previews as previews
import generate_localized_site
import generate_playgrounds
import docs_i18n
from api_sections import localized_description, reference_headers, reference_path
from public_api import resolve_type
from documentation_guides import guides, guide_path, guide_ui
from site_locales import LOCALE_KEYS, LOCALES
from test_public_api import PublicApiTest
from test_documentation_claims import DocumentationClaimsTest


class PlaygroundGenerationTest(unittest.TestCase):
    def test_generation_preserves_unchanged_build_inputs_and_uses_utf8_lf(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            descriptor = root / 'component.json'
            factory = root / 'factory.cpp'
            content = {descriptor: '{"label": "\u521d\u59cb\u793a\u4f8b"}\n', factory: '// factory\n'}
            with patch.object(generate_playgrounds, 'outputs', return_value=content), \
                    patch.object(sys, 'argv', ['generate_playgrounds']):
                generate_playgrounds.main()
                for path, text in content.items():
                    self.assertEqual(path.read_bytes(), text.encode('utf-8'))
                    os.utime(path, ns=(1_600_000_000_000_000_000, 1_600_000_000_000_000_000))
                stamps = {path: path.stat().st_mtime_ns for path in content}
                generate_playgrounds.main()
                self.assertEqual({path: path.stat().st_mtime_ns for path in content}, stamps)
                content[descriptor] = '{"label": "Updated"}\n'
                generate_playgrounds.main()
                self.assertEqual(descriptor.read_bytes(), content[descriptor].encode('utf-8'))
                self.assertNotEqual(descriptor.stat().st_mtime_ns, stamps[descriptor])
                self.assertEqual(factory.stat().st_mtime_ns, stamps[factory])

    def test_check_rejects_noncanonical_line_endings_without_rewriting(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            path = root / 'factory.cpp'
            path.write_bytes(b'// factory\r\n')
            with patch.object(generate_playgrounds, 'ROOT', root), \
                    patch.object(generate_playgrounds, 'outputs', return_value={path: '// factory\n'}), \
                    patch.object(sys, 'argv', ['generate_playgrounds', '--check']):
                with self.assertRaisesRegex(SystemExit, 'Stale playground assets'):
                    generate_playgrounds.main()
                self.assertEqual(path.read_bytes(), b'// factory\r\n')


class PublicTypeDiscoveryTest(unittest.TestCase):
    def test_forward_declarations_are_independent_of_namespace_formatting(self):
        compact = "namespace fluent::basicinput { class Button; }\nclass LineEdit {};\n"
        expanded = "namespace fluent::basicinput {\nclass Button;\n}\nclass LineEdit {};\n"
        self.assertEqual(_declarations(compact), ["LineEdit"])
        self.assertEqual(_declarations(expanded), ["LineEdit"])

    def test_definitions_keep_exports_inheritance_and_multiline_bases(self):
        source = """
class FLUENTQT_EXPORT LineEdit final
    : public QLineEdit, public FluentElement
{
};
struct BackdropState {
};
class ScrollBar;
"""
        self.assertEqual(_declarations(source), ["LineEdit", "BackdropState"])

    def test_opaque_enums_are_not_reported_as_definitions(self):
        source = """
enum class Forward : int;
enum class BackdropEffect {
    Solid, Mica, Acrylic
};
enum Alignment { Left, Right };
"""
        self.assertEqual(_declarations(source), ["BackdropEffect", "Alignment"])


class PropertyReferenceTest(unittest.TestCase):
    def test_changed_public_header_refreshes_catalog_without_rendering_or_native_capture(self):
        root = generate_api_reference.ROOT
        (root / 'build').mkdir(exist_ok=True)
        header = root / 'src/components/basicinput/Button.h'
        read_text = Path.read_text
        marker = 'Automatically regenerated header summary.'

        def edited(path, *args, **kwargs):
            text = read_text(path, *args, **kwargs)
            return re.sub(r'(@brief[^\n]*)', r'\1 ' + marker, text, count=1) if path == header else text

        with tempfile.TemporaryDirectory(dir=root / 'build') as directory, redirect_stdout(io.StringIO()):
            output = Path(directory) / 'catalog.json'
            with patch.object(generate_api_reference, 'OUTPUT', output):
                with patch.object(sys, 'argv', ['generator', '--catalog-only']):
                    self.assertEqual(generate_api_reference.main(), 0)
                with patch.object(Path, 'read_text', edited), \
                     patch.object(component_docs, 'generated_outputs', side_effect=AssertionError('catalog-only renders no pages')), \
                     patch.object(previews, 'validated_manifest', side_effect=AssertionError('catalog generation needs no native captures')):
                    with patch.object(sys, 'argv', ['generator', '--check']):
                        self.assertEqual(generate_api_reference.main(), 1)
                    with patch.object(sys, 'argv', ['generator', '--catalog-only']):
                        self.assertEqual(generate_api_reference.main(), 0)
                    self.assertIn(marker, output.read_text(encoding='utf-8'))
                    with patch.object(sys, 'argv', ['generator', '--check']):
                        self.assertEqual(generate_api_reference.main(), 0)

    def test_uses_reader_comment_and_preserves_translations(self):
        source = '''
Q_PROPERTY(qreal zoom READ zoom WRITE setZoom NOTIFY zoomChanged)
Q_PROPERTY(Backend activeBackend READ activeBackend NOTIFY rendererChanged)
Q_PROPERTY(int undocumented READ undocumented)
/** @brief Scene zoom; default 1.
 * Applies to every surface.
 * zh_CN: 场景倍率，默认 1。
 * 作用于所有表面。 */
qreal zoom() const;
/** @brief Setter detail is not the property description. */
void setZoom(qreal value);
/** @brief Actual backend. zh_CN: 实际后端。 */
Backend activeBackend() const;
int undocumented() const;
'''
        properties = _property_reference(source)
        self.assertEqual([entry["name"] for entry in properties], ["zoom", "activeBackend"])
        self.assertEqual(properties[0]["description"], {
            "en": "Scene zoom; default 1. Applies to every surface.",
            "zh": "场景倍率，默认 1。 作用于所有表面。",
        })
        self.assertFalse(properties[0]["read_only"])
        self.assertTrue(properties[1]["read_only"])


class VisualDocumentationTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.catalog = generate_reference()
        cls.documents = component_docs.collect(cls.catalog)
        cls.outputs = component_docs.generated_outputs(cls.documents)

    def test_published_catalog_omits_generation_only_members(self):
        published = json.loads(_encoded(self.catalog))
        self.assertNotIn('types', published)
        self.assertTrue(self.catalog['types'])
        self.assertEqual(published['components'], self.catalog['components'])
        self.assertEqual(published['public_headers'], self.catalog['public_headers'])

    def test_web_view_has_portable_gallery_examples_but_no_python_binding(self):
        doc = next(d for d in self.documents if d['id'] == 'web-view')
        component = doc['component']
        self.assertEqual(component['cpp']['target'], 'FluentQt::WebBridge')
        self.assertEqual(component['cpp']['build_option'], 'FLUENT_QT_BUILD_WEB_BRIDGE=ON')
        self.assertIsNone(component['python'])
        self.assertEqual(component['sample_count'], 3)
        self.assertTrue(component['gallery']['url'].endswith('?route=web-view'))
        self.assertNotIn('web-view', generate_playgrounds.descriptors())
        example = doc['examples'][0]
        self.assertEqual(example['sample'], 'web-view-page')
        article = component_docs.ROOT / 'app/view/widgets/samples/webbridge/index.html'
        self.assertEqual(example['html'].strip(), article.read_text(encoding='utf-8').strip())
        self.assertLessEqual(len(example['cpp'].splitlines()), 30)
        for marker in ('<!-- fluent:begin -->', '<!-- fluent:end -->'):
            self.assertIn(marker, example['cpp'])
            self.assertEqual(example['html'].count(marker), 1)
        self.assertNotIn('WebViewSample', example['cpp'])
        self.assertIn('QTextBrowser', example['python'])
        for kind in ('cpp', 'python'):
            self.assertEqual(component_docs.example_source(example, component, kind), example[kind].strip())
        for language in LOCALE_KEYS:
            page = self.outputs[component_docs.detail_path('web-view', language)]
            self.assertNotIn('fluentqt.webbridge', page)
            self.assertIn('setHtml', page)
            self.assertIn('QTextBrowser', page)
            self.assertIn('aria-controls="example-0-html"', page)
            self.assertIn(f'<code>{html.escape(example["html"])}</code>', page)

    def test_committed_catalog_does_not_depend_on_captured_images(self):
        with tempfile.TemporaryDirectory() as directory, \
             patch.object(previews, 'MANIFEST', Path(directory) / 'missing.json'):
            placeholders = previews.available_previews()
        self.assertTrue(all(not image['sha256'] for image in placeholders['images']))
        catalog = generate_reference()
        component_docs.collect(catalog, placeholders)
        self.assertEqual(_encoded(catalog), _encoded(self.catalog))
        preview = {c['id']: c for c in catalog['components']}['button']['documentation']['preview']
        self.assertEqual(set(preview['light']), {'url'})

    def test_catalog_links_each_document_to_real_native_images(self):
        entries = {c['id']: c for c in self.catalog['components']}
        for name in ('button', 'checkbox'):
            doc = entries[name]['documentation']
            self.assertEqual(set(doc['urls']), {'en', 'zh'})
            self.assertTrue(doc['preview']['light']['url'].endswith('.png'))
            self.assertNotIn('control_images', doc['preview']['light']['url'])
            self.assertTrue(doc['description']['zh'])

    def test_navigation_icon_reuses_a_small_native_resolution_asset(self):
        data = component_docs.site_icon()
        self.assertEqual(data[:8], b'\x89PNG\r\n\x1a\n')
        self.assertEqual(struct.unpack_from('>2I', data, 16), (64, 64))
        self.assertLess(len(data), 10_000)

    def test_unreleased_notices_reach_components_guides_and_header_references(self):
        data = json.loads(json.dumps(release_pages.load_history()))
        data['unreleased']['groups'] = [{'scope': 'uilib',
            'related': ['font-icon', 'foundation-iconography'],
            'headers': ['src/components/particles/ParticlesSession.h']}]
        data['versions'] = [item for item in data['versions'] if item['status'] != 'candidate']
        with patch.object(release_pages, 'load_history', return_value=data):
            outputs = component_docs.generated_outputs(self.documents)
        for loc in LOCALES:
            prefix = loc.url_prefix
            for route in ('font-icon', 'foundation-iconography', 'reference/particles-session'):
                page = outputs[f'{prefix}api/{route}/index.html']
                self.assertIn('class="document-version-note"', page)
                self.assertRegex(page, r'releases/\?change=[^"<>]+#unreleased')
            for route in ('checkbox', 'releases', 'roadmap'):
                self.assertNotIn('class="document-version-note"', outputs[f'{prefix}api/{route}/index.html'])

    def test_retired_roadmap_urls_forward_to_releases_in_their_language(self):
        outputs = self.outputs
        for loc in LOCALES:
            prefix, lang = loc.url_prefix, loc.html_lang
            page = outputs[f'{prefix}api/roadmap/index.html']
            self.assertIn(f'<html lang="{lang}">', page)
            self.assertIn('<meta http-equiv="refresh" content="0; url=../releases/">', page)
            self.assertIn('<a href="../releases/">', page)
            self.assertIn(f'<link rel="canonical" href="{generate_localized_site.BASE_URL}{prefix}api/releases/">', page)
            # A redirect that also says noindex gives search engines two conflicting signals.
            self.assertNotIn('noindex', page)

    def test_every_catalog_component_has_bilingual_visual_documentation(self):
        documents = {doc['id']: doc for doc in self.documents}
        self.assertEqual(set(documents), {c['id'] for c in self.catalog['components']})
        outputs = self.outputs
        for component in self.catalog['components']:
            doc = documents[component['id']]
            self.assertTrue(doc['api'], component['id'])
            for preview in doc['previews']:
                self.assertEqual(set(preview['images']), {'light', 'dark'})
            for language in LOCALE_KEYS:
                page = outputs[component_docs.detail_path(component['id'], language)]
                self.assertIn('data-component="' + component['id'] + '"', page)
                self.assertIn('data-kind="component"', page)
                self.assertNotIn('reference-kind', page)
            for example in doc['examples']:
                self.assertTrue(example['cpp'].strip())
                self.assertTrue(example['python'].strip())

    def test_document_pages_have_code_but_no_download_or_build_sections(self):
        outputs = self.outputs
        for doc in self.documents:
            page = outputs[component_docs.detail_path(doc['id'], 'en')]
            self.assertNotIn('class="run-instructions"', page)
            self.assertNotIn(' download', page)
            self.assertNotIn('class="imports"', page)
            for example in doc['examples']:
                folder = 'api/examples/' + example['sample'] + '/'
                self.assertIn(html.escape(example['cpp'].strip(), quote=True), page)
                self.assertIn(html.escape(example['python'].strip(), quote=True), page)
                self.assertNotIn(folder + 'example.cpp', outputs)
                self.assertNotIn(folder + 'example.py', outputs)
                self.assertNotIn(folder + 'CMakeLists.txt', outputs)

    def test_new_catalog_entries_require_editorial_coverage(self):
        catalog = component_inventory.catalog()
        catalog['components'].append({**catalog['components'][0], 'id': 'missing-guide'})
        with patch.object(component_inventory, 'catalog', return_value=catalog):
            with self.assertRaisesRegex(ValueError, 'translations differ'):
                component_inventory.config()

    def test_bilingual_static_pages_include_code_without_wasm_embedding(self):
        outputs = self.outputs
        for component in ('button', 'checkbox'):
            for language in LOCALE_KEYS:
                page = outputs[component_docs.detail_path(component, language)]
                self.assertIn('role="tabpanel"', page)
                self.assertIn('PySide6', page)
                self.assertIn('<pre', page)
                self.assertNotIn('<iframe', page)
                self.assertNotIn('.wasm', page)
                self.assertIn('data-directory-search', page)
        self.assertIn('status = fluentqt.Label', outputs['api/checkbox/index.html'])
        self.assertIn('auto* status = new Label', outputs['api/checkbox/index.html'])
        self.assertFalse(any(path.startswith('api/examples/') for path in outputs))

    def test_prose_and_source_are_html_escaped(self):
        doc = copy.deepcopy(self.documents[0])
        doc['description']['en'] = '<script>untrusted()</script>'
        rendered = component_docs.render_document(doc, self.documents, 'en')
        self.assertNotIn('<script>untrusted()</script>', rendered)
        self.assertIn('&lt;script&gt;untrusted()', rendered)

    def test_guide_search_keeps_names_but_only_the_readers_description(self):
        foundation = next(g for g in guides() if g['id'] == 'foundation')
        for locale in LOCALES:
            with self.subTest(language=locale.key):
                button = self.outputs[component_docs.detail_path('button', locale.key)]
                entries = re.findall(r'data-kind="guide" data-search="([^"]+)"', button)
                terms = next(html.unescape(entry) for entry in entries if entry.startswith('foundation '))
                for name in foundation['name'].values():
                    self.assertIn(name.lower(), terms)
                for language, description in foundation['description'].items():
                    self.assertEqual(description.lower() in terms, language == locale.key)

    def test_python_only_ownership_docs_use_the_page_language(self):
        english = 'Install content that becomes parentless when released.'
        for locale in LOCALES:
            with self.subTest(language=locale.key):
                page = self.outputs[component_docs.detail_path('drawer-view', locale.key)]
                member = re.search(r'<code>setBorrowedContentWidget\(widget\)</code></a></dt><dd><p>([^<]+)</p>', page)
                self.assertIsNotNone(member)
                expected = english if locale.key == 'en' else docs_i18n.api_locale(locale.key)[docs_i18n.text_key(english)]
                self.assertEqual(html.unescape(member[1]), expected)
                self.assertEqual(expected == english, locale.key == 'en')

    def test_playground_is_opt_in_and_keeps_bilingual_static_examples(self):
        documents = {doc['id']: doc for doc in self.documents}
        for language, label in (('en', 'Property preview'), ('zh', '属性动态预览')) :
            button = component_docs.render_document(documents['button'], self.documents, language)
            checkbox = component_docs.render_document(documents['checkbox'], self.documents, language)
            self.assertIn('data-component="button" data-playground', button)
            self.assertIn('aria-controls="playground-popover"', button)
            self.assertIn(f'aria-label="{label}"', button)
            self.assertEqual(button.count('data-playground-toggle'), 1)
            self.assertNotIn('id="playground-inspector"', button)
            self.assertNotIn('id="playground-code-cpp"', button)
            self.assertNotIn('data-playground-result', button)
            self.assertIn('data-playground-script=', button)
            self.assertNotRegex(button, r'<script[^>]*\ssrc="[^"]*playground\.js')
            self.assertIn('data-playground-toggle', checkbox)
            self.assertNotIn('id="playground-inspector"', checkbox)
            for page in (button, checkbox):
                self.assertIn('data-sample=', page)
                self.assertIn('role="tabpanel"', page)
                self.assertNotIn('<iframe', page)

    def test_playgrounds_cover_every_component_with_cpp_and_python_apis(self):
        assets = component_docs.ROOT / "app/assets/playgrounds"
        specs = json.loads((assets / "components.json").read_text(encoding="utf-8"))
        routes = {spec['component'] for spec in specs} | {'button'}
        # Playground exports instantiate both SDK types. Portable Gallery demos
        # are independent of the SDK and must never invent a Python class.
        native_only = {c['id'] for c in self.catalog['components'] if c['python'] is None}
        self.assertEqual(native_only, {'web-view'})
        self.assertEqual(routes, {c['id'] for c in self.catalog['components']} - native_only)
        with tempfile.TemporaryDirectory() as directory:
            output = Path(directory)
            generate_playgrounds.write_resources(output)
            self.assertEqual({p.stem for p in output.glob('*.json')}, routes - {'button'})
            qrc = ET.parse(output / 'playground_resources.qrc')
            self.assertEqual({node.text for node in qrc.iter('file')}, {r + '.json' for r in routes - {'button'}})
            for route in routes - {'button'}:
                self.assertEqual(json.loads((output / (route + '.json')).read_text(encoding='utf-8')),
                                 generate_playgrounds.descriptors()[route])
        for spec in specs:
            generated = generate_playgrounds.descriptors()[spec['component']]
            self.assertEqual(generated['recipe'], spec['recipe'])
            self.assertEqual(generated['properties'], spec['properties'])
            self.assertIn('%PARENT%', spec['recipe']['cpp']['setup'])
            self.assertIn('%PARENT%', spec['recipe']['python']['setup'])

    def test_document_navigation_keeps_catalog_coverage_without_an_index_page(self):
        outputs = self.outputs
        for path in ('zh-CN/api/button/index.html', 'zh-CN/api/checkbox/index.html'):
            self.assertIn('class="documentation-header"', outputs[path])
            self.assertIn('data-shell-link="home"', outputs[path])
            self.assertIn('data-shell-link="components"', outputs[path])
            self.assertNotIn('data-shell-link="version"', outputs[path])
            self.assertNotIn('data-shell-link="gallery"', outputs[path])
            self.assertNotIn('documentation-tools', outputs[path])
            self.assertNotIn('data-theme-toggle', outputs[path])
        chinese = outputs['zh-CN/api/button/index.html']
        self.assertIn('data-shell-link="home" href="../../"', chinese)
        self.assertIn('data-runtime-url="../../../gallery/"', chinese)
        self.assertIn('data-retry-live hidden', chinese)
        self.assertNotIn('data-start-live', chinese)
        self.assertNotIn('capture-label', chinese)
        self.assertNotIn('data-stop-live', chinese)
        self.assertNotIn('<iframe', chinese)
        self.assertEqual(chinese.count('data-kind="component"'), len(self.catalog['components']))
        self.assertEqual(chinese.count('data-kind="reference"'), len(reference_headers(self.catalog)))
        self.assertEqual(chinese.count('data-kind="guide"'), len(guides()))
        self.assertIn('fluent-qt-theme', chinese)
        self.assertNotIn('class="gallery-link"', chinese)
        self.assertIn('location.replace(target.href)', outputs['api/index.html'])
        self.assertIn('location.replace(target.href)', outputs['zh-CN/api/index.html'])
        self.assertNotIn('api-card', outputs['api/index.html'])
        self.assertNotIn('catalog.json', outputs['api/index.html'])

    def test_foundations_and_nonvisual_api_are_real_local_documents(self):
        outputs = self.outputs
        for loc in LOCALES:
            self.assertIn('location.replace(target.href)', outputs[f'{loc.url_prefix}api/index.html'])
        for language in LOCALE_KEYS:
            for guide in guides():
                page = outputs[guide_path(guide['id'], language)]
                self.assertIn(html.escape(guide['name'][language]), page)
                self.assertIn(html.escape(guide['description'][language]), page)
                self.assertIn('class="guide-section"', page)
                self.assertNotIn('data-runtime-url', page)
                self.assertNotIn('class="preview"', page)
        for language in LOCALE_KEYS:
            for reference in reference_headers(self.catalog):
                page = outputs[reference_path(reference['source'], language)]
                self.assertIn('data-api-member', page)
                self.assertIn('data-api-filter', page)
        button = outputs['zh-CN/api/button/index.html']
        for member in ('setIconGlyph', 'fluentStyleChanged', 'ButtonStyle', 'anchors()', 'setTheme('):
            self.assertIn(member, button)
        self.assertIn('qpushbutton.html', button)
        self.assertIn('setBorrowedEditor', outputs['zh-CN/api/field/index.html'])
        ja_button = outputs['ja/api/button/index.html']
        ja_ui = guide_ui('ja')
        ja_title = docs_i18n.display_component_title('Button', docs_i18n.component_locale('ja')['button']['name'], 'ja')
        self.assertIn('<html lang="ja"', ja_button)
        self.assertIn(f'<h1>{html.escape(ja_title)}</h1>', ja_button)
        self.assertIn(html.escape(ja_ui['propertyPreview']), ja_button)
        self.assertIn(html.escape(ja_ui['apiGroups']['properties']), ja_button)
        self.assertIn('data-playground-i18n="../../../api/playground-i18n/ja.json?v=', ja_button)

    def test_reference_pages_lead_with_their_namesake_type(self):
        outputs = self.outputs
        for name, helper in (('fluent::charts::ChartModel', 'fluent::charts::ChartData'),
                             ('fluent::diagnostics::Inspector', 'fluent::diagnostics::InspectorOptions')):
            record, other = resolve_type(name), resolve_type(helper)
            for language in LOCALE_KEYS:
                page = outputs[reference_path(record['source'], language)]
                heading = page.split('<header class="document-heading">', 1)[1].split('</header>', 1)[0]
                self.assertIn(html.escape(localized_description(record, language)), heading)
                self.assertNotIn(html.escape(localized_description(other, language)), heading)
                self.assertIn(html.escape(localized_description(other, language)), page)

    def test_generated_document_links_and_member_anchors_resolve(self):
        class Links(HTMLParser):
            def __init__(self, text):
                super().__init__(); self.ids = []; self.links = []; self.feed(text)

            def handle_starttag(self, tag, attrs):
                values = dict(attrs)
                if values.get('id'):
                    self.ids.append(values['id'])
                if tag == 'a' and values.get('href'):
                    self.links.append(values['href'])

        homepage = {locale.output_relative for locale in generate_localized_site.LOCALES}
        outputs = self.outputs
        parsed = {path: Links(text) for path, text in outputs.items() if path.endswith('.html')}
        for path, page in parsed.items():
            self.assertEqual(len(page.ids), len(set(page.ids)), 'Duplicate member anchor in ' + path)
            for href in page.links:
                url = urlsplit(href)
                if url.scheme or url.netloc:
                    continue
                target = posixpath.normpath(posixpath.join(posixpath.dirname(path), unquote(url.path))) if url.path else path
                if url.path.endswith('/'):
                    target = posixpath.normpath(target + '/index.html')
                if target in parsed and url.fragment:
                    self.assertIn(unquote(url.fragment), parsed[target].ids, f'{path}: {href}')
                elif target not in parsed and target not in homepage:
                    self.assertTrue((component_docs.SITE / target).is_file() or (component_docs.SITE / target).is_dir(), f'{path}: {href}')

    def test_no_cross_locale_doc_link_leaks(self):
        class Anchors(HTMLParser):
            def __init__(self, text):
                super().__init__(); self.links = []; self.feed(text)

            def handle_starttag(self, tag, attrs):
                values = dict(attrs)
                if tag == 'a' and values.get('href'):
                    self.links.append(values['href'])

        non_en_prefixes = [loc.url_prefix for loc in LOCALES if loc.url_prefix]
        for path, text in self.outputs.items():
            if not path.endswith('.html') or path.endswith('api/index.html'):
                continue
            loc = next((item for item in LOCALES if item.url_prefix and path.startswith(item.url_prefix)), LOCALES[0])
            for href in Anchors(text).links:
                url = urlsplit(href)
                if url.scheme or url.netloc or not url.path:
                    continue
                target = posixpath.normpath(posixpath.join(posixpath.dirname(path), unquote(url.path)))
                if url.path.endswith('/'):
                    target = posixpath.normpath(target + '/index.html')
                if loc.url_prefix:
                    self.assertTrue(target.startswith(loc.url_prefix), f'{path} leaked out of {loc.key}: {href} -> {target}')
                else:
                    for foreign in non_en_prefixes:
                        self.assertFalse(target.startswith(foreign), f'{path} leaked into {foreign}: {href} -> {target}')

    def test_docs_locales_and_playground_i18n_are_complete(self):
        docs_i18n.validate_docs_locales(self.documents, self.catalog)
        for language in docs_i18n.EXTRA_LOCALE_KEYS:
            key = f'api/playground-i18n/{language}.json'
            self.assertIn(key, self.outputs)
            payload = json.loads(self.outputs[key].decode('utf-8'))
            self.assertEqual(set(payload), {'ui', 'options', 'strings'})
            self.assertTrue(payload['ui'])
            self.assertTrue(payload['options'])
            self.assertTrue(payload['strings'])


def png(width=4, height=2):
    def chunk(kind, data):
        return struct.pack('>I', len(data)) + kind + data + struct.pack('>I', zlib.crc32(kind + data))
    rows = b''.join(b'\0' + b'\xf9\xf9\xf9' * width for _ in range(height))
    return (b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', width, height, 8, 2, 0, 0, 0))
            + chunk(b'IDAT', zlib.compress(rows)) + chunk(b'IEND', b''))


class PreviewManifestTest(unittest.TestCase):
    """Publication needs current captures; local drafts reuse or replace them."""

    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        root = Path(temporary.name)
        assets = root / 'site/assets/component-previews'
        self.images = []
        for theme in ('light', 'dark'):
            path = previews.preview_path('button', 'styles', theme)
            (root / 'site' / path).parent.mkdir(parents=True, exist_ok=True)
            (root / 'site' / path).write_bytes(png())
            self.images.append({'component': 'button', 'state': 'styles', 'theme': theme, 'path': path,
                                'sha256': hashlib.sha256(png()).hexdigest(), 'pixel_size': [4, 2],
                                'logical_size': [2, 1], 'background': '#f9f9f9'})
        self.manifest = assets / 'manifest.json'
        self.write_manifest()
        recipe = [{'id': 'button', 'previews': [{'id': 'styles', 'sample': 'styles'}]}]
        for name, value in (('ROOT', root), ('ASSETS', assets), ('MANIFEST', self.manifest)):
            self.start(patch.object(previews, name, value))
        self.start(patch.object(previews, 'config', return_value=recipe))
        self.digest = self.start(patch.object(previews, 'capture_digest', return_value='current'))

    def start(self, patcher):
        self.addCleanup(patcher.stop)
        return patcher.start()

    def write_manifest(self):
        self.manifest.write_text(json.dumps({'input_digest': 'current', 'images': self.images,
                                            'capture_settings': previews.capture_settings()}), encoding='utf-8')

    def test_different_capture_environment_is_not_reused(self):
        previews.validated_manifest()
        with patch.dict(os.environ, {'QT_SCALE_FACTOR': '17'}):
            with self.assertRaisesRegex(ValueError, 'stale'):
                previews.validated_manifest()

    def test_image_viewer_recipe_reaches_native_capture_size(self):
        recipe = next(c for c in component_inventory.config() if c['id'] == 'image-viewer')
        executable = previews.ROOT / 'gallery.exe'
        executable.write_bytes(b'fixture executable')
        commands = []

        def capture(command, _log):
            commands.append(command)
            Path(command[command.index('--snapshot') + 1]).write_bytes(png())
            Path(command[command.index('--report') + 1]).write_text(json.dumps({
                'status': 'ok', 'environment': {'platform_plugin': 'windows',
                    'qt_version': os.environ.get('QT_VERSION', '6.9.3'), 'device_pixel_ratio': 1,
                    'font': 'fixture', 'locale': 'en_US'},
                'artifacts': {'snapshot': {'target': 'gallerySamplePreviewWidget'}},
            }), encoding='utf-8')
            return True

        with patch.object(previews, 'config', return_value=[recipe]), \
             patch.object(previews, 'run_capture', side_effect=capture), \
             patch.object(previews.subprocess, 'check_output', return_value='fixture'), \
             patch.object(sys, 'argv', ['capture', '--executable', str(executable)]), \
             patch.object(sys, 'path', [str(component_inventory.ROOT / 'tools/dev'), *sys.path]), \
             redirect_stdout(io.StringIO()):
            previews.main()
        self.assertEqual(len(commands), 2)
        self.assertEqual({command[command.index('--theme') + 1] for command in commands}, {'light', 'dark'})
        for command in commands:
            self.assertEqual(command[command.index('--route') + 1], 'image-viewer')
            self.assertEqual(command[command.index('--sample') + 1], 'image-viewer-basic')
            # 920x460 clips the real 349 px sample below the Gallery heading.
            self.assertEqual(command[command.index('--size') + 1], '920x640')

    def test_publication_rejects_changed_bytes_and_stale_inputs(self):
        previews.validated_manifest()
        self.digest.return_value = 'changed'
        with self.assertRaisesRegex(ValueError, 'stale'):
            previews.validated_manifest()
        self.digest.return_value = 'current'
        self.images[0]['sha256'] = '0' * 64
        self.write_manifest()
        with self.assertRaisesRegex(ValueError, 'does not match'):
            previews.validated_manifest()

    def test_drafts_reuse_stale_images_and_replace_unusable_ones(self):
        self.digest.return_value = 'changed'
        draft = previews.available_previews()
        self.assertEqual([image['sha256'] for image in draft['images']], [i['sha256'] for i in self.images])
        self.assertIn('stale', draft['notice'])
        (previews.ROOT / 'site' / self.images[1]['path']).write_bytes(b'not the captured image')
        dark = previews.available_previews()['images'][1]
        self.assertEqual((dark['sha256'], dark['path'], dark['background']), ('', self.images[1]['path'], '#3d3d3d'))
        self.manifest.unlink()
        draft = previews.available_previews()
        self.assertTrue(all(not image['sha256'] for image in draft['images']))
        self.assertIn('2 placeholders', draft['notice'])


if __name__ == "__main__":
    unittest.main()
