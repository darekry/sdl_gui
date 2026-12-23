# Widgety

Kompletna lista widgetów biblioteki SDL GUI. Każdy widget dziedziczy po
`GUIElement` (wspólne API — patrz [core.md](../core.md)), a te oznaczone
„(Panel)" dodatkowo po `Panel` (kontener, dzieci, przeciąganie).

## Podstawowe

| Widget | Opis |
|--------|------|
| [Button](Button.md) | Przycisk z obsługą kliknięcia, hover i fokusu klawiatury (Enter/Space) |
| [Checkbox](Checkbox.md) | Przełącznik tak/nie z fokusem klawiatury (Space) |
| [Label](Label.md) | Statyczny tekst; może być dzieckiem dowolnego widgetu |
| [Panel](Panel.md) | Kontener na inne elementy; opcjonalnie przeciągalny |
| [ProgressBar](ProgressBar.md) | Pasek postępu (poziomy/pionowy), opcjonalny tekst procentowy |
| [RadioButton](RadioButton.md) | Pojedynczy przycisk opcji (do użycia z RadioGroup) |
| [RadioGroup](RadioGroup.md) | (Panel) Grupa opcji wyboru jednej z wielu |

## Suwaki

| Widget | Opis |
|--------|------|
| [Slider](Slider.md) | (Panel) Suwak jednej wartości; przeciąganie, klik, kółko myszy |
| [RangeSlider](RangeSlider.md) | (Panel) Suwak zakresu (dolna/górna wartość), np. filtr cen |

## Tekst

| Widget | Opis |
|--------|------|
| [TextEditable](TextEditable.md) | Baza edycji tekstu: selekcja, clipboard, kursor (nie używać bezpośrednio) |
| [TextInput](TextInput.md) | Jednolinijkowe pole tekstowe; Enter, blokada, fokus |
| [TextArea](TextArea.md) | Wielolinijkowy edytor tekstu z zawijaniem wierszy |

## Dane i listy

| Widget | Opis |
|--------|------|
| [StringGrid](StringGrid.md) | (Panel) Tabela komórek tekstowych: sortowanie, selekcja, edycja |
| [ListView](ListView.md) | (StringGrid) Prosta lista wierszy z klik/aktywacją |
| [ComboBox](ComboBox.md) | Rozwijana lista wyboru jednej opcji |
| [TabControl](TabControl.md) | (Panel) Zakładki z osobnym panelem zawartości per tab |
| [ScrollArea](ScrollArea.md) | (Panel) Przewijany obszar z dowolną zawartością |
| [WorldView](WorldView.md) | (Panel) Kamera 2D na świat gry z zoomem: pan, gesty LMB/MMB, kółko, zawartość Canvas2D w koordynatach świata |
| [Canvas2D](Canvas2D.md) | (Panel) Retencjonowana lista komend 2D: kształty, tekst, obrazy, clip/transform/ViewTransform, `onPaint` |

## Media i specjalne

| Widget | Opis |
|--------|------|
| [AnimatedImage](AnimatedImage.md) | Animacje z sprite sheet; play/pause/stop, skalowanie |
| [Image](Image.md) | Statyczny obrazek z `TextureManager` (Fit/Stretch/Center/None, nearest dla pixel art) |
| [Canvas](Canvas.md) | Rysowanie odręczne myszą (pen color, clear) |
| [Cursor](Cursor.md) | Własny kursor myszy (statyczny/animowany, stany, hotspot) |
| [ArcContainer](ArcContainer.md) | Układa dzieci na łuku (np. menu kołowe, radary) |
| [ShaderPanel](ShaderPanel.md) | Panel z shaderem fragmentowym (wymaga GPU/Vulkan) |
| [ContextMenu](ContextMenu.md) | Menu kontekstowe po kliknięciu prawym przyciskiem |
| [MenuBar](MenuBar.md) | Górny pasek menu (Win32): podmenu, check/radio, skróty, mnemoniki, Alt/F10 (`MenuPopup` dokumentowany w tej stronie) |
| [MenuList](MenuList.md) | (Panel) Modalna lista MenuZ: kolumny, disabled, preselekcja, timer |
| [CustomControl](CustomControl.md) | (Panel) Kontrolka owner-draw: hooki draw/event, `notify_command` |

## Kompozyty (gotowe dialogi)

[composites.md](../composites.md) — DialogBox, MessageBox, FileDialog,
[ColorDialog](ColorDialog.md), [FormDialog](FormDialog.md),
[ListDialog](ListDialog.md) (alias `ChoiceDialog`)
(wspólna baza modalna: `ModalDialog` w `composites.md`).
