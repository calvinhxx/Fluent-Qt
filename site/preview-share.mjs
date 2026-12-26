// Shared by Page Studio and component previews. The fragment stays on the client.
const MAX_BYTES = 192 * 1024;
const LINK_LIMIT = 8192;
const sensitive = /^(?:password|passphrase|secret|apiKey|token|credential|accessToken|clientSecret|privateKey)$/i;

export function encodePreview(data, limit = MAX_BYTES) {
  const bytes = new TextEncoder().encode(JSON.stringify(data));
  if (bytes.length > limit) throw new RangeError('Preview too large');
  let binary = '';
  for (const byte of bytes) binary += String.fromCharCode(byte);
  return 'v1.' + btoa(binary).replaceAll('+', '-').replaceAll('/', '_').replace(/=+$/, '');
}

export function decodePreview(token, limit = MAX_BYTES) {
  if (typeof token !== 'string' || token.length > 3 + Math.ceil(limit * 4 / 3)
      || !/^v1\.[a-zA-Z0-9_-]+$/.test(token)) throw new TypeError('Invalid preview');
  const raw = token.slice(3).replaceAll('-', '+').replaceAll('_', '/');
  const bytes = Uint8Array.from(atob(raw), c => c.charCodeAt(0));
  if (bytes.length > limit) throw new RangeError('Preview too large');
  return JSON.parse(new TextDecoder('utf-8', {fatal: true}).decode(bytes));
}

