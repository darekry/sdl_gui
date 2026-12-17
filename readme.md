<div align="center">

# SDL GUI

**A compact C++23 GUI toolkit for SDL3. Build real desktop tools, editors, game menus and debug overlays — with one header, one library and no browser runtime.**

![C++23](https://img.shields.io/badge/C%2B%2B-23-blue)
![SDL3](https://img.shields.io/badge/SDL3-required-2b6cb0)
![License](https://img.shields.io/badge/license-MIT-green)
![Platform](https://img.shields.io/badge/platform-Linux-lightgrey)

[Getting started](docs/release/getting_started.md) · [Documentation](docs/release/index.md) · [Examples](examples/) · [C API](docs/release/c_api.md) · [Performance](docs/release/performance.md)

<img src="docs/images/widgets-demo.webp" alt="SDL GUI demo — tooltips, dropdown, context menu and sliders" width="720">

</div>

## Why SDL GUI

- **SDL3 all the way down.** Widgets draw through `SDL_Renderer` (CPU or GPU). No ImGui-style render backend, no web view, no extra framework to learn.
- **One include, one library.** Ship `sdl_gui.hpp` + `libsdl_gui.a` (or `.so`) and you are done. C projects can use the same library through `sdl_gui.h`.
- **A real retained toolkit.** 25+ widgets with parent/child hierarchy, keyboard focus, pointer capture, tooltips, context menus, drag and drop, and an event dispatcher that does the boring parts correctly.
- **Fast when idle.** Each widget caches its texture and re-rasterizes only when it is dirty. Hover, cursor and tooltips never re-render the tree.
- **Layout that survives resize.** Anchors (`left/center/right/stretch` per axis), dock layout, stack layout and per-widget `layoutChildren()` — no float math, pixels are integers.
- **Themes and states.** `Style` per `Normal / Hover / Pressed / Disabled`, cascading from a global `Theme`. Pick light, dark, or a pixel-accurate Windows 95 bevel theme.
- **Batteries included.** WYSIWYG editor, JSON/XML layout parsers, embedded assets, sprite animation, a custom cursor, and a C API for bindings.

<div align="center">
<img src="docs/images/widgets.png" alt="Widgets: button, checkbox, slider, dropdown, tooltip" width="520">
</div>

## Memory that scales

Measured from a release build with one rendered frame, headless SDL driver, and a deterministic mix of buttons, labels, sliders, checkboxes, text inputs and nested panels:

| Components | Process RSS | GUI widgets | Per widget |
|-----------:|------------:|------------:|-----------:|
| 100        | 15 MB       | 1 MB        | —          |
| 1,000      | 19 MB       | 3 MB        | ~2.7 KB    |
| 5,000      | 30 MB       | 10 MB       | ~2.1 KB    |
| 10,000     | 43 MB       | 20 MB       | ~2.1 KB    |
| 20,000     | 61 MB       | 41 MB       | ~2.1 KB    |
| 50,000     | 128 MB      | 104 MB      | ~2.1 KB    |

The object cost is linear at roughly **2 KB per widget** — styles are interned in a shared registry (one 4-byte delta id per element instead of ~1.1 KB of per-widget style buffers), so 100 identical widgets share one local style, just like they share one cached texture. Rendering adds cached textures for the widgets that are actually visible, which is why the 50,000-widget process is 128 MB rather than 104 MB of objects alone. The process baseline (~9 MB) is SDL3, the default font and the renderer.

Reproduce it yourself:

```bash
./nob -r bench
./output/bench_mem 1000 10000 50000
```

Details and event/throughput benchmarks: [docs/release/performance.md](docs/release/performance.md).

## A quick tour

<table>
  <tr>
    <td><img src="docs/images/win95.png" alt="Windows 95 theme" width="380"><br><sub>Windows 95 bevel theme</sub></td>
    <td><img src="docs/images/color-dialog.png" alt="Color dialog" width="380"><br><sub>Composite ColorDialog (RGB/HSV/HEX)</sub></td>
  </tr>
  <tr>
    <td><img src="docs/images/menu-bar.png" alt="Win32-style menu bar" width="380"><br><sub>Menu bar with submenus, checks and shortcuts</sub></td>
    <td><img src="docs/images/arc-sliders.png" alt="Arc layout with sliders" width="380"><br><sub>ArcContainer: widgets arranged on an arc</sub></td>
  </tr>
  <tr>
    <td><img src="docs/images/minesweeper.png" alt="Minesweeper built with SDL GUI" width="380"><br><sub>A full game UI, no external widgets</sub></td>
    <td><img src="docs/images/theme-win95.png" alt="Runtime theme switching" width="380"><br><sub>Runtime theme switching</sub></td>
  </tr>
</table>

<div align="center">

<img src="docs/images/equalizer.webp" alt="Animated VU meters driven by sliders" width="420">
<img src="docs/images/breakout.webp" alt="Breakout game UI with moving ball and bricks" width="420">

<sub>Animated widgets: VU meters driven by sliders, and a game loop with per-frame physics.</sub>

</div>

## What's inside

| Group | Widgets |
|-------|---------|
| **Controls** | Button, Checkbox, RadioButton, RadioGroup, Slider, RangeSlider, ProgressBar |
| **Text** | TextInput, TextArea (selection, clipboard, word wrap), Label |
| **Data** | StringGrid, ListView, ComboBox, TabControl, ScrollArea, WorldView |
| **Media** | Image, AnimatedImage, Canvas, ShaderPanel, Cursor |
| **Menus** | MenuBar, ContextMenu, MenuList |
| **Containers** | Panel, ArcContainer, CustomControl |
| **Dialogs** | DialogBox, MessageBox, FileDialog, ColorDialog, FormDialog |
| **Systems** | ScreenManager (game screens), WindowManager (multiple OS windows), layout parsers, WYSIWYG editor |

## Quick start

Build the library and the examples:

```bash
cc -o nob nob.c
./nob release      # dist/sdl_gui.hpp, dist/sdl_gui.h, dist/libsdl_gui.a/.so
./nob examples     # build demos into output/
```

A complete application is a few lines:

```cpp
#include "sdl_gui.hpp"

int main(int, char**) {
    GUIContext ctx("Hello SDL GUI", 800, 600);

    auto& gui = ctx.getGUIManager();
    gui.create<Label>(330, 230, "Hello, world!", 28);
    gui.create<Button>(340, 290, 120, 40, "Click me");

    ctx.run();  // events → update → cleanup → render → present
}
```

The public API is in `dist/sdl_gui.hpp`. For CMake, pkg-config and C usage see [Getting started](docs/release/getting_started.md).

## Architecture in one paragraph

`GUIManager` owns a tree of `GUIElement`s, routes events through a single `EventDispatcher` (pointer capture, focus scopes, menu accelerators, hover), and renders cached textures into the SDL renderer. Widgets override `draw()` or use a direct-render path; children are clipped to their parent. Resources are `shared_ptr`-managed (`SharedTexture`, `SharedFont`) with weak render caches, so an element is the only owner of its own texture.

## Documentation

- [Getting started](docs/release/getting_started.md) — install SDL3, build, link, Hello World
- [Core](docs/release/core.md) — `GUIElement`, `GUIManager`, `ElementRef`, lifecycle
- [Widgets](docs/release/widgets/README.md) — every widget with examples
- [Composites](docs/release/composites.md) — dialogs and message boxes
- [Managers & resources](docs/release/managers.md) — fonts, textures, timers, animations
- [Patterns](docs/release/patterns.md) — recommended usage and common pitfalls
- [C API](docs/release/c_api.md) — `sdl_gui.h` reference
- [Performance & memory](docs/release/performance.md) — measured footprints and benchmarks

The `docs/release/` sources are written in Polish; code samples are universal. The `examples/` directory is the fastest way to see an API in context.

## Requirements

- Linux with SDL3, SDL3_image and SDL3_ttf visible through `pkg-config`
- `clang++` with `libc++` and C++23 (`-std=c++23 -stdlib=libc++`)
- `nob.c` for building the repo; any build system for consuming `dist/`

## License

MIT — see [LICENSE](LICENSE).
