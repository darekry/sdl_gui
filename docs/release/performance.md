# Pamięć i wydajność

SDL GUI jest zaprojektowane tak, aby tysiące widgetów były normalnym
scenariuszem, a nie testem wytrzymałościowym. Ten dokument opisuje zmierzony
koszt pamięci oraz sposób powtórzenia pomiarów.

## Pamięć przy N widgetach

Pomiar: build **release**, sterownik wideo SDL `dummy` (headless), jedna
wyrenderowana klatka po zbudowaniu scenki. Scenka to deterministyczna
mieszanka widgetów: `Button`, `Label`, `Slider`, `Checkbox`, `TextInput`
oraz `Panel` z zagnieżdżonym `Label`.

| Komponenty | RSS procesu | Z tego widgety | KB / widget |
|-----------:|------------:|---------------:|------------:|
| 100        | 15 MB       | 1 MB           | —           |
| 1 000      | 19 MB       | 3 MB           | ~2,7 KB     |
| 5 000      | 30 MB       | 10 MB          | ~2,1 KB     |
| 10 000     | 43 MB       | 20 MB          | ~2,1 KB     |
| 20 000     | 61 MB       | 41 MB          | ~2,1 KB     |
| 50 000     | 128 MB      | 104 MB         | ~2,1 KB     |

RSS procesu zawiera runtime SDL3, font i tekstury domyślne (baza ~9–13 MB
w zależności od tego, ile poprzednich scenek przetworzył alokator). Wiersz
z 100 widgetami obejmuje stały narzut managera, dlatego `KB / widget` jest
tam niemiarodajne — od 1 000 wzwyż koszt ustala się na **~2 KB na widget**
i pozostaje liniowy, bez progu, w którym nagle zaczyna brakować pamięci.

Od 2026-12-10 style nie zajmują już miejsca w elementach: lokalne
nadpisania i skomponowane style są internowane w globalnym
`StyleRegistry` współdzielonym przez `GUIManager` (jeden 4-bajtowy
`StyleDeltaId` na element zamiast ~1120 B buforów). 100 identycznych
widgetów dzieli jedną deltę i jeden skomponowany styl — tak jak tekstury
w render cache. Koszt na widget spadł z ~4,2 KB do ~2,1 KB.

Reprodukcja:

```bash
./nob -r bench
./output/bench_mem 100 1000 5000 10000 20000 50000
```

`bench_mem` wymusza `SDL_VIDEODRIVER=dummy`, więc działa też pod CI bez
X11/Wayland. Wynik to tabela `widgets / base MB / built MB / rendered /
widgets MB / KB per widget`.

## Wydajność zdarzeń

`bench/bench_gui.cpp` mierzy na prawdziwym oknie sekcje: hover, klik, drag
suwaka, zmianę tekstu, pisanie, create/destroy, resize oraz realistyczną
pętlę ramki. Po refaktorze EventDispatcher/FocusManager (2026-12-10):

- koszt `hover` i `click` nie rośnie z liczbą widgetów w scenie poza samym
  kosztem hit-testu (jeden DFS),
- drag suwaka jest O(1) po rozpoczęciu przeciągania — kolejne `MOTION` nie
  przechodzą przez całe drzewo,
- `cleanup()` i `update()` przy braku pracy są praktycznie darmowe
  (licznik `markForDeletion`, brak prune'owania cache),
- cache tekstur jest per-element i weak — widget jest jedynym właścicielem
  swojej tekstury; brak globalnego budżetu bajtów do zamiatania.

Pomiar na prawdziwym oknie (X11, software GL w CI bywa wolniejszy niż GPU):

```bash
./nob -r bench
./output/bench_gui --widgets 2000 --seconds 5
./output/bench_gui --sweep --seconds 5 --save baseline.json
./output/bench_gui --compare baseline.json
```

## Cache renderowania

Każdy widget renderuje się do własnej tekstury tylko wtedy, gdy jest
`dirty` (`markDirty()`, zmiana stylu, tekstu, rozmiaru). Hover, kursor,
tooltipy i menu nie powodują re-rasteryzacji drzewa. Elementy direct-render
(`Canvas`, `StringGrid`, `ShaderPanel`, `Cursor`) rysują bezpośrednio, więc
nie płacą kosztu tekstury pośredniej.

## Kiedy pamięć rośnie

- **Tekstury cache**: proporcjonalnie do liczby widocznych, zmienionych
  widgetów — nie do liczby wszystkich elementów.
- **Font/tło**: jednorazowo, współdzielone przez `FontManager` i
  `TextureManager` (path cache jest strong, render cache jest weak).
- **Zagnieżdżone panele**: każde dziecko to osobny obiekt; głębokość drzewa
  zwiększa koszt DFS, nie alokacje per klatka.

Jeśli aplikacja tworzy i usuwa widgety w pętli, używaj `markForDeletion()`
+ `cleanup()` (albo `fadeOutAndDelete()`); nie usuwaj elementów ręcznie w
trakcie `processEvent`.
