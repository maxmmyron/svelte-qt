// Build hot reload snapshots in a temporary copy so tests never edit the app.
import { execFileSync } from 'node:child_process';
import { cp, mkdir, mkdtemp, readFile, rm, writeFile } from 'node:fs/promises';
import { join, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';

const root = fileURLToPath(new URL('../', import.meta.url));
const output = resolve(process.argv[2]);
const fixtures = join(root, 'tests/fixtures/hmr');
await mkdir(output, { recursive: true });
await mkdir(join(root, 'dist'), { recursive: true });
const cwd = await mkdtemp(join(root, 'dist', 'fixture-'));
const src = join(cwd, 'src');

function snapshot(name) {
  execFileSync(process.execPath, ['build.mjs', join(output, `${name}.js`), '--dev'], { cwd });
}

try {
  for (const path of ['build.mjs', 'dev-build.mjs', 'dev-runtime.js', 'package.json', 'src']) {
    await cp(join(root, path), join(cwd, path), { recursive: true });
  }

  await cp(join(fixtures, 'CssState.svelte'), join(src, 'App.svelte'));
  await writeFile(join(src, 'theme.css'), 'label { font-size: 15px; }');
  snapshot('css-before');
  await writeFile(join(src, 'theme.css'), 'label { font-size: 23px; }');
  snapshot('css-after');

  await cp(join(fixtures, 'ChildUpdate.svelte'), join(src, 'App.svelte'));
  const child = join(src, 'Greeting.svelte');
  const greeting = await readFile(join(fixtures, 'Greeting.svelte'), 'utf8');
  await writeFile(child, greeting);
  snapshot('child-before');
  await writeFile(child, greeting.replace('Hello,', 'Welcome,'));
  snapshot('child-after');
  await writeFile(child, greeting.replace('Hello,', 'Hi,'));
  snapshot('child-again');

  await cp(join(fixtures, 'SharedUpdate.svelte'), join(src, 'App.svelte'));
  const shared = join(src, 'shared-text.js');
  await writeFile(shared, "export const text = 'Initial';\n");
  snapshot('shared-before');
  await writeFile(shared, "export const text = 'Updated';\n");
  snapshot('shared-after');
} finally {
  await rm(cwd, { recursive: true, force: true });
}
