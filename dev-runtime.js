// This function is serialized into the dev bundle and runs in QJSEngine, not Node.
export function applyUpdate(previous, version, load, modules, css) {
  function execute(factory, deps, hot) {
    const module = { exports: {} };
    factory(module, module.exports, (name) => deps[name], hot);
    return module.exports;
  }

  if (previous && previous.version === version) {
    previous.update(modules, css);
    return previous;
  }

  const registered = new Map();
  const app = load((name, deps) => {
    const entry = { deps, hash: modules[name].hash };
    registered.set(name, entry);
    const exports = execute(modules[name].factory, deps, {
      accept(callback) { entry.accept = callback; },
    });
    return exports.default;
  });

  const runtime = {
    version,
    start(bridge) {
      runtime.bridge = bridge;
      runtime.dispose = app.start(bridge);
      bridge.set_style_sheet(css);
    },
    update(incoming, styles) {
      for (const [name, entry] of registered) {
        const next = incoming[name];
        if (entry.hash === next.hash) continue;
        // Keep the original accept handler: its wrapper owns the live Svelte effect.
        const replacement = execute(next.factory, entry.deps, { accept() {} });
        entry.accept(replacement);
        entry.hash = next.hash;
      }
      if (styles !== css) {
        runtime.bridge.set_style_sheet(styles);
        css = styles;
      }
    },
  };
  if (previous) {
    previous.dispose();
    runtime.start(previous.bridge);
  }
  return runtime;
}
