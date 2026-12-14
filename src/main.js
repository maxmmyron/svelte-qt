import { mount, unmount } from 'svelte';
import App from './App.svelte';
import renderer from './renderer.js';
import { childrenOf, hasFlag } from './elements.js';
import { componentStyles } from './styles.js';
import theme from './theme.css';

function dispatch(node, type, value, checked, keyboard) {
  const target = {
    id: node.attributes.get('id') ?? '', name: node.attributes.get('name') ?? '',
    value: value ?? node.attributes.get('value') ?? '', checked, open: hasFlag(node, 'open'),
  };
  const event = {
    ...keyboard, type, target, currentTarget: target, defaultPrevented: false,
    preventDefault() { this.defaultPrevented = true; },
  };
  for (const handler of node.listeners.get(type) ?? []) handler.call(node, event);
  if (type === 'click' && !event.defaultPrevented) {
    if (node.name === 'summary' && node.parent.name === 'details') {
      const details = node.parent;
      renderer.setAttribute(details, 'open', !hasFlag(details, 'open'));
      dispatch(details, 'toggle');
    }
    const action = node.attributes.get('type') ?? (node.name === 'button' ? 'submit' : '');
    if (action === 'submit' || action === 'reset') {
      let form = node.parent;
      while (form && form.name !== 'form') form = form.parent;
      if (form) dispatch(form, action);
    }
  }
  return !event.defaultPrevented;
}

export function start(bridge) {
  bridge.set_style_sheet([theme, ...componentStyles].join('\n'));
  const target = renderer.createFragment();
  let widgets = new Map();
  let pending = false;
  let rootTopLeft;

  function commit() {
    if (!target.onChange) return;
    pending = false;
    const next = new Map();
    const topLeft = target.children.some((node) => node.attributes?.get('align') === 'top-left');
    if (topLeft !== rootTopLeft) {
      bridge.set_root_alignment(topLeft);
      rootTopLeft = topLeft;
    }

    function placeChildren(parent, parentId, inheritedTopLeft = false) {
      let index = 0;
      for (const [node, props] of childrenOf(parent)) {
        props.topLeft = inheritedTopLeft || node.attributes?.get('align') === 'top-left';
        props.keydown = Boolean(node.listeners?.get('keydown')?.size);
        props.keyup = Boolean(node.listeners?.get('keyup')?.size);
        if (parent.name === 'details' && node.name !== 'summary' && !hasFlag(parent, 'open')) {
          props.hidden = true;
        }
        let widget = widgets.get(node);
        if (!widget || widget.kind !== props.kind || widget.tag !== props.tag) {
          const emit = (type, value, checked, keyboard) => dispatch(node, type, value, checked, keyboard);
          const { kind, tag } = props;
          widget = { id: bridge.create_widget(kind, tag, emit), kind, tag };
        }
        next.set(node, widget);
        const snapshot = JSON.stringify(props);
        if (widget.snapshot !== snapshot) {
          bridge.update_widget(widget.id, props);
          widget.snapshot = snapshot;
        }
        bridge.place_widget(widget.id, parentId, index++);
        if (props.kind === 'box') placeChildren(node, widget.id, props.topLeft);
      }
    }

    // Reparent live widgets before retiring old ancestors, then tear down leaves first.
    placeChildren(target, 0);
    for (const [node, widget] of Array.from(widgets).reverse()) {
      if (next.get(node) !== widget) bridge.remove_widget(widget.id);
    }
    widgets = next;
  }

  target.onChange = () => {
    if (!pending) {
      pending = true;
      queueMicrotask(commit);
    }
  };
  const instance = mount(App, { target, renderer });
  return () => {
    target.onChange = null;
    unmount(instance);
    for (const widget of Array.from(widgets.values()).reverse()) bridge.remove_widget(widget.id);
    widgets.clear();
  };
}
