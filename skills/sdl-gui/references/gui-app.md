# GUI Application Architecture with SDL GUI

Reference for building desktop tools, editors, dashboards and form
applications. Read together with `dist/docs/getting_started.md`,
`dist/docs/core.md`, `dist/docs/patterns.md` and `dist/docs/composites.md`.
All code below uses only `sdl_gui.hpp`.

## Standard layout: resizable single window

The typical tool shell: menu bar on top, navigation sidebar on the left,
content area in the middle, status bar at the bottom. Anchors keep it
responsive:

```cpp
SDLApp app("Tool", 1024, 768, /*resizable=*/true);
GUIManager manager(app.getRenderer(), Viewport{1024, 768});
manager.setTheme(ThemePresets::createDarkTheme());

auto toolbar = manager.create<Panel>(0, 0, 0, 48);
toolbar->setAnchor(Anchor::topBar(0, 0, 0));               // full width, pinned to top (height 48 from ctor)

// sidebar width comes from the constructor; top/bottom margins keep it
// clear of the toolbar and the status bar:
auto sidebar = manager.create<Panel>(0, 0, 200, 0);
sidebar->setAnchor(Anchor::leftSidebar(48, 24));

auto content = manager.create<Panel>(0, 0, 0, 0);
content->setAnchor(Anchor::fill(0));                     // whatever remains

auto statusBar = manager.create<Panel>(0, 0, 0, 24);
statusBar->setAnchor(Anchor::bottomBar(0, 0, 0));

app.run(manager, {40, 42, 54, 255}, [&manager](SDL_Event& e) {
    if (e.type == SDL_EVENT_WINDOW_RESIZED) {
        manager.handleResize(e.window.data1, e.window.data2);
    }
});
```

Anchor presets: `center()`, `fill(m)`, `topBar(top, l, r)`,
`bottomBar(bottom, l, r)`, `leftSidebar(t, b)`, `rightSidebar(t, b)`,
`horizontalStretch(l, r)`, `verticalStretch(t, b)`, `topCenter(top)`,
`bottomRightAt(right, bottom)`, corners with margins, plus the escape hatch
`pinned(h, v, l, t, r, b)`. Anchoring is per-axis enums (`HAnchor::{None,
Left, Center, Right, Stretch}`, `VAnchor::{None, Top, Center, Bottom,
Stretch}`) with integer pixel margins — no fractions. The anchor positions
the element; the element keeps its constructor size unless the axis is
`Stretch`. Create children of a panel with `manager.create<T>(parent, x, y,
...)` (works for widgets whose constructor takes `(x, y, w, h, ...)` after
the manager) — child coordinates are relative to the parent. Widgets without
a rect constructor (e.g. `Label`) become children via
`parent->addChild(std::make_unique<T>(manager, ...))`.

**Automatic relayout**: anchors, docks, `StackLayout`, visibility and size
changes all queue relayout via `invalidateLayout()`; `update()`/`render()`
flush it before drawing. Do not call `relayout_now()` after every change — use
`invalidateLayout()`/`flushLayout()` (or `relayout_now()`) only when the new
geometry must be ready immediately in the same callback. See
`dist/docs/layouts.md`.

## Widget selection by use case

| Use case | Widget | Doc |
|----------|--------|-----|
| Actions | `Button` | widgets/Button.md |
| Containers / grouping | `Panel` (children clipped, optionally draggable) | widgets/Panel.md |
| Static text / titles | `Label` | widgets/Label.md |
| One-line input | `TextInput` (Enter, input lock, focus) | widgets/TextInput.md |
| Multi-line text / logs | `TextArea` | widgets/TextArea.md |
| On/off options | `Checkbox`, `RadioButton` + `RadioGroup` | widgets/Checkbox.md |
| Numeric options | `Slider`, `RangeSlider` (value→label via `linkLabel`, value→variable via `bindSliderValue`, multi-slider `onAnyChange`; builders in `ui_helpers.hpp`: `addTracked`, `addButton`/`addLabel`, `styleCard`, `addLabeledCheckbox`, `makeGrid`, status bars) | widgets/Slider.md |
| Single choice from a list | `ComboBox` (callback: public field `on_selection_changed`) | widgets/ComboBox.md |
| Modal single-choice dialog | `ListDialog` / `ChoiceDialog` (`create` returns top-level dialog; result = selected index or `-1`; disabled rows skipped) | widgets/ListDialog.md |
| Item lists (files, logs) | `ListView` (`addItem`, `setOnRowClick`, `setOnRowActivate`, row metadata `id`/`icon`/colors, `WithId` callbacks) | widgets/ListView.md |
| Tables | `StringGrid` (sorting, selection, cell editing) | widgets/StringGrid.md |
| Tabs (settings pages) | `TabControl` | widgets/TabControl.md |
| Scrollable content | `ScrollArea` (hosts any widget as content) | widgets/ScrollArea.md |
| Progress | `ProgressBar` | widgets/ProgressBar.md |
| Right-click menus | `ContextMenu` | widgets/ContextMenu.md |
| Radial menus / dashboards | `ArcContainer` (children arranged on an arc) | widgets/ArcContainer.md |
| Sprites / loading animations | `AnimatedImage` (sprite sheets) | widgets/AnimatedImage.md |
| Drawing / annotation | `Canvas` (pen color, clear) | widgets/Canvas.md |
| Persistent 2D drawing / custom HUD boards | `Canvas2D` (retained commands: shapes, text, images, clip, transform, `ViewTransform`, `onPaint`) | widgets/Canvas2D.md |
| Static images / pixel art | `Image` (Fit/Stretch/Center/None, nearest scaling) | widgets/Image.md |
| Custom mouse cursor | `Cursor` (9 states, animated sheets, system-cursor mode) | widgets/Cursor.md |
| Shader effects / GPU panels | `ShaderPanel` (requires GPU renderer) | widgets/ShaderPanel.md |
| Win32 menu bar | `MenuBar` (submenus, check/radio, shortcuts, mnemonics) | widgets/MenuBar.md |
| Game world camera | `WorldView` (2D pan + zoom; LMB/MMB drag, wheel zoom around cursor; `Canvas2D` world content) | widgets/WorldView.md |

