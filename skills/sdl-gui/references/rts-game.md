# RTS Game Architecture with SDL GUI

Reference for building real-time strategy games. Read together with
`dist/docs/managers.md` (ScreenManager), `dist/docs/patterns.md` and the
widget docs you use. All code below uses only `sdl_gui.hpp`; the game world is
drawn with plain SDL3 calls on the same renderer.

## Division of labor: game world vs. GUI

The library renders **widgets only**. The game world (map, units, particles,
selection box) must be drawn by hand with SDL3 API on the same
`SDL_Renderer*`. The render order decides what is on top:

1. `SDL_RenderClear(renderer)` — clear background,
2. raw SDL3 drawing of the world (`SDL_RenderTexture`, `SDL_RenderGeometry`,
   `SDL_RenderRect`, ...),
3. `manager.render()` — GUI (HUD, menus) on top,
4. `SDL_RenderPresent(renderer)`.

Because widgets render into cached textures, an unchanged HUD costs almost
nothing per frame; only world drawing runs every frame.

### Alternative: WorldView camera + Canvas2D world content

When the world needs camera pan/zoom with less hand-written projection, use
`WorldView` (`dist/docs/widgets/WorldView.md`). It maps
`screen = (world - camera) * zoom`, clamps the camera to the world and
provides:

- **Zoom API**: `setZoom`/`getZoom`, `setZoomLimits(min, max)` (default
  0.25..8), `zoomBy(factor)` (around view center), `zoomAt(vx, vy, factor)`
  (keeps the world point under the cursor), `panBy` (world units),
  `panByScreen` (screen pixels), `centerOn`, `getViewTransform`,
  `worldToScreen`/`screenToWorld` (local viewport coords, rounded).
- **Built-in gestures** (can be toggled with `setPanByDragEnabled`/
  `setWheelZoomEnabled`): LMB/MMB drag on the background pans 1:1 screen
  pixels with mouse capture (continues outside the view); wheel zooms around
  the cursor (`factor = wheelZoomFactor ^ wheelY`, default `1.1`). Clicks on
  world child widgets are left to the child. Keyboard pan is not built in —
  handle arrows/WASD and call `panBy` (see `examples/72_world_zoom.cpp`).
- **Zoomed content — `Canvas2D` in world coordinates**:
  `Canvas2D* canvas = view->createCanvasContent()` creates a transparent
  `Canvas2D` (owned by the view, above legacy children) whose
  `ViewTransform` mirrors camera/zoom. Draw map/units/overlays with retained
  commands in **world coordinates** (`fillRect`, `polyline`, `text`, `image`,
  `pushClip`/`pushTransform`, `setOnPaint` rebuild) — they map exactly like
  `worldToScreen()`. This is the right choice when `zoom != 1`.
- **Legacy `addWorldChild`** widgets are translated by the rounded camera but
  **not scaled** when `zoom != 1`: use them at `zoom == 1` (clickable
  `AnimatedImage` entities, hover tooltips) or switch to `Canvas2D` content
  for zoomed rendering.
