import { createRenderer } from 'svelte/renderer';
import { tags } from './elements.js';

function changed(node) {
  while (node.parent) node = node.parent;
  node.onChange?.();
}

function remove(node) {
  const { parent } = node;
  if (!parent) return;
  parent.children.splice(parent.children.indexOf(node), 1);
  node.parent = null;
  changed(parent);
}

export default createRenderer({
  createFragment: () => ({ type: 'fragment', children: [], parent: null }),
  createElement(name) {
    if (!tags.has(name)) throw new Error(`Unsupported Qt element: ${name}`);
    return {
      type: 'element', name, children: [], parent: null,
      attributes: new Map(), listeners: new Map(),
    };
  },
  createText: (data) => ({ type: 'text', data, parent: null }),
  createComment: (data) => ({ type: 'comment', data, parent: null }),
  getNodeType: (node) => node.type,
  getText: (node) => node.data,
  setText(node, text) {
    node.data = text;
    changed(node);
  },
  getAttribute: (node, name) => node.attributes.get(name) ?? null,
  hasAttribute: (node, name) => node.attributes.has(name),
  setAttribute(node, name, value) {
    node.attributes.set(name, value);
    changed(node);
  },
  removeAttribute(node, name) {
    node.attributes.delete(name);
    changed(node);
  },
  getFirstChild: (node) => node.children[0] ?? null,
  getLastChild: (node) => node.children[node.children.length - 1] ?? null,
  getNextSibling(node) {
    const siblings = node.parent?.children;
    return siblings ? siblings[siblings.indexOf(node) + 1] ?? null : null;
  },
  getParent: (node) => node.parent,
  insert(parent, node, anchor) {
    if (node === anchor) return;
    if (anchor && anchor.parent !== parent) throw new Error('Anchor does not belong to parent');

    const children = node.type === 'fragment' ? node.children.slice() : [node];
    for (const child of children) remove(child);
    const index = anchor ? parent.children.indexOf(anchor) : parent.children.length;
    parent.children.splice(index, 0, ...children);
    for (const child of children) child.parent = parent;
    changed(parent);
  },
  remove,
  addEventListener(node, type, handler) {
    if (!['click', 'input', 'change', 'keydown', 'keyup', 'submit', 'reset', 'toggle'].includes(type)) {
      throw new Error(`Unsupported Qt event: ${type}`);
    }
    if (!node.listeners.has(type)) node.listeners.set(type, new Set());
    node.listeners.get(type).add(handler);
    if (type === 'keydown' || type === 'keyup') changed(node);
  },
  removeEventListener(node, type, handler) {
    if (node.listeners.get(type)?.delete(handler) && (type === 'keydown' || type === 'keyup')) changed(node);
  },
});
