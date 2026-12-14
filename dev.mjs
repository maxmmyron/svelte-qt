// rebuilds and relaunches native application when changes are made to src/

import { spawn } from 'node:child_process';
import { once } from 'node:events';
import { access, mkdir, mkdtemp, rename, rm } from 'node:fs/promises';
import { join, resolve } from 'node:path';
import { watch } from 'chokidar';

// fetch svelte-qt binary
const binary = resolve('build', process.platform === 'win32' ? 'svelte-qt.exe' : 'svelte-qt');
try {
  await access(binary);
} catch {
  console.error('Could not resolve svelte-qt. Try building first:\n\tcmake -S . -B build\n\tcmake --build build');
  process.exit(1);
}

// create a temporary dist folder for running instance of app
await mkdir('dist', { recursive: true });
const dir = await mkdtemp('dist/dev-');
const bundle = resolve(dir, 'app.js');
const staging = `${dir}.tmp`;
const watcher = watch('src', { ignoreInitial: true });
let host;
let builder;
let timer;
let pending = false;
let stopping = false;

// cleans up dist folder and stops watching src/
async function stop(code) {
  if (stopping) return;
  stopping = true;
  process.exitCode = code;
  clearTimeout(timer);
  builder?.kill();
  host?.kill();
  await watcher.close();
  await rm(dir, { recursive: true, force: true });
  await rm(staging, { force: true });
}

function fail(error) {
  console.error(error);
  void stop(1);
}

async function rebuild() {
  if (stopping) return;
  if (builder) {
    pending = true;
    return;
  }
  pending = false;
  const started = Date.now();
  // A fresh process also picks up changes to the build-time src/qt-css.js translator.
  builder = spawn(process.execPath, ['build.mjs', staging, '--dev'], { stdio: 'inherit' });
  const [status] = await once(builder, 'exit');
  if (stopping) return;
  if (status === 0) {
    await rename(staging, bundle);
    if (!host && !stopping) {
      host = spawn(binary, ['--watch', bundle, ...process.argv.slice(2)], {
        stdio: 'inherit',
        env: {
          ...process.env,
          QT_LOGGING_RULES: `qt.qml.usedbeforedeclared=false;${process.env.QT_LOGGING_RULES ?? ''}`,
        },
      });
      host.on('error', fail);
      host.on('exit', (code) => stop(code ?? 1));
    }
    console.log(`[dev] Rebuilt in ${Date.now() - started} ms`);
  } else {
    console.error('[dev] Build failed. Waiting for the next save.');
  }
  builder = null;
  if (pending) await rebuild();
}

process.on('SIGINT', () => stop(0));
process.on('SIGTERM', () => stop(0));
watcher.on('error', fail);
watcher.on('all', () => {
  clearTimeout(timer);
  timer = setTimeout(() => rebuild().catch(fail), 80);
});
watcher.on('ready', () => {
  console.log('[dev] Watching src/');
  rebuild().catch(fail);
});
