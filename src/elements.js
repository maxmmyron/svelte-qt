// The compiler and renderer use the same vocabulary, including CSS type selectors.
const containers = `div main header footer section article aside nav address search hgroup
  form fieldset figure picture blockquote ul ol menu dl table thead tbody tfoot tr details`;
const blocks = `h1 h2 h3 h4 h5 h6 p pre label legend output figcaption caption li dt dd th td summary`;
const inline = `span a b strong em i u s small mark sub sup code kbd samp var del ins abbr cite
  data dfn time q bdi bdo ruby rt rp wbr br`;
const controls = 'button input textarea select option optgroup progress meter img hr';
const attributes = new Set(`id class type title aria-label name value href src alt width height
  placeholder maxlength step min max gap direction`.split(/\s+/));
const flags = new Set(['disabled', 'hidden', 'checked', 'readonly', 'open']);

// Svelte's static template encodes bare HTML flags as empty strings.
export function hasFlag(node, name) {
  const value = node.attributes.get(name);
  return value != null && value !== false;
}

export const tags = new Set([containers, blocks, inline, controls].join(' ').split(/\s+/));
const boxes = new Set(containers.split(/\s+/));
const phrasing = new Set(inline.split(/\s+/));
const inputKinds = new Map([
  ['checkbox', 'checkbox'], ['radio', 'radio'], ['number', 'number'], ['range', 'range'],
  ['button', 'button'], ['submit', 'button'], ['reset', 'button'], ['hidden', 'hidden'],
  ...['text', 'search', 'email', 'password', 'tel', 'url'].map((name) => [name, 'input']),
]);
const formatting = new Map([
  ['strong', 'b'], ['b', 'b'], ['em', 'i'], ['i', 'i'], ['u', 'u'], ['ins', 'u'],
  ['s', 's'], ['del', 's'], ['small', 'small'], ['sub', 'sub'], ['sup', 'sup'],
  ['code', 'tt'], ['kbd', 'tt'], ['samp', 'tt'], ['var', 'i'], ['cite', 'i'],
]);

function escape(text) {
  return String(text).replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;').replace(/"/g, '&quot;');
}

// Only renderer-generated markup enters Qt's rich text parser. Interpolations are data.
function textOf(node, rich = false) {
  if (node.type === 'comment' || (node.type === 'element' && hasFlag(node, 'hidden'))) return '';
  if (node.type === 'text') return rich ? escape(node.data) : node.data;
  if (node.name === 'br') return rich ? '<br>' : '\n';
  const attr = node.attributes.get('text');
  const content = attr == null ? node.children.map((child) => textOf(child, rich)).join('')
    : rich ? escape(attr) : String(attr);
  if (node.name === 'q') return `“${content}”`;
  if (!rich) return content;
  const tag = formatting.get(node.name);
  if (tag) return `<${tag}>${content}</${tag}>`;
  if (node.name === 'mark') return `<span style="background-color:#fff2a8">${content}</span>`;
  if (node.name === 'a') return `<a href="${escape(node.attributes.get('href') ?? '')}">${content}</a>`;
  return content;
}

function hasBlock(node) {
  return node.children.some((child) => child.type === 'element' &&
    (!phrasing.has(child.name) || hasBlock(child)));
}

function widgetKind(node) {
  const { name, attributes } = node;
  if (boxes.has(name)) return 'box';
  if (name === 'input') {
    const type = String(attributes.get('type') ?? 'text').toLowerCase();
    const kind = inputKinds.get(type);
    if (!kind) throw new Error(`Unsupported input type: ${type}`);
    return kind;
  }
  if (name === 'a' || name === 'summary') return 'button';
  if (name === 'meter') return 'progress';
  if (['button', 'textarea', 'select', 'progress', 'hr', 'img', 'br'].includes(name)) return name;
  if (name === 'option' || name === 'optgroup') throw new Error(`<${name}> needs a select parent`);
  return hasBlock(node) ? 'box' : 'text';
}

function optionsOf(node) {
  const options = [];
  for (const child of node.children) {
    if (child.name === 'optgroup') options.push(...optionsOf(child));
    if (child.name !== 'option') continue;
    const text = textOf(child);
    options.push({ text, value: String(child.attributes.get('value') ?? text),
      selected: hasFlag(child, 'selected'), disabled: hasFlag(child, 'disabled') || hasFlag(node, 'disabled') });
  }
  return options;
}

// A mixed run like `Hello <strong>{name}</strong>!` belongs in one label,
// not three separate rows. Standalone elements keep their own identity and CSS.
export function childrenOf(parent) {
  const result = [];
  let run = [];
  function flush() {
    const mixed = run.length > 1 && run.some((node) => node.type === 'text' && node.data.trim());
    if (mixed) {
      const text = run.map((node) => textOf(node, true)).join('');
      result.push([run[0], { kind: 'text', tag: 'span', rich: true, text }]);
    } else {
      for (const node of run) {
        if (node.type === 'text' && !node.data.trim()) continue;
        result.push([node, describe(node, result.length)]);
      }
    }
    run = [];
  }
  for (const node of parent.children) {
    if (node.type === 'comment') continue;
    if (node.type === 'text' || (phrasing.has(node.name) && !hasBlock(node) && !node.listeners.size)) {
      run.push(node);
    } else {
      flush();
      const props = describe(node, result.length);
      if (props.kind !== 'hidden') result.push([node, props]);
    }
  }
  flush();
  return result;
}

function describe(node, position) {
  if (node.type === 'text') return { kind: 'text', tag: 'span', text: node.data };
  const kind = widgetKind(node);
  const props = { kind, tag: node.name };
  for (const [name, value] of node.attributes) {
    if (flags.has(name)) props[name] = hasFlag(node, name);
    if (attributes.has(name) && value != null) props[name] = String(value);
  }
  if (node.name === 'input') props.type = (props.type || 'text').toLowerCase();
  if (kind === 'box') {
    const classes = String(props.class ?? '').split(/\s+/);
    props.row = props.direction === 'row' || (props.direction !== 'column' &&
      (['nav', 'tr', 'label'].includes(node.name) || classes.includes('flex') || classes.includes('flex-row')));
  } else if (kind === 'text') {
    props.rich = node.name !== 'pre' && node.children.some((child) => child.type === 'element');
    props.text = textOf(node, props.rich);
    if (node.name === 'li') {
      const start = Number(node.parent.attributes.get('start') ?? 1);
      props.text = (node.parent.name === 'ol' ? `${start + position}. ` : '• ') + props.text;
    }
  } else if (kind === 'button' || kind === 'checkbox' || kind === 'radio') {
    props.text = node.name === 'input' && kind === 'button' ? String(props.value ?? props.type) : textOf(node);
    if (kind === 'checkbox' || kind === 'radio') props.value ??= 'on';
    if (node.name === 'summary' && node.parent.name === 'details') {
      props.text = (hasFlag(node.parent, 'open') ? '▾ ' : '▸ ') + props.text;
    }
  } else if (kind === 'textarea' && props.value == null && node.children.length) {
    props.value = textOf(node);
  } else if (kind === 'select') {
    props.options = optionsOf(node);
  }
  return props;
}