// Free text, file names, URLs, lists and table data require an explicit choice on every share.
export function canShareValue(key, value, field, includeContent = false) {
  if (sensitive.test(key) || !field) return false;
  const kind = field.kind || field.type;
  if (value === null || typeof value === 'boolean' || Number.isFinite(value)) return true;
  if (['select', 'enum'].includes(kind) && field.options?.includes(value)) return true;
  if (kind === 'multi-enum' && Array.isArray(value) && value.every(v => field.options?.includes(v))) return true;
  if (kind === 'color' && typeof value === 'string' && /^#[a-f0-9]{6}([a-f0-9]{2})?$/i.test(value)) return true;
  return includeContent && (typeof value === 'string' || Array.isArray(value));
}

export function playgroundValues(schema, values, includeContent) {
  const result = {};
  for (const field of schema.properties) {
    const key = field.id;
    if (!Object.hasOwn(values, key) || !canShareValue(key, values[key], field, includeContent)) continue;
    const v = values[key];
    // Validate against the receiving editor's current schema. Qt validates the complete
    // update again before applying it, including ranges that depend on another field.
    if (matchesField(field, v)) result[key] = v;
  }
  return result;
}

function matchesField(field, value) {
  if (value === null) return Boolean(field.nullable);
  switch (field.type) {
    case 'number': return Number.isFinite(value)
      && !(value < field.minimum || value > field.maximum);
    case 'boolean': return typeof value === 'boolean';
    case 'enum': return field.options?.includes(value);
    case 'multi-enum': return Array.isArray(value) && value.every(s => field.options?.includes(s));
    case 'table': return Array.isArray(value) && value.length <= field.maximumRows
      && value.every(row => Array.isArray(row) && row.length === field.columns.length
        && row.every((v, i) => matchesField(field.columns[i], v)));
    case 'string-list': return Array.isArray(value) && value.every(s => typeof s === 'string');
    case 'date': case 'datetime': case 'time': case 'text': case 'color':
      return typeof value === 'string' && !(value.length > field.maximumLength);
    default: return false;
  }
}

const messages = {
  en: ['Share preview', 'Include custom text and data', 'Check the content before sharing. Password fields are excluded.', 'Copy link', 'Copied', 'Save file', 'Open file', 'Close', 'Too long for a link. Save a file instead.', 'Cannot share or open this preview.', 'Select and copy the link below.'],
  zh: ['分享预览', '包含自填文字和数据', '分享前请检查内容。密码字段不会写入。', '复制链接', '已复制', '保存文件', '打开文件', '关闭', '链接过长，请保存为文件。', '无法分享或打开此预览。', '请选中下方链接复制。'],
  'zh-TW': ['分享預覽', '包含自訂文字與資料', '分享前請檢查內容。密碼欄位不會寫入。', '複製連結', '已複製', '儲存檔案', '開啟檔案', '關閉', '連結過長，請儲存檔案。', '無法分享或開啟此預覽。', '請選取並複製下方連結。'],
  de: ['Vorschau teilen', 'Eigene Texte und Daten einschließen', 'Vor dem Teilen prüfen. Passwortfelder sind ausgeschlossen.', 'Link kopieren', 'Kopiert', 'Datei speichern', 'Datei öffnen', 'Schließen', 'Link zu lang. Bitte als Datei speichern.', 'Vorschau kann nicht geteilt oder geöffnet werden.', 'Link unten markieren und kopieren.'],
  es: ['Compartir vista previa', 'Incluir texto y datos propios', 'Revisa el contenido. Se omiten las contraseñas.', 'Copiar enlace', 'Copiado', 'Guardar archivo', 'Abrir archivo', 'Cerrar', 'Enlace demasiado largo. Guarda un archivo.', 'No se puede compartir o abrir la vista previa.', 'Selecciona y copia el enlace.'],
  fr: ['Partager l’aperçu', 'Inclure les textes et données personnalisés', 'Vérifiez le contenu. Les mots de passe sont exclus.', 'Copier le lien', 'Copié', 'Enregistrer', 'Ouvrir', 'Fermer', 'Lien trop long. Enregistrez un fichier.', 'Impossible de partager ou d’ouvrir cet aperçu.', 'Sélectionnez et copiez le lien ci-dessous.'],
  ja: ['プレビューを共有', '入力したテキストとデータを含める', '共有前に内容を確認してください。パスワード欄は除外されます。', 'リンクをコピー', 'コピーしました', 'ファイルに保存', 'ファイルを開く', '閉じる', 'リンクが長すぎます。ファイルに保存してください。', 'プレビューの共有または読み込みに失敗しました。', '下のリンクを選択してコピーしてください。'],
  ko: ['미리 보기 공유', '입력한 텍스트 및 데이터 포함', '공유 전 내용을 확인하세요. 비밀번호 필드는 제외됩니다.', '링크 복사', '복사됨', '파일 저장', '파일 열기', '닫기', '링크가 너무 깁니다. 파일로 저장하세요.', '미리 보기를 공유하거나 열 수 없습니다.', '아래 링크를 선택하여 복사하세요.'],
  ru: ['Поделиться просмотром', 'Включить свой текст и данные', 'Проверьте содержимое. Поля паролей исключены.', 'Копировать ссылку', 'Скопировано', 'Сохранить файл', 'Открыть файл', 'Закрыть', 'Ссылка слишком длинная. Сохраните файл.', 'Не удалось открыть или отправить просмотр.', 'Выделите и скопируйте ссылку ниже.'],
};

export function usePreviewShare(button, {parent, kind, capture, restore, url, language}) {
  const words = messages[language] || messages[language?.split('-')[0]] || messages.en;
  const [title, consent, note, copyLabel, copied, save, open, close, tooLong, error, manual] = words;
  button.setAttribute('aria-label', title);
  button.setAttribute('aria-haspopup', 'dialog');
  button.title = title;
  button.innerHTML = '<svg viewBox="0 0 24 24" width="16" height="16" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" aria-hidden="true"><path d="M10 13a5 5 0 0 0 7.5.5l4-4a5 5 0 0 0-7-7L12 5M14 11a5 5 0 0 0-7.5-.5l-4 4a5 5 0 0 0 7 7L12 19"/></svg>';
  const dialog = document.createElement('dialog');
  dialog.className = 'preview-share';
  dialog.setAttribute('aria-label', title);
  function append(tag, text, target = dialog) {
    const el = document.createElement(tag);
    if (text) el.textContent = text;
    target.append(el);
    return el;
  }
  const heading = append('header');
  append('strong', title, heading);
  const dismiss = append('button', '×', heading);
  dismiss.setAttribute('aria-label', close);
  const label = append('label');
  const include = append('input', '', label);
  include.type = 'checkbox';
  label.append(consent);
  append('small', note);
  const link = append('input');
  link.readOnly = true;
  link.setAttribute('aria-label', copyLabel);
  const feedback = append('small');
  feedback.setAttribute('role', 'status');
  const actions = append('footer');
  const load = append('button', open, actions);
  const download = append('button', save, actions);
  const copy = append('button', copyLabel, actions);
  const picker = append('input');
  picker.type = 'file';
  picker.accept = '.json';
  picker.hidden = true;
  parent.append(dialog);
  let payload = null;
  function refresh() {
    payload = null;
    link.value = '';
    feedback.textContent = '';
    try {
      const data = capture(include.checked);
      const file = JSON.stringify({version: 1, kind, data});
      if (new TextEncoder().encode(file).length > MAX_BYTES) throw new RangeError();
      payload = file;
      try {
        const href = url(data);
        if (href.length <= LINK_LIMIT) link.value = href;
      } catch (err) {
        if (!(err instanceof RangeError)) throw err;
      }
      if (!link.value) feedback.textContent = tooLong;
    } catch { feedback.textContent = error; }
    copy.disabled = link.hidden = !link.value;
    download.disabled = !payload;
  }
  button.addEventListener('click', () => {
    include.checked = false;
    refresh();
    dialog.showModal();
  });
  dismiss.onclick = () => dialog.close();
  dialog.onclose = () => { payload = null; link.value = ''; include.checked = false; };
  include.onchange = refresh;
  link.onclick = () => link.select();
  copy.onclick = async () => {
    const value = link.value;
    try {
      await navigator.clipboard.writeText(value);
      if (value === link.value) feedback.textContent = copied;
    } catch {
      if (value !== link.value) return;
      link.select();
      feedback.textContent = manual;
    }
  };
  download.onclick = () => {
    const a = document.createElement('a');
    a.download = 'fluent-qt-' + kind + '.json';
    a.href = URL.createObjectURL(new Blob([payload], {type: 'application/json'}));
    a.click();
    setTimeout(() => URL.revokeObjectURL(a.href), 1000);
  };
  load.onclick = () => { picker.value = ''; picker.click(); };
  picker.onchange = async () => {
    const file = picker.files[0];
    if (!file) return;
    try {
      if (file.size > MAX_BYTES) throw new RangeError();
      const snapshot = JSON.parse(await file.text());
      if (!dialog.open) return;
      if (snapshot.version !== 1 || snapshot.kind !== kind || !restore(snapshot.data)) throw new TypeError();
      dialog.close();
    } catch { feedback.textContent = error; }
  };
  return {dialog, error};
}