## Form pattern

Labels + inputs + a submit button; validate on click:

```cpp
auto nameInput = manager.create<TextInput>(300, 60, 200, 30);

auto okBtn = manager.create<Button>(300, 100, 120, 32, "Save");
okBtn->setOnClickCallback([nameInput](GUIElement*) {
    std::string name = nameInput->getText();     // raw pointer is fine:
    // nameInput is top-level and never deleted before the app exits
});
```

Rules of thumb:

- Capture raw pointers only for widgets whose lifetime you control; otherwise
  create `ElementRef` before `std::move` and check `if (ref)`.
- `ComboBox::setSelectedIndex` fires `on_selection_changed` — centralize
  handling there.
- A `ComboBox` inside a clipped/scrollable parent can be cut off; keep it
  top-level or inside a plain panel.
- Automatic relayout handles `setVisible`/`setSize`/anchor changes; don't
  sprinkle `relayout_now()` calls — see `dist/docs/layouts.md`.

## Pointer callbacks, drag and cursor shapes

Prefer element pointer callbacks over parsing raw SDL mouse events, and use
callbacks for widgets that need custom interaction:

```cpp
auto board = manager.create<Canvas2D>(300, 60, 320, 200);
board->setCursorShape(CursorShape::Crosshair);

board->setOnPointerDown([](GUIElement*, const PointerEvent& e) {
    return e.button == PointerButton::Left;   // consume -> no bubbling/legacy handler
});
board->setOnPointerMove([](GUIElement*, const PointerEvent& e) {
    // e.localX/localY is per-recipient; use captureMouse(true) for drags
    return false;
});
board->setOnWheel([](GUIElement*, const PointerEvent& e) {
    return e.wheelY != 0.0f;
});
```

For drags, capture in `handleSelf()` on LMB-down and override
`onDragMove(int x, int y)` / `onMouseCaptureLost()` on a custom widget
(`captureMouse(true)` keeps routing motion outside the bounds; capture is
released automatically on LMB-up or hide/disable/delete).

- `PointerEvent` carries window and local coordinates, button, click count,
  modifiers and wheel deltas. Callbacks bubble from the deepest interactive
  element (visible/enabled/not deleted along the ancestor chain) to ancestors;
  returning `true` consumes the event.
- `setCursorShape(...)` picks the deepest non-`Default` shape among hovered
  interactive elements; query with `manager.getHoveredCursorShape()`.
- `hoverEnter`/`hoverLeave` are notifications (return value ignored), driven
  from the dispatcher's single hit-test; a modal dialog suppresses
  hover/pointer/cursor on the background.

## Dialogs and file access

## Dialogs and file access

```cpp
MessageBox::showInfo(manager, "Saved successfully.");
MessageBox::showError(manager, "Cannot open the file.");

MessageBox::showQuestion(manager, "Save changes?", [] { /* yes */ }, [] { /* no */ });

auto dlg = DialogBox::createWithTitle(manager, "Export", "Choose format",
                                      {"CSV", "JSON", "Cancel"},
                                      [](int idx) { /* 0, 1 or 2 */ });
manager.addElement(std::move(dlg));

FileDialog* fd = FileDialog::createOpen(manager, "Open layout",
    [](const std::string& path) { /* load path */ },
    ".", "*.json");

ColorDialog::create(manager, "Accent color", SDL_Color{98, 114, 164, 255},
                    [](SDL_Color c) { /* apply on OK */ });

ListDialog* pick = ListDialog::create(manager, "Destination", "Pick one", {
    {"north", "North", true, false},
    {"ruins", "Ruins (disabled)", false, false},
    {"south", "South", true, true},
});
pick->setOnSelect([](ListDialog* d, const std::string& id, size_t index) {
    // d->getResult() == index; result is -1 on cancel
});
pick->setOnCancel([](ListDialog*) { /* result -1 */ });
```

