(function (page, theme, preview) {
  "use strict";
  let ready = false;
  const root = document.documentElement;
  document.addEventListener("contextmenu", event => event.preventDefault(), true);
  function apply(t) {
    const scaled = Number(t.css.zoom) !== 1;
    const wasScaled = root.hasAttribute("data-scaled");
    const previous = wasScaled ? document.body : document.scrollingElement;
    const switchScroller = document.body && previous && scaled !== wasScaled;
    const scroll = switchScroller ? previous.scrollTop : 0;
    // Chromium retains a prior window offset even when root overflow is hidden.
    if (switchScroller) previous.scrollTop = 0;
    for (const key of Object.keys(t.css)) root.style.setProperty("--fluent-" + key, t.css[key]);
    root.style.colorScheme = t.dark ? "dark" : "light";
    root.dataset.contrast = t.contrast;
    root.dataset.motion = t.motion;
    root.toggleAttribute("data-scaled", scaled);
    if (switchScroller)
      (scaled ? document.body : document.scrollingElement).scrollTop = scroll;
    root.dir = t.direction;
    window.dispatchEvent(new Event("fluentthemechange"));
  }
  // Post one-way events through webview 0.12's transport. No pending RPC promises survive a reload.
  function send(type, json) {
    // Only internal event names and a hexadecimal page id are interpolated.
    window.__webview__.post(`{"id":"${page}","method":"__fluentQt","params":["${page}","${type}",${json}]}`);
  }
  function decode(encoded) {
    const bytes = Uint8Array.from(atob(encoded), c => c.charCodeAt(0));
    return new TextDecoder().decode(bytes);
  }
  function renderPreview(encoded) {
    // Never adopt a node from the input. Reconstruct only inert formatting, without attributes.
    const template = document.createElement("template");
    template.innerHTML = decode(encoded);
    const allowed = new Set("p div span h1 h2 h3 h4 h5 h6 strong b em i u s small br hr blockquote pre code ol ul li sub sup table caption thead tbody tfoot tr th td".split(" "));
    const discard = new Set("script style template iframe object svg math noscript title textarea".split(" "));
    function copy(source, target, depth) {
      if (depth > 64) return;
      for (const node of source.childNodes) {
        if (node.nodeType === 3) target.appendChild(document.createTextNode(node.data));
        if (node.nodeType !== 1 || discard.has(node.localName)) continue;
        const child = allowed.has(node.localName) ? document.createElement(node.localName) : target;
        if (child !== target) target.appendChild(child);
        copy(node, child, depth + 1);
      }
    }
    copy(template.content, document.body, 0);
  }
  apply(JSON.parse(decode(theme)));
  window.__fluentReceive = (id, type, encoded) => {
    if (id !== page) return;
    const value = JSON.parse(decode(encoded));
    if (type === "theme") apply(value);
    else if (preview === null) window.dispatchEvent(new CustomEvent("fluentmessage", { detail: value }));
  };
  if (preview === null) {
    window.fluent = Object.freeze({
      postMessage(value) {
        if (!value || typeof value !== "object" || Array.isArray(value)) return false;
        let json;
        try { json = JSON.stringify(value); } catch (_) { return false; }
        if (!json || json[0] !== "{" || json.length > 65536 || new TextEncoder().encode(json).length > 65536)
          return false;
        const post = () => send("message", json);
        if (!ready) window.addEventListener("fluentready", post, { once: true });
        else post();
        return true;
      }
    });
  }
  // Document-start sources belong to this engine. CSS chooses the required faces.
  const known = new Set();
  const pending = new Set();
  function addFaces(faces) {
    for (const [key, url] of Object.entries(faces)) {
      pending.delete(key);
      if (known.has(key)) continue;
      known.add(key);
      if (!url) continue;
      const family = key === "cjk" ? "FluentQt UI Simplified Chinese" : "FluentQt UI Text";
      const weight = key === "bold" ? "600" : "400";
      try {
        const face = new FontFace(family, "url(" + url + ")", {weight});
        document.fonts.add(face);
        if (key === "regular") face.load().catch(() => {});
      } catch (_) { /* A missing or unsupported face leaves the system fallback in place. */ }
    }
  }
  addFaces(window.__fluentSources || {});
  delete window.__fluentSources;
  async function finish() {
    if (ready || pending.size) return;
    // Resolve style after adding faces, before waiting for the fonts actually used by this page.
    document.body.getBoundingClientRect();
    await document.fonts.ready;
    if (ready || pending.size) return;
    ready = true;
    send("ready", "{}");
    window.dispatchEvent(new Event("fluentready"));
  }
  window.__fluentFonts = (id, faces) => {
    if (id !== page) return;
    addFaces(faces);
    finish();
  };
  const cjk = /[\u3000-\u9fff\uff01-\uff60\uffe0-\uffe6]/;
  const boldSelector = "b,strong,th,h1,h2,h3,h4,h5,h6";
  function needsBold(el, subtree) {
    if (el.matches(boldSelector) || Number(getComputedStyle(el).fontWeight) >= 600) return true;
    if (!subtree) return false;
    if (el.querySelector(boldSelector)) return true;
    // A script can style descendants before attaching the whole subtree in a single mutation.
    for (const child of el.querySelectorAll("[class],[style]")) {
      if (Number(getComputedStyle(child).fontWeight) >= 600) return true;
    }
    return false;
  }
  function inspect(nodes, styles) {
    const needs = {};
    const missing = key => !known.has(key) && !pending.has(key) && !needs[key];
    for (const node of nodes) {
      if (!missing("cjk") && !missing("bold")) break;
      if (!node.isConnected || !document.body.contains(node)) continue;
      const el = node.nodeType === 1 ? node : node.parentElement;
      if (!el || /^(STYLE|SCRIPT|TEMPLATE)$/.test(el.tagName)) continue;
      if (missing("cjk") && cjk.test(node.textContent)) needs.cjk = true;
      if (missing("bold") && needsBold(el, node === el)) needs.bold = true;
    }
    // Only author stylesheets can give a descendant a different weight
    // when an ancestor's class changes. No attribute change adds text.
    for (const el of styles) {
      if (!missing("bold")) break;
      if (document.body.contains(el) && needsBold(el, document.styleSheets.length > 1)) needs.bold = true;
    }
    const names = Object.keys(needs);
    if (names.length) {
      names.forEach(name => pending.add(name));
      send("fonts", JSON.stringify(needs));
    }
    if (!missing("cjk") && !missing("bold")) observer.disconnect();
    else if (preview === null && !missing("bold") && watchingStyles) {
      watchingStyles = false;
      observer.observe(document.body, textChanges);
    }
  }
  const textChanges = {childList: true, subtree: true, characterData: true};
  const nodes = new Set();
  const styles = new Set();
  let watchingStyles = false;
  let frame = 0;
  const observer = new MutationObserver(records => {
    // A hidden web view can defer animation frames indefinitely. Collapse
    // a large batch into one scan instead of retaining detached subtrees.
    if (nodes.has(document.body)) return;
    for (const record of records) {
      if (record.type === "childList") record.addedNodes.forEach(node => nodes.add(node));
      else if (record.type === "attributes") styles.add(record.target);
      else nodes.add(record.target);
      if (nodes.size + styles.size > 256) {
        nodes.clear();
        styles.clear();
        nodes.add(document.body);
        break;
      }
    }
    if (!frame && (nodes.size || styles.size)) frame = requestAnimationFrame(() => {
      frame = 0;
      inspect(nodes, styles);
      nodes.clear();
      styles.clear();
    });
  });
  document.addEventListener("DOMContentLoaded", () => {
    if (preview !== null) renderPreview(preview);
    if (preview === null) {
      watchingStyles = !known.has("bold");
      observer.observe(document.body, watchingStyles
        ? {...textChanges, attributes: true, attributeFilter: ["class", "style"]} : textChanges);
    }
    inspect([document.body], []);
    finish();
  }, { once: true });
})(%PAGE%, %THEME%, %PREVIEW%);
