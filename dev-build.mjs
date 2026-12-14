import { createHash } from 'node:crypto';
import { relative } from 'node:path';
import { build } from 'esbuild';
import { applyUpdate } from './dev-runtime.js';

function hash(text) {
  return createHash('sha256').update(text).digest('hex');
}

// Keep component factories outside the shared bundle. A replacement must import
// the *same* Svelte runtime, renderer, and child wrappers as the original.
export function devBuild(root) {
  const components = new Map();
  const theme = new Map();
  return {
    theme,
    compilerOptions: {
      hmr: true,
      cssHash: ({ filename }) => `svelte-${hash(filename).slice(0, 12)}`,
    },
    async component(path, code, css) {
      const name = relative(root, path);
      const compiled = await build({
        stdin: { contents: code },
        format: 'cjs',
        target: 'es2016',
        define: { 'import.meta.hot': 'hot' },
        metafile: true,
        write: false,
      });
      const source = compiled.outputFiles[0].text;
      const { imports } = Object.values(compiled.metafile.outputs)[0];
      const dependencies = [...new Set(imports.map((item) => item.path))];
      const names = dependencies.map((dependency) => JSON.stringify(dependency));
      components.set(name, { source, css });
      return `
        ${names.map((spec, i) => `import * as dep${i} from ${spec};`).join('\n')}
        export default __qtComponent(${JSON.stringify(name)}, {
          ${names.map((spec, i) => `${spec}: Object.assign({__esModule: true}, dep${i})`).join(',\n')}
        });`;
    },
    bundle(shared) {
      const factories = [];
      const styles = [...theme.values()];
      for (const [name, { source, css }] of [...components].sort(([a], [b]) => a.localeCompare(b))) {
        styles.push(css);
        factories.push(`${JSON.stringify(name)}: {
          hash: '${hash(source)}',
          factory: function(module, exports, require, hot) {\n${source}\n}
        }`);
      }
      return `var SvelteQt = (${applyUpdate.toString()})(globalThis.SvelteQt, '${hash(shared)}',
        function(__qtComponent) {
          // Qt 6.8 can crash in weak collection lookups after GC during a reload.
          // Store esbuild's private fields on their owners, not in a strong Map.
          class WeakMap {
            constructor() { this.slot = Symbol(); }
            set(key, value) {
              Object.defineProperty(key, this.slot, { value, configurable: true });
              return this;
            }
            has(key) { return Object.prototype.hasOwnProperty.call(key, this.slot); }
            get(key) { return key[this.slot]; }
            delete(key) { return this.has(key) && delete key[this.slot]; }
          }
          class WeakSet extends WeakMap {
            add(key) { return this.set(key, true); }
          }
          ${shared}\nreturn SvelteQt; },
        {${factories.join(',\n')}}, ${JSON.stringify(styles.join('\n'))});`;
    },
  };
}
