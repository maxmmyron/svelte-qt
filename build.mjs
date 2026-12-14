import { readFile, writeFile } from 'node:fs/promises';
import { resolve } from 'node:path';
import { fileURLToPath } from 'node:url';
import { build } from 'esbuild';
import { compile } from 'svelte/compiler';
import { toQtStyleSheet } from './src/qt-css.js';

const renderer = fileURLToPath(new URL('./src/renderer.js', import.meta.url));
const styles = fileURLToPath(new URL('./src/styles.js', import.meta.url));

const root = fileURLToPath(new URL('.', import.meta.url));
const [output = 'dist/app.js', mode, app] = process.argv.slice(2);
if (mode === '--app' && !app) throw new Error('--app requires a component path');
const dev = mode === '--dev' ? (await import('./dev-build.mjs')).devBuild(root) : null;
const fixture = mode === '--app' ? resolve(root, app) : null;

const result = await build({
  absWorkingDir: root,
  write: !dev,
  // Only esbuild-generated private-field helpers should use the dev bundle's shims.
  define: dev ? { WeakMap: 'globalThis.WeakMap', WeakSet: 'globalThis.WeakSet' } : {},
  entryPoints: ['src/main.js'],
  outfile: output,
  bundle: true,
  format: 'iife',
  globalName: 'SvelteQt',
  platform: 'neutral',
  target: 'es2016',
  conditions: ['svelte-custom-renderer', 'production'],
  plugins: [{
    name: 'svelte',
    setup(build) {
      if (fixture) {
        build.onResolve({ filter: /^\.\/App\.svelte$/ }, ({ importer }) => {
          if (importer === resolve(root, 'src/main.js')) return { path: fixture };
        });
      }
      build.onLoad({ filter: /\.svelte$/ }, async ({ path }) => {
        const source = await readFile(path, 'utf8');
        const { js, css, warnings } = compile(source, {
          filename: path,
          generate: 'client',
          css: 'external',
          experimental: { customRenderer: renderer },
          ...dev?.compilerOptions,
        });
        const qss = css?.code ? toQtStyleSheet(css.code, path) : '';
        if (dev) {
          return {
            contents: await dev.component(path, js.code, qss),
            warnings: warnings.map(({ message }) => ({ text: message })),
          };
        }
        const registration = qss ? `
import { componentStyles as $qtStyles } from ${JSON.stringify(styles)};
$qtStyles.push(${JSON.stringify(qss)});` : '';
        return {
          contents: js.code + registration,
          warnings: warnings.map(({ message }) => ({ text: message })),
        };
      });
      build.onLoad({ filter: /\.css$/ }, async ({ path }) => {
        const qss = toQtStyleSheet(await readFile(path, 'utf8'), path);
        if (dev) dev.theme.set(path, qss);
        return { contents: dev ? '' : qss, loader: 'text' };
      });
    },
  }],
});

if (dev) await writeFile(output, dev.bundle(result.outputFiles[0].text));
