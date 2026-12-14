// Studio and the documentation playground read the same property recipes.
// Always consume both operands so short-circuiting cannot leave tokens behind.
export function evalConditionExpr(expr, values, effectiveValue) {
  // Only the playground passes an effective value for an enabled check.
  if (effectiveValue === null) return false;
  if (!expr) return true;
  const v = values || {};
  const resolveId = (name) => {
    if (name === 'hasIcon' || name === 'icon') return Boolean(v.icon && v.icon !== 'None');
    if (name === 'stackedIcon') return Boolean(v.icon && v.icon !== 'None' && ['IconAbove', 'IconBelow'].includes(v.fluentLayout));
    if (name === 'hasVisibleIcon') return Boolean(v.icon && v.icon !== 'None') && v.fluentLayout !== 'TextOnly';
    if (name.endsWith('.length')) {
      const base = v[name.slice(0, -7)];
      return base == null ? 0 : (base.length ?? 0);
    }
    return v[name];
  };
  if (['hasIcon', 'icon', 'stackedIcon', 'hasVisibleIcon'].includes(expr)) return resolveId(expr);

  const tokens = [];
  for (let i = 0; i < expr.length;) {
    const ch = expr[i];
    if (/\s/.test(ch)) { i += 1; continue; }
    const two = expr.slice(i, i + 2);
    if (['&&', '||', '==', '!=', '<=', '>='].includes(two)) {
      tokens.push({ t: two }); i += 2; continue;
    }
    if ('!()<>'.includes(ch)) { tokens.push({ t: ch }); i += 1; continue; }
    if (ch === '\'' || ch === '"') {
      let j = i + 1;
      let s = '';
      while (j < expr.length && expr[j] !== ch) {
        if (expr[j] === '\\' && j + 1 < expr.length) j += 1;
        s += expr[j];
        j += 1;
      }
      tokens.push({ t: 'lit', v: s });
      i = j + 1;
      continue;
    }
    if (/[-0-9.]/.test(ch) && (ch !== '-' || /[0-9]/.test(expr[i + 1] || ''))) {
      let j = i + (ch === '-' ? 1 : 0);
      while (j < expr.length && /[0-9.]/.test(expr[j])) j += 1;
      tokens.push({ t: 'lit', v: Number(expr.slice(i, j)) });
      i = j;
      continue;
    }
    let j = i;
    while (j < expr.length && /[A-Za-z0-9_.]/.test(expr[j])) j += 1;
    if (j === i) return Boolean(v[expr]);
    const word = expr.slice(i, j);
    if (word === 'true') tokens.push({ t: 'lit', v: true });
    else if (word === 'false') tokens.push({ t: 'lit', v: false });
    else if (word === 'null') tokens.push({ t: 'lit', v: null });
    else tokens.push({ t: 'id', v: word });
    i = j;
  }

  let pos = 0;
  const peek = () => tokens[pos]?.t;
  const parsePrimary = () => {
    const tok = tokens[pos];
    if (!tok) return undefined;
    if (tok.t === '(') { pos += 1; const val = parseOr(); if (peek() === ')') pos += 1; return val; }
    if (tok.t === 'lit') { pos += 1; return tok.v; }
    if (tok.t === 'id') { pos += 1; return resolveId(tok.v); }
    return undefined;
  };
  const parseUnary = () => {
    if (peek() === '!') { pos += 1; return !parseUnary(); }
    return parsePrimary();
  };
  const parseCmp = () => {
    const left = parseUnary();
    const op = peek();
    if (['==', '!=', '<', '<=', '>', '>='].includes(op)) {
      pos += 1;
      const right = parseUnary();
      if (op === '==') return left === right;
      if (op === '!=') return left !== right;
      if (op === '<') return Number(left) < Number(right);
      if (op === '<=') return Number(left) <= Number(right);
      if (op === '>') return Number(left) > Number(right);
      return Number(left) >= Number(right);
    }
    return left;
  };
  const parseAnd = () => {
    let left = parseCmp();
    while (peek() === '&&') { pos += 1; const right = parseCmp(); left = Boolean(left) && Boolean(right); }
    return left;
  };
  const parseOr = () => {
    let left = parseAnd();
    while (peek() === '||') { pos += 1; const right = parseAnd(); left = Boolean(left) || Boolean(right); }
    return left;
  };
  return Boolean(parseOr());
}
