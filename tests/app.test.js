import assert from 'node:assert/strict';
import { execFile } from 'node:child_process';
import { mkdtemp, readFile, rm } from 'node:fs/promises';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { test } from 'node:test';
import { setImmediate } from 'node:timers/promises';
import { fileURLToPath } from 'node:url';
import { promisify } from 'node:util';
import { runInNewContext } from 'node:vm';

test('the renderer unmounts children before their parent', async (t) => {
  const dir = await mkdtemp(join(tmpdir(), 'svelte-qt-test-'));
  t.after(() => rm(dir, { recursive: true, force: true }));
  const bundle = join(dir, 'app.js');
  const build = fileURLToPath(new URL('../build.mjs', import.meta.url));
  await promisify(execFile)(process.execPath, [build, bundle, '--app', 'tests/Unmount.svelte']);

  const widgets = new Map();
  const removed = [];
  let nextId = 0;
  const bridge = {
    set_style_sheet() {},
    set_root_alignment() {},
    create_widget(kind, tag) {
      widgets.set(++nextId, { kind, tag });
      return nextId;
    },
    update_widget() {},
    place_widget(id, parent) {
      widgets.get(id).parent = parent;
    },
    remove_widget(id) {
      removed.push(widgets.get(id).tag);
      widgets.delete(id);
    },
  };
  const code = await readFile(bundle, 'utf8');
  const dispose = runInNewContext(`${code}\nSvelteQt.start(bridge);`, { bridge, queueMicrotask });
  await setImmediate();
  assert.equal(widgets.size, 2);
  assert.equal(widgets.get(2).parent, 1);
  dispose();
  assert.deepEqual(removed, ['p', 'div']);
  assert.equal(widgets.size, 0);
});
