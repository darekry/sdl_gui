/**
 * @file 71_list_dialog.cpp
 * @brief ListView row metadata + ListDialog/ChoiceDialog + theme switching.
 *
 * The list carries ids, a disabled row, a preselected current row and per-row
 * colors. Buttons open themed modal dialogs and cycle default/dark/high
 * contrast themes. A wrapped Label shows auto-height text layout.
 */

#include "sdl_app.hpp"
#include "gui_manager.hpp"
#include "theme.hpp"
#include "theme_presets.hpp"
#include "list_view.hpp"
#include "button.hpp"
#include "label.hpp"
#include "composite/list_dialog.hpp"

#include "std.hpp"

namespace {

std::string selectionText(size_t row, const std::string& id) {
    return "Selected row " + std::to_string(row) + " (id: " + id + ")";
}

} // namespace

int main(int, char**) {
    try {
        SDLApp app("ListView metadata + ListDialog + themes", 800, 600);
        SDL_Renderer* renderer = app.getRenderer();
        int themeIndex = 0;
        GUIManager guiManager(renderer, Viewport{800, 600});
        guiManager.setTheme(Theme::createDefaultTheme());

        auto status = std::make_unique<Label>(guiManager, 20, 505, "Ready.", 14);
        status->setWrapWidth(760);
        auto statusRef = guiManager.makeRef(status.get());
        guiManager.addElement(std::move(status));

        auto listView = std::make_unique<ListView>(guiManager, 20, 60, 340, 420);
        listView->setShowColumnHeaders(false);
        listView->setShowRowHeaders(false);
        listView->setRowHeight(30);
        listView->setBackgroundColor(ElementState::Normal, {32, 38, 52, 255});

        std::vector<ListView::Item> items;
        {
            RowMetadata meta;
            meta.id = "alpha";
            items.push_back({"Alpha", meta});
        }
        {
            RowMetadata meta;
            meta.id = "beta";
            meta.enabled = false;
            meta.backgroundColor = SDL_Color{58, 62, 72, 255};
            meta.textColor = SDL_Color{130, 134, 146, 255};
            items.push_back({"Beta (disabled row)", meta});
        }
        {
            RowMetadata meta;
            meta.id = "gamma";
            meta.current = true;
            meta.backgroundColor = SDL_Color{44, 82, 138, 255};
            meta.textColor = SDL_Color{232, 240, 255, 255};
            items.push_back({"Gamma (current row)", meta});
        }
        {
            RowMetadata meta;
            meta.id = "delta";
            meta.backgroundColor = SDL_Color{42, 92, 62, 255};
            meta.textColor = SDL_Color{224, 248, 228, 255};
            items.push_back({"Delta (per-row colors)", meta});
        }
        {
            RowMetadata meta;
            meta.id = "epsilon";
            items.push_back({"Epsilon", meta});
        }
        {
            RowMetadata meta;
            meta.id = "zeta";
            items.push_back({"Zeta", meta});
        }
        listView->setItems(std::move(items));
        listView->setColumnWidth(0, 320);
        listView->setSelectedRow(2);

        listView->setOnSelectionChangeWithId(
            [statusRef](StringGrid*, SelectionRange range, const std::string& id) {
                if (statusRef) statusRef->setText(selectionText(range.start.row, id));
            });
        listView->setOnRowActivateWithId(
            [statusRef](ListView*, size_t row, const std::string& id) {
                if (statusRef) {
                    statusRef->setText("Activated " + selectionText(row, id));
                }
            });
        listView->setOnRowClickWithId(
            [statusRef](ListView*, size_t row, const std::string& id) {
                if (statusRef) statusRef->setText("Clicked " + selectionText(row, id));
            });
        guiManager.addElement(std::move(listView));

        auto listBtn = std::make_unique<Button>(guiManager, 390, 60, 220, 40, "Open ListDialog...");
        listBtn->setOnClickCallback([&guiManager, statusRef](GUIElement*) {
            std::vector<ListDialog::Item> items = {
                {"north", "North settlement", true, false},
                {"east", "East settlement", true, false},
                {"ruins", "Ruins (unavailable)", false, false},
                {"south", "South settlement", true, true},
                {"west", "West settlement", true, false},
            };
            ListDialog* dialog = ListDialog::create(guiManager, "Choose destination",
                                                    "Pick one enabled entry.", std::move(items));
            dialog->setOnSelect([statusRef](ListDialog* d, const std::string& id, size_t index) {
                if (statusRef) {
                    statusRef->setText("ListDialog selected id '" + id + "' (index " +
                                       std::to_string(index) + ", result " +
                                       std::to_string(d ? d->getResult() : -2) + ")");
                }
            });
            dialog->setOnCancel([statusRef](ListDialog* d) {
                if (statusRef) {
                    statusRef->setText("ListDialog cancelled (result " +
                                       std::to_string(d ? d->getResult() : -2) + ")");
                }
            });
        });
        guiManager.addElement(std::move(listBtn));

        auto choiceBtn = std::make_unique<Button>(guiManager, 390, 110, 220, 40, "Open ChoiceDialog...");
        choiceBtn->setOnClickCallback([&guiManager, statusRef](GUIElement*) {
            std::vector<ChoiceDialog::Item> items = {
                {"small", "Small map", true, false},
                {"medium", "Medium map", true, true},
                {"huge", "Huge map", true, false},
                {"random", "Random map (disabled)", false, false},
            };
            ChoiceDialog* dialog = ChoiceDialog::create(guiManager, "Map size",
                                                        "ChoiceDialog is an alias for ListDialog.",
                                                        std::move(items));
            dialog->setOnSelect([statusRef](ListDialog*, const std::string& id, size_t index) {
                if (statusRef) {
                    statusRef->setText("ChoiceDialog selected id '" + id + "' (index " +
                                       std::to_string(index) + ")");
                }
            });
            dialog->setOnCancel([statusRef](ListDialog*) {
                if (statusRef) statusRef->setText("ChoiceDialog cancelled");
            });
        });
        guiManager.addElement(std::move(choiceBtn));

        auto themeLabel = std::make_unique<Label>(guiManager, 390, 220, "Theme: Default", 16);
        auto themeLabelRef = guiManager.makeRef(themeLabel.get());
        guiManager.addElement(std::move(themeLabel));

        auto themeBtn = std::make_unique<Button>(guiManager, 390, 160, 220, 40, "Toggle Theme");
        themeBtn->setOnClickCallback([&themeIndex, &guiManager, themeLabelRef, statusRef](GUIElement*) {
            themeIndex = (themeIndex + 1) % 3;
            const char* name = "Default";
            if (themeIndex == 1) {
                guiManager.setTheme(ThemePresets::createDarkTheme());
                name = "Dark";
            } else if (themeIndex == 2) {
                guiManager.setTheme(ThemePresets::createHighContrastTheme());
                name = "High Contrast";
            } else {
                guiManager.setTheme(Theme::createDefaultTheme());
            }
            if (themeLabelRef) themeLabelRef->setText(std::string("Theme: ") + name);
            if (statusRef) statusRef->setText(std::string("Theme switched to ") + name);
        });
        guiManager.addElement(std::move(themeBtn));

        auto wrapped = std::make_unique<Label>(guiManager, 390, 260,
            "Wrapped label: rows carry metadata ids, one disabled row, a current row "
            "and per-row background/text colors. Wrapping keeps this paragraph inside "
            "the narrow column and the height follows the visual line count.",
            14);
        wrapped->setWrapWidth(360);
        guiManager.addElement(std::move(wrapped));

        auto note = std::make_unique<Label>(guiManager, 20, 32,
            "ListView: RowMetadata (id / disabled / current / colors) + WithId callbacks", 16);
        guiManager.addElement(std::move(note));

        bool quit = false;
        SDL_Event e;
        while (!quit) {
            Uint64 frameStart = SDL_GetTicks();
            while (SDL_PollEvent(&e)) {
                if (e.type == SDL_EVENT_QUIT) {
                    quit = true;
                    break;
                }
                if (e.type == SDL_EVENT_WINDOW_RESIZED) {
                    guiManager.handleResize(e.window.data1, e.window.data2);
                    continue;
                }
                guiManager.processEvent(e);
            }
            guiManager.update();
            guiManager.cleanup();
            SDL_SetRenderDrawColor(renderer, 36, 40, 52, 255);
            SDL_RenderClear(renderer);
            guiManager.render();
            SDL_RenderPresent(renderer);
            app.endFrame(frameStart);
        }
    } catch (const std::runtime_error& ex) {
        std::cerr << "Error: " << ex.what() << std::endl;
        return 1;
    }
    return 0;
}
