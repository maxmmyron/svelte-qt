import assert from 'node:assert/strict';
import { test } from 'node:test';
import { childrenOf } from '../src/elements.js';

function element(name, attributes, ...children) {
  const node = { name, type: 'element', attributes: new Map(Object.entries(attributes)), listeners: new Map() };
  node.children = children.map((child) => typeof child === 'string' ? { type: 'text', data: child } : child);
  for (const child of node.children) child.parent = node;
  return node;
}

test('list numbering ignores anchors and whitespace and starts at the requested value', () => {
  const list = element('ol', { start: 4 }, ' ', element('li', {}, 'First'),
    { type: 'comment' }, element('li', {}, 'Second'));
  assert.deepEqual(childrenOf(list).map(([, props]) => props.text), ['4. First', '5. Second']);
});

test('option values, bare selected flags and disabled groups reach the native select', () => {
  const select = element('select', {}, element('option', { value: 'a', selected: '' }, 'Alpha'),
    element('optgroup', { disabled: '' }, element('option', {}, 'Beta')));
  const [[, props]] = childrenOf(element('form', {}, select));
  assert.deepEqual(props.options, [
    { text: 'Alpha', value: 'a', selected: true, disabled: false },
    { text: 'Beta', value: 'Beta', selected: false, disabled: true },
  ]);
});

test('text attributes and inline content cannot inject markup into a rich label', () => {
  const p = element('p', {}, '<img src="untrusted">', element('strong', { text: 'A & B' }));
  const [[, props]] = childrenOf(element('section', {}, p));
  assert.equal(props.rich, true);
  assert.equal(props.text, '&lt;img src=&quot;untrusted&quot;&gt;<b>A &amp; B</b>');
});