- `setOnCameraChanged(cb)` fires only on effective camera/zoom changes
  (clamped no-ops don't fire); convert pointer coords with
  `screenToWorld` after subtracting the view's absolute position; draw
  world-space outlines with `worldToScreen`.
- HUD (`Panel`/`Button`/`Label`, or a `Canvas2D` HUD board) stays top-level;
  the world view is one more top-level element between the background and the
  HUD.

## Screen flow (menu / gameplay / pause)

Use `ScreenManager` with one `Screen` per phase. Create all GUI elements in
`Screen::onEnter`, remove them in `onExit` via `markForDeletion()`
(actual removal happens in `manager.cleanup()`).

```cpp
class GameScreen : public Screen {
public:
    std::string getName() const override { return "Game"; }

    void onEnter(GUIManager& manager) override {
        // HUD: top bar with resources
        m_bar = manager.create<Panel>(0, 0, 0, 40);
        m_bar->setAnchor(Anchor::topBar(0, 0, 0));
        // Label has no rect constructor, so it becomes a child via addChild;
        // create the ElementRef BEFORE transferring ownership:
        auto gold = std::make_unique<Label>(manager, 10, 10, "Gold: 100");
        m_gold = gold.get();
        m_goldRef = manager.makeRef(m_gold);
        m_bar->addChild(std::move(gold));
        // ... more widgets ...
    }

    void onExit(GUIManager&) override {
        // remove everything this screen created (actual removal happens
        // in manager.cleanup() later in the frame):
        if (m_bar) m_bar->markForDeletion();
        m_bar = nullptr;
        m_gold = nullptr;
    }

    bool handleEvent(GUIManager&, const SDL_Event& e) override {
        // game input: camera pan, selection box, keyboard shortcuts
        // return true when the event is consumed by the game
        return m_world.handleEvent(e);
    }

    bool wantsPreProcessEvent() const override { return true; }
    // ^ consume events BEFORE GUI: clicking the map must not also click HUD

    void update(GUIManager& manager) override {
        m_world.update();   // fixed timestep logic, see below
    }

    void render(GUIManager&, SDL_Renderer* renderer) override {
        m_world.render(renderer);   // raw SDL3 drawing (map, units)
    }

private:
    World m_world;
    Panel* m_bar = nullptr;
    Label* m_gold = nullptr;
    ElementRef<Label> m_goldRef;
};
```

Wire-up:

```cpp
GUIContext ctx("RTS", 1280, 720);
GUIManager& manager = ctx.getGUIManager();
ScreenManager screens(manager);
screens.addScreen("menu", std::make_unique<MenuScreen>());
screens.addScreen("game", std::make_unique<GameScreen>());
screens.addScreen("settings", std::make_unique<SettingsScreen>());
screens.changeScreen("menu");
```

Main loop (manual — the game needs control over rendering):

```cpp
bool quit = false;
SDL_Event e;
while (!quit) {
    while (SDL_PollEvent(&e)) {
        if (e.type == SDL_EVENT_QUIT) quit = true;
        screens.handleEvent(e);    // game input first (wantsPreProcessEvent)
        manager.processEvent(e);   // then GUI input
    }
    screens.update();              // game logic (Screen::update)
    manager.update();              // timers, animations, tooltips
    manager.cleanup();
    SDL_SetRenderDrawColor(ctx.getRenderer(), 0, 0, 0, 255);
    SDL_RenderClear(ctx.getRenderer());
    screens.render(ctx.getRenderer());   // world (raw SDL) — or draw before manager.render()
    manager.render();                    // GUI on top
    SDL_RenderPresent(ctx.getRenderer());
}
```

If world drawing lives in `Screen::render()`, call `screens.render()` BEFORE
`manager.render()` so the GUI stays on top.

### Pause and settings overlays

`pushScreen("pause")` overlays the pause screen while the game screen stays in
the background (it receives no events — no need to freeze it manually).
`popScreen()` returns to the game. The pause screen renders on top because
`ScreenManager::render()` draws the stack bottom-up; give pause/settings
screens a semi-transparent `Panel` background (`{0, 0, 0, 180}`).

## Game loop: fixed timestep

Drive simulation with a fixed step and an accumulator; keep GUI updates in
sync:

```cpp
class World {
    static constexpr double kStepMs = 16.666;  // 60 Hz
    double m_accumulator = 0.0;
    uint64_t m_lastTick = SDL_GetPerformanceCounter();

public:
    void update() {
        uint64_t now = SDL_GetPerformanceCounter();
        double elapsed = (now - m_lastTick) * 1000.0 / SDL_GetPerformanceFrequency();
        m_lastTick = now;
        m_accumulator += std::min(elapsed, 250.0);  // clamp: no spiral of death
        while (m_accumulator >= kStepMs) {
            tick();                 // one simulation step (units, economy, AI)
            m_accumulator -= kStepMs;
        }
    }
};
```

For one-shot delayed game events (unit production, cooldowns) use
`TimerManager::addTimer(element, delayMs, /*singleShot=*/true, cb)` — it
fires during `manager.update()`. For repeated ticks use `singleShot=false`.
`AnimationManager::createAnimation` animates `int*`/`float*` properties with
easing — note it holds a RAW pointer to the property: ensure the owning
object outlives the animation.

## Input

- `Screen::handleEvent` receives every `SDL_Event` when the screen is
  active. Handle `SDL_EVENT_MOUSE_MOTION`, `SDL_EVENT_MOUSE_BUTTON_DOWN/UP`
  for camera pan and rubber-band selection (draw the box in `World::render`),
  or let `WorldView` do pan/wheel zoom for the map.
- **Pointer callbacks on widgets**: use `setOnPointerDown/Up/Move/Wheel`,
  `setOnHoverEnter/Leave` instead of raw mouse parsing for custom
  widgets/map overlays (`Canvas2D`, `Panel`, unit widgets). Callbacks bubble
  from the deepest hit interactive element (visible/enabled/not deleted along
  the ancestor chain); returning `true` consumes. For drags use
  `captureMouse(true)` on LMB-down plus virtual `onDragMove(x, y)` /
  `onMouseCaptureLost()` (motion keeps routing outside bounds); `PointerEvent`
  has window and per-recipient local coordinates plus wheel deltas. Set
  `setCursorShape(...)` for crosshair, move, resize, wait etc. — deepest
  non-Default shape wins.
- Override `wantsPreProcessEvent()` returning `true` when the game must see
  clicks before GUI widgets (map clicks vs. HUD buttons). An active modal
  dialog blocks background pointer/keyboard/wheel/hover/cursor events
  regardless of the screen handler.
- Keyboard: `SDL_EVENT_KEY_DOWN` (arrows/WASD for camera, hotkeys for
  building); GUI keyboard focus is separate — buttons handle their own keys.
  `WorldView` has no built-in keyboard pan; call `panBy`/`panByScreen`.
- Gamepad: open with `SDL_OpenGamepad(deviceID)` on
  `SDL_EVENT_GAMEPAD_ADDED`, read axes/buttons in `Screen::handleEvent`;
  see `examples/43_gamepad_controller.cpp` for a D-pad grid + focus pattern.

- On `SDL_EVENT_WINDOW_RESIZED` call `manager.handleResize(w, h)` so anchors
  (HUD) reposition — the rest is handled by automatic relayout
  (`invalidateLayout`/`flushLayout` in `update`/`render`); don't call
  `relayout_now()` per frame.

## HUD patterns

- Resource bar: `Panel` with `Anchor::topBar(h, margin, margin)`, children
  `Label`s positioned relative to the panel. Update values via `ElementRef`
  captured before `std::move`.
- Minimap: a small `Panel` with a `Canvas2D` board (retained rects/dots in
  normalized or map coordinates, rebuilt via `setOnPaint`/`markCommandsDirty`
  only when the world changes), or a raw SDL texture drawn in
  `World::render` under the GUI layer. Click map coordinates via pointer
  callbacks or `screenToWorld`.
- Selection info: `Label` under the top bar, updated on selection change —
  do not update every frame.
- Build menu / unit buttons: `Button` grid inside a `Panel`; each button's
  callback triggers a build order. Use `setTooltip` on buttons for hints.
- Unit health bars: draw with `SDL_RenderRect` in `World::render` (world
  layer) or as `Canvas2D` world commands under `WorldView` — not with
  `ProgressBar` (a widget).
- Production queue / event log: `ListView` (append-only rows, row metadata for
  icons/colors) or `TextArea` (word wrap, scrollbar).

## Dialogs

```cpp
MessageBox::showQuestion(manager, "Quit to menu?",
                         [] { /* yes: screens.changeScreen("menu") */ });
// full custom dialog:
auto dlg = DialogBox::createWithTitle(manager, "Settings", "Pick speed",
                                      {"1x", "2x", "4x"}, [](int idx) { /* ... */ });
manager.addElement(std::move(dlg));

// color picker (factory adds itself, callback fires on OK only):
ColorDialog::create(manager, "Team color", SDL_Color{200, 60, 60, 255},
                    [](SDL_Color c) { /* apply team color */ });

// modal single-choice list (result = selected index or -1 on cancel):
ListDialog* pick = ListDialog::create(manager, "Choose target", "Select one", {
    {"north", "North base", true, false},
    {"ruins", "Ruins (disabled)", false, false},
    {"south", "South base", true, true},
});
pick->setOnSelect([](ListDialog* d, const std::string& id, size_t index) {
    // use id/index; d->getResult() == index
});
pick->setOnCancel([](ListDialog*) { /* result -1 */ });
```

Dialogs are overlays and active modals: an open, visible dialog
(`isModal()`) blocks mouse/wheel/keyboard/context-menu/hover/cursor events
outside its subtree and traps Tab/Shift+Tab; nested dialogs stack with the
topmost one winning. `Enter` triggers the `DialogButtonRole::Default` button
(`performClick()`), `Esc` the `Cancel` button or `onCancel()`; enable a scrim
with `dialog->setScrimEnabled(true)`. Disabled `ListDialog` rows are skipped
and confirmation with no selectable row is a no-op. Do not keep the dialog
pointer in callbacks — it is marked for deletion on button click.

## Performance checklist

- Keep the HUD small and static; update labels only when values change
  (`setText` marks dirty automatically). Use `Canvas2D` retained command
  lists for custom HUD/minimap drawing and rebuild them via `onPaint` only
  when marked dirty.
- Under `WorldView` at `zoom != 1`, draw world content with `Canvas2D`
  (`createCanvasContent`); legacy `addWorldChild` widgets are not scaled.
  `setOnCameraChanged` is for HUD coordinate readouts — avoid heavy work per
  camera change.
- The world is drawn raw every frame — batch geometry with
  `SDL_RenderGeometry` for many units; avoid per-unit `SDL_RenderTexture`
  when possible.
- Do not create/destroy widgets per frame; create in `onEnter`, reuse.
- `AnimationManager` for UI effects; the game sim runs on the fixed step.
- Full-screen shader effects (fog of war, bloom): `ShaderPanel` requires the
  GPU variant `SDLApp(title, w, h, false, GPU_VULKAN)` — set per-frame
  uniforms with `setUniformTime(float)` / `setUniformMouse(x, y)`.
