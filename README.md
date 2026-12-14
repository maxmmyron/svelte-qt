# SvelteQt

Native Qt Widgets driven by Svelte reactivity! Svelte module run in `QJSEngine`, and components are mounted directly to Qt using Svelte's [experimental custom renderer](https://svelte.dev/docs/svelte/custom-renderers).

## Getting started

(This was tested w/ Debian 13)

```sh
sudo apt update
sudo apt install build-essential cmake nodejs npm qt6-base-dev qt6-declarative-dev libxkbcommon-dev
npm ci
cmake -S . -B build
cmake --build build --parallel
npm run dev
```

The above launches a dev environment with a watcher on src/, so changes will automatically recompile and remount JS and CSS. Edit [`src/App.svelte`](src/App.svelte) and save to see changes.

## How rendering works

on the JS side: ./build.mjs compiles the js side of things and emits a single `app.js` bundle, which exposes [`start(qt)`](src/main.js#34). This is the mounting point for the app.

on the C++ side: cmake compiles native/ into svelte-qt binary, which locates the app.js bundle, and runs the start command. It manages forwarding Qt events to svelte and painting the window.

```text
.svelte → Svelte compiler + esbuild → JS bundle → QJSEngine
        → logical node tree → C++ bridge → Qt Widgets → screen

Qt signal → Svelte handler → state change → node updates → widget updates
```

- [`build.mjs`](build.mjs) enables Svelte's custom renderer, translates scoped CSS to Qt Style Sheets (QSS), and bundles both. [CMake](CMakeLists.txt) embeds the bundle for standalone runs.
- [`renderer.js`](src/renderer.js) gives Svelte a tree of JavaScript objects instead of a DOM. Fragments and anchors track placement without becoming widgets.
- [`main.js`](src/main.js) batches tree changes into a microtask, maps nodes to [widget descriptions](src/elements.js), and sends changes to the [C++ bridge](native/widgets.cpp). Retained nodes keep their widgets when reordered.
- Qt owns the widgets, handles layout and painting, and sends native signals back to JavaScript. Svelte handles state and reactivity.

## Markup and styles

- **Layout:** `div`, `main`, `header`, and `section` use nested Qt box layouts. Vertical by default; use `direction="row"` or `class="flex"` for rows and `gap={12}` for spacing. Set `align="top-left"` on the root container to align its layout and text to the upper left. No CSS Flexbox or Grid.
- **Content:** Headings, paragraphs, inline formatting, lists, simple table rows, disclosure panels, and local images.
- **Controls:** Buttons, text and password fields, checkboxes, radio buttons, number and range inputs, text areas, single-select lists, and progress bars.
- **Events:** Use `onclick`, `oninput`, or `onchange` with `event.target.value` or `.checked`. Focused widgets support `onkeydown` and `onkeyup` with `event.key`, modifier flags, `repeat`, and `preventDefault()`. No DOM event bubbling, element `bind:value`, or automatic form submission.
- **Styles:** Use component `<style>` blocks or [`theme.css`](src/theme.css). The [translator](src/qt-css.js) supports basic colors, fonts, borders, spacing, and selectors. It rejects unsupported CSS such as `display: flex`.

See [`tests/fixtures/`](tests/fixtures/) for small markup and event examples.

## Hot reload

- Saving under `src/` rebuilds the bundle. A successful build is loaded into the **same Qt process and window**; a failed build leaves the last working UI in place.
- CSS-only changes preserve state when component code is unchanged. Component edits hot-swap the changed component; its local state may reset.
- Shared code changes remount the Svelte app. C++ changes require a rebuild and restart.

## Tests

- `npm test` — JavaScript renderer and CSS tests.
- `cmake --build build --target svelte-qt-test` then `ctest --test-dir build --output-on-failure --parallel 4` — offscreen Qt tests.
- Run all event checks with `ctest --test-dir build --output-on-failure -R '^qt-events$'`.
- Each top-level fixture in `tests/fixtures/` pairs with a named CTest case. [`events.svelte`](tests/fixtures/events.svelte) groups event coverage. Hot reload uses separate fixtures for CSS, component, and shared-code updates. Neither suite depends on `src/App.svelte`.
