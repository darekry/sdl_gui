<div align="center">

# SDL GUI

**Kompaktowy toolkit GUI w C++23 dla SDL3. Buduj prawdziwe narzędzia desktopowe, edytory, menu gier i debug overlaye — z jednym nagłówkiem, jedną biblioteką i bez przeglądarki w tle.**

![C++23](https://img.shields.io/badge/C%2B%2B-23-blue)
![SDL3](https://img.shields.io/badge/SDL3-required-2b6cb0)
![License](https://img.shields.io/badge/license-MIT-green)
![Platform](https://img.shields.io/badge/platform-Linux-lightgrey)

[Pierwsze kroki](docs/release/getting_started.md) · [Dokumentacja](docs/release/index.md) · [Przykłady](examples/) · [C API](docs/release/c_api.md) · [Wydajność](docs/release/performance.md)

<img src="docs/images/widgets-demo.webp" alt="SDL GUI — tooltipy, lista rozwijana, menu kontekstowe i suwaki" width="720">

</div>

## Dlaczego SDL GUI

- **Wszystko na SDL3.** Widgety rysują przez `SDL_Renderer` (CPU albo GPU). Żadnego własnego backendu renderera, web view ani dodatkowego frameworka do nauki.
- **Jeden include, jedna biblioteka.** `sdl_gui.hpp` + `libsdl_gui.a` (lub `.so`) i gotowe. Projekty w C korzystają z tej samej biblioteki przez `sdl_gui.h`.
- **Prawdziwy retained toolkit.** 25+ widgetów z hierarchią rodzic/dziecko, fokusem klawiatury, pointer capture, tooltipami, menu kontekstowym, drag & drop i dispatcherem zdarzeń, który robi nudną robotę poprawnie.
- **Szybki, gdy nic się nie dzieje.** Każdy widget cache'uje swoją teksturę i przerysowuje się tylko gdy jest dirty. Hover, kursor i tooltipy nie re-renderują drzewa.
- **Layout odporny na resize.** Anchor (`left/center/right/stretch` per oś), dock, stack i własne `layoutChildren()` — bez floatów, marginesy w pikselach.
- **Motywy i stany.** `Style` per `Normal / Hover / Pressed / Disabled`, kaskadowany z globalnego `Theme`. Jasny, ciemny albo pixel-perfect motyw Windows 95 z bevelami.
- **Baterie w zestawie.** Edytor WYSIWYG, parsery layoutu JSON/XML, osadzane assety, animacje sprite'ów, własny kursor i C API do bindingów.

<div align="center">
<img src="docs/images/widgets.png" alt="Button, checkbox, slider, lista rozwijana, tooltip" width="520">
</div>

## Pamięć, która się skaluje

Pomiar z builda release, jedna wyrenderowana klatka, headless SDL i deterministyczna mieszanka buttonów, labeli, suwaków, checkboxów, pól tekstowych i zagnieżdżonych paneli:

| Komponenty | RSS procesu | Widgety | Na widget |
|-----------:|------------:|--------:|----------:|
| 100        | 15 MB       | 1 MB    | —         |
| 1 000      | 19 MB       | 3 MB    | ~2,7 KB   |
| 5 000      | 30 MB       | 10 MB   | ~2,1 KB   |
| 10 000     | 43 MB       | 20 MB   | ~2,1 KB   |
| 20 000     | 61 MB       | 41 MB   | ~2,1 KB   |
| 50 000     | 128 MB      | 104 MB  | ~2,1 KB   |

Koszt obiektów jest liniowy i wynosi około **2 KB na widget** — style są internowane we współdzielonym rejestrze (jeden 4-bajtowy identyfikator delty na element zamiast ~1,1 KB buforów stylów na widget), więc 100 identycznych widgetów dzieli jeden lokalny styl, tak jak jedną teksturę z cache'a. Renderowanie dokłada cache'owane tekstury dla widgetów, które są faktycznie widoczne — dlatego proces z 50 000 widgetów zajmuje 128 MB, a nie 104 MB samych obiektów. Baza procesu (~9 MB) to SDL3, domyślny font i renderer.

Powtórz pomiar:

```bash
./nob -r bench
./output/bench_mem 1000 10000 50000
```

Szczegóły i benchmarki zdarzeń: [docs/release/performance.md](docs/release/performance.md).

## Krótka wycieczka

<table>
  <tr>
    <td><img src="docs/images/win95.png" alt="Motyw Windows 95" width="380"><br><sub>Motyw Windows 95 z bevelami</sub></td>
    <td><img src="docs/images/color-dialog.png" alt="ColorDialog" width="380"><br><sub>ColorDialog (RGB/HSV/HEX)</sub></td>
  </tr>
  <tr>
    <td><img src="docs/images/menu-bar.png" alt="Pasek menu w stylu Win32" width="380"><br><sub>MenuBar: podmenu, checki, skróty</sub></td>
    <td><img src="docs/images/arc-sliders.png" alt="Widgety na łuku" width="380"><br><sub>ArcContainer: widgety na łuku</sub></td>
  </tr>
  <tr>
    <td><img src="docs/images/minesweeper.png" alt="Saper zbudowany na SDL GUI" width="380"><br><sub>Pełny UI gry, bez zewnętrznych widgetów</sub></td>
    <td><img src="docs/images/theme-win95.png" alt="Zmiana motywu w runtime" width="380"><br><sub>Zmiana motywu w runtime</sub></td>
  </tr>
</table>

<div align="center">

<img src="docs/images/equalizer.webp" alt="Animowane VU-metry sterowane suwakami" width="420">
<img src="docs/images/breakout.webp" alt="Breakout: ruchoma kulka i cegły" width="420">

<sub>Animowane widgety: VU-metry sterowane suwakami i pętla gry z fizyką per-klatka.</sub>

</div>

## Co jest w środku

| Grupa | Widgety |
|-------|---------|
| **Kontrolki** | Button, Checkbox, RadioButton, RadioGroup, Slider, RangeSlider, ProgressBar |
| **Tekst** | TextInput, TextArea (selekcja, schowek, zawijanie), Label |
| **Dane** | StringGrid, ListView, ComboBox, TabControl, ScrollArea, WorldView |
| **Media** | Image, AnimatedImage, Canvas, ShaderPanel, Cursor |
| **Menu** | MenuBar, ContextMenu, MenuList |
| **Kontenery** | Panel, ArcContainer, CustomControl |
| **Dialogi** | DialogBox, MessageBox, FileDialog, ColorDialog, FormDialog |
| **Systemy** | ScreenManager (ekrany gier), WindowManager (wiele okien), parsery layoutu, edytor WYSIWYG |

## Szybki start

Zbuduj bibliotekę i przykłady:

```bash
cc -o nob nob.c
./nob release      # dist/sdl_gui.hpp, dist/sdl_gui.h, dist/libsdl_gui.a/.so
./nob examples     # buduje dema do output/
```

Kompletna aplikacja to kilka linijek:

```cpp
#include "sdl_gui.hpp"

int main(int, char**) {
    GUIContext ctx("Hello SDL GUI", 800, 600);

    auto& gui = ctx.getGUIManager();
    gui.create<Label>(330, 230, "Hello, world!", 28);
    gui.create<Button>(340, 290, 120, 40, "Click me");

    ctx.run();  // eventy → update → cleanup → render → present
}
```

Publiczne API jest w `dist/sdl_gui.hpp`. Linkowanie, CMake, pkg-config i C: [Pierwsze kroki](docs/release/getting_started.md).

## Architektura w jednym akapicie

`GUIManager` trzyma drzewo `GUIElement`ów, przepuszcza zdarzenia przez jeden `EventDispatcher` (pointer capture, focus scope, akceleratory menu, hover) i renderuje cache'owane tekstury do renderera SDL. Widgety nadpisują `draw()` albo korzystają ze ścieżki direct-render; dzieci są przycinane do rodzica. Zasoby są zarządzane przez `shared_ptr` (`SharedTexture`, `SharedFont`) ze słabym cache'em renderowania — element jest jedynym właścicielem swojej tekstury.

## Dokumentacja

- [Pierwsze kroki](docs/release/getting_started.md) — instalacja SDL3, build, linkowanie, Hello World
- [Core](docs/release/core.md) — `GUIElement`, `GUIManager`, `ElementRef`, cykl życia
- [Widgety](docs/release/widgets/README.md) — każdy widget z przykładami
- [Kompozyty](docs/release/composites.md) — dialogi i komunikaty
- [Menedżery i zasoby](docs/release/managers.md) — fonty, tekstury, timery, animacje
- [Wzorce](docs/release/patterns.md) — zalecane użycie i typowe pułapki
- [C API](docs/release/c_api.md) — referencja `sdl_gui.h`
- [Pamięć i wydajność](docs/release/performance.md) — zmierzone zużycie i benchmarki

Katalog `examples/` to najszybszy sposób zobaczenia API w kontekście.

## Wymagania

- Linux z SDL3, SDL3_image i SDL3_ttf widocznymi przez `pkg-config`
- `clang++` z `libc++` i C++23 (`-std=c++23 -stdlib=libc++`)
- `nob.c` do budowy repo; dowolny system budowania do konsumpcji `dist/`

## Licencja

MIT — zobacz [LICENSE](LICENSE).