- `DialogBox` must be added via `manager.addElement(...)`;
  `MessageBox`, `FileDialog`, `ColorDialog` and `ListDialog`/`ChoiceDialog`
  factories add themselves as top-level overlays and center themselves.
  All share the `ModalDialog` base (`closeWithResult`/`getResult`,
  modal overlay behavior, focus trap, focus save/restore). Generic forms with
  control-id registries: `FormDialog` (`widgets/FormDialog.md`).
- **Modality**: an open, visible dialog (`isModal()`) blocks pointer, wheel,
  keyboard, context-menu, hover and cursor events outside its subtree; nested
  modals form a stack and only the topmost wins. Tab/Shift+Tab cycles only
  inside the dialog; closing/hiding restores the previous focus.
- **Roles**: `Enter`/`KP_ENTER` activates the `DialogButtonRole::Default`
  button via `performClick()`, `Esc` the `Cancel` button (or `onConfirm`/
  `onCancel`). `DialogBox` assigns roles automatically; `FormDialog` has
  `setDefaultButton`/`setCancelButton`; set roles on any button with
  `setDialogButtonRole`.
- **Scrim**: disabled by default; `dialog->setScrimEnabled(true)` (and
  `setScrimColor({0,0,0,140})`) paints a full-viewport backdrop behind the
  dialog.
- `ListDialog` result convention: confirmed selection index (`>= 0`) in
  `getResult()` / `onSelect`, cancel `-1` / `onCancel`; disabled rows are
  skipped and confirmation with no selectable row is a no-op.
- `FileDialog` callback receives the full path; the dialog closes itself.
  Do not store the returned pointer beyond the dialog's lifetime.
- Dialog buttons mark the dialog for deletion — use `ElementRef` if the
  callback must touch other widgets.

## Theming

```cpp
manager.setTheme(ThemePresets::createDarkTheme());   // or Windows95/Light/HighContrast

// per-type tweaks on top of the preset:
Theme& theme = manager.getTheme();
Style s;
s.backgroundColor = {200, 80, 80, 255};
theme.setStyle(ComponentType::Button, ElementState::Hover, s);
```

Widget styles cascade: local style → theme[type][state] → theme[type][Normal]
→ default. Use the convenience setters (`setBackgroundColor`,
`setBorder`, `setBorderRadius`, `setTextColor`) — they mark the widget dirty
automatically. Direct `Style` field mutation requires `markDirty()`.

## Data-centric tools

- Show file lists in `ListView` with double-click activation
  (`setOnRowActivate`); populate/refresh with `clearItems()` + `addItem()`.
- Tables with `StringGrid` — per-cell text, sorting, editable cells, row/cell
  metadata (`id`, icons, colors), batch `setRows`, custom cell draw hook.
- Persistent 2D boards/plots/HUD panels: `Canvas2D` with retained commands and
  `setOnPaint` rebuild when marked dirty; `ViewTransform` for world/view
  coordinates (`widgets/Canvas2D.md`).
- Event logs: `TextArea` (append, word wrap, scrollbar, theme font via
  `TextArea(manager, ...)` or explicit font constructor) or `ListView` with
  auto-scroll.
- Long-running tasks: `ProgressBar` driven by `TimerManager::addTimer(...,
  singleShot=false, ...)` or `AnimationManager` cycling callbacks.
- One-shot delays / polling without a target widget: `manager.after(ms, fn)`,
  `manager.every(ms, fn)`, `manager.cancelTimer(id)` — fired from `update()`.
  Not tied to widget lifetime: capture `ElementRef`, guard restarts
  (see `examples/62_memory.cpp`, `dist/docs/managers.md`).
- Layouts defined in files: `JsonParser`/`SGMLParser` return a widget tree
  from a JSON/XML file — `manager.addElement(std::move(layout))`.
  See `dist/docs/resources.md`.

## Multiple windows

`WindowManager` runs several independent windows, each with its own
`GUIManager`:

```cpp
WindowManager wm;
Window* mainWin = wm.createWindow("Main", 1024, 768, /*resizable=*/true);
mainWin->getGUIManager().setTheme(ThemePresets::createDarkTheme());
auto btn = mainWin->getGUIManager().create<Button>(10, 10, 120, 40, "OK");

while (wm.hasOpenWindows()) {
    wm.processEvents();   // routes events by windowID
    wm.updateAll();
    wm.renderAll();
    wm.cleanupAll();
}
```

Use `Window::setOnResizeCallback` to call `handleResize` on the window's
`GUIManager`. Prefer a single resizable window with anchors for most tools;
`WindowManager` is for genuinely separate windows (main + inspector).

## C API

If the application mixes C: the whole API is exposed in `sdl_gui.h`
(`sdlgui_ctx_t`, `sdlgui_*_create`, ...) — compile with
`gcc -std=c11 -pedantic-errors -I dist -c`, link with `clang++ -lsdl_gui`.
See `dist/docs/c_api.md`.
