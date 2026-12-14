import assert from 'node:assert/strict';
import { test } from 'node:test';
import { toQtStyleSheet } from '../src/qt-css.js';

test('scoped, grouped CSS selectors turn into native widget selectors', () => {
  const qss = toQtStyleSheet(`
    button.svelte-abc:hover, #reset.svelte-abc:active {
      color: #fff;
      padding: 6px 10px;
    }
  `);
  assert.match(qss, /#appRoot \*\[htmlTag="button"\]\[cssClasses~="svelte-abc"\]:hover,/);
  assert.match(qss, /#appRoot \*#reset\[cssClasses~="svelte-abc"\]:pressed/);
  assert.match(qss, /color:#fff; padding:6px 10px;/);
});

test('nested selectors retain Svelte scopes and distinguish tags sharing one widget class', () => {
  const qss = toQtStyleSheet('main.svelte-abc > div h1:where(.svelte-abc) { color: red; }');
  assert.equal(qss, '#appRoot *[htmlTag="main"][cssClasses~="svelte-abc"] > *[htmlTag="div"] *[htmlTag="h1"][cssClasses~="svelte-abc"] { color:red; }');
  assert.match(toQtStyleSheet('input[type="text"] { color: red; }'), /htmlType="text"/);
});

test('window targets the native root, not its children', () => {
  assert.equal(toQtStyleSheet('window { background-color: #faf9f7; }'),
    'QWidget#appRoot { background-color:#faf9f7; }');
});

test('unsupported CSS gives build-time diagnostics rather than passing through to Qt', () => {
  for (const css of [
    'label { display: flex; }',
    'button { font-size: 2rem; }',
    'button { color: var(--brand); }',
    'button { qproperty-icon: url(x); }',
    'button + label { color: red; }',
    'button:hover:not(.primary) { color: blue; }',
    '@media print { button { color: black; } }',
  ]) {
    assert.throws(() => toQtStyleSheet(css, 'Example.svelte'), /Example.svelte: unsupported Qt CSS/);
  }
});
