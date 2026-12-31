# CodeBlock

> **Status:** Current guide

<!-- docs-nav:top:start -->
[Documentation](../README.md) › [Architecture](README.md) › Runtime contracts

[← Form state and validation](form-state.md) · [Contents](../SUMMARY.md) · [Architecture index](README.md) · [Spatial: compose existing widgets in depth →](spatial-view.md)
<!-- docs-nav:top:end -->

`fluent::textfields::CodeBlock` displays read-only source code. It combines the
existing Expander, Label, Button and ScrollView, with no editor or parsing-library
dependency. Include `<FluentQt/TextFields.h>` or `<FluentQt/FluentQt.h>`.

```cpp
using fluent::textfields::CodeBlock;
auto* code = new CodeBlock("auto answer = 42;", parent);
code->setLanguage("cpp");
code->setMaxVisibleLines(8);
```

```python
code = fluentqt.CodeBlock("answer = 42", parent)
code.setLanguage("python")
code.setMaxVisibleLines(8)
```

## Display and copy

The four code-specific properties are `code`, `language`, `wordWrap` and
`maxVisibleLines`. Wrapping is enabled by default; the default height limit is
16 rendered lines. Set the limit to `0` to fit the entire source. With wrapping
disabled, long lines scroll horizontally. The inherited Expander API controls
folding; CodeBlock starts expanded.

CodeBlock, DiffView and MarkdownView share the [code font preference](typography-resolution.md#component-font-precedence).
Changing the family or scale remeasures text without editing the source or
clearing existing diff review decisions.

CodeBlock, MarkdownView code fences and DiffView share syntax colors for C++,
Python, QML, HTML (`html` or `htm`), CSS (`css`) and JavaScript (`javascript`
or `js`). HTML highlighting covers tags, attributes and embedded `<style>`
and `<script>` blocks. CodeBlock displays the source as text and never executes it.

CodeBlock normalizes `c++` and `cxx` to `cpp`, `py` to `python`, and an empty
identifier, `text` or `plaintext` to `plain`.

Use `diff` or `patch` to display an existing unified diff. Both show a **Diff**
heading and highlight file headers, hunk headers and changed lines. Inside a
hunk, deleting the SQL comment `-- old` produces a red `--- old` line. The
language property and MarkdownView's `codeCopied` signal retain the chosen
identifier. To compare two source files, use `DiffView`. When loading both
texts, call `setTexts(original, modified)` to compute the diff once. Both
values are available when the change signals fire. Each side emits its
signal only if that text changed.

In **Gallery → Text fields → DiffView → Review individual changes**, press
F7 to move to the next change. `hunkPatch(index)` returns a patch for that
zero-based hunk against the original text. `copyHunk(index)` requests a
clipboard copy. `requestHunkDecision(index, accept)` emits
`hunkDecisionRequested`. The application decides whether to confirm with
`setHunkReviewState()`. The view never writes a file or changes either text.
Use `setLineAnnotation(line, text)` for a one-based modified line or pass
`true` as the third argument for an original line. An empty note clears it.
Reviews and notes survive layout changes and reset when either text changes.

Other identifiers display plain text. High contrast uses the theme's primary
text color and keeps all patch prefixes visible without colored backgrounds.

Source lines use separate Qt text blocks with zero paragraph margins. The
renderer caches a bounded set of width measurements and draws only the exposed
text region during scrolling and expansion. Label still owns native selection,
keyboard input and accessibility; the same measured rows determine wrapping and
the visible-line limit. Theme, font and source changes invalidate the cache.

The header copy button and `copy()` copy the original source. A selected passage
can be copied with the standard keyboard shortcut or context menu. Tabs, CRLF,
repeated spaces and real zero-width characters survive copying; synthetic wrap
opportunities do not enter the clipboard. Source is always escaped before it is
rendered, including unknown languages.

`copyFinished(bool success)` reports completion of a copy attempt. Desktop builds
use Qt's clipboard. WebAssembly uses the browser clipboard promise, so failure is
reported when clipboard permission or the required user gesture is unavailable.
Destroying the component cancels its completion callback. The library provides
brief button feedback; applications can connect the signal for additional feedback.

## Gallery and bindings

C++, PySide6 and WebAssembly run the same native renderer and source-selection
mapping. `GalleryCodeBlock` adds source-language, key/full-example and file
selection around the public component. These Gallery catalog concerns are not
part of CodeBlock's API.

Gallery's `code-block` route demonstrates selection, copying, folding, bounded
scrolling with a wrap toggle and a unified diff. Gallery source panels also reuse CodeBlock, with
unlimited visible lines and an initially collapsed state.
To inspect a complete HTML document, open **Plugins → WebBridge → WebView**,
expand **Source code** under **Explore a travel journal**, and select **HTML**.

<!-- docs-nav:bottom:start -->
---
[← Form state and validation](form-state.md) · [Contents](../SUMMARY.md) · [Architecture index](README.md) · [Spatial: compose existing widgets in depth →](spatial-view.md)
<!-- docs-nav:bottom:end -->
