/**
 * @file 70_canvas2d_shapes.cpp
 * @brief Canvas2D retained drawing: grid, shapes, polyline, clip, transform, text.
 *
 * The board is rebuilt from onClick/onPaint state (color, scale, clear) and
 * shows local pointer coordinates through a pointer callback + cursor shape.
 */

#include "sdl_app.hpp"
#include "gui_manager.hpp"
#include "theme.hpp"
#include "canvas2d.hpp"
#include "button.hpp"
#include "label.hpp"
#include "slider.hpp"

#include "std.hpp"

namespace {

struct PaletteEntry {
    const char* name;
    SDL_Color color;
};

const PaletteEntry kPalette[] = {
    {"cyan", {70, 190, 220, 255}},
    {"amber", {240, 170, 70, 255}},
    {"violet", {170, 120, 235, 255}},
    {"green", {95, 200, 125, 255}},
};

} // namespace

int main(int, char**) {
    try {
        SDLApp app("Canvas2D - retained shapes and transforms", 820, 590);
        SDL_Renderer* renderer = app.getRenderer();
        GUIManager guiManager(renderer, Viewport{820, 590});
        guiManager.setTheme(Theme::createDefaultTheme());

        int colorIndex = 0;
        int scalePercent = 100;
        int mouseX = -1;
        int mouseY = -1;
        bool cleared = false;

        auto canvas = std::make_unique<Canvas2D>(guiManager, 20, 20, 780, 450);
        Canvas2D* canvasRaw = canvas.get();
        auto canvasRef = guiManager.makeRef(canvasRaw);

        canvasRaw->setCursorShape(CursorShape::Crosshair);
        canvasRaw->setOnPaint([&colorIndex, &scalePercent, &cleared](Canvas2D* c) {
            c->clear();
            const float w = static_cast<float>(c->getWidth());
            const float h = static_cast<float>(c->getHeight());
            c->fillRect(0.0f, 0.0f, w, h, {24, 28, 38, 255});

            const SDL_Color accent = kPalette[colorIndex].color;
            const SDL_Color gridColor{46, 54, 72, 255};
            const SDL_Color textColor{225, 230, 242, 255};

            for (int x = 0; x <= c->getWidth(); x += 40) {
                const float fx = static_cast<float>(x);
                c->line(fx, 0.0f, fx, h, gridColor, 1.0f);
            }
            for (int y = 0; y <= c->getHeight(); y += 40) {
                const float fy = static_cast<float>(y);
                c->line(0.0f, fy, w, fy, gridColor, 1.0f);
            }

            c->text(20.0f, 22.0f, "Canvas2D retained drawing demo", textColor, 18);

            if (cleared) {
                c->text(250.0f, 210.0f, "Canvas cleared - press Redraw", textColor, 18);
                c->strokeRect(240.0f, 200.0f, 300.0f, 50.0f, accent, 2.0f);
                return;
            }

            // Clip region with diagonal hatching that is cut by the clip rect.
            c->pushClip(110.0f, 90.0f, 230.0f, 150.0f);
            c->fillRect(110.0f, 90.0f, 230.0f, 150.0f, {32, 39, 54, 255});
            for (int i = -150; i < 260; i += 18) {
                const float fi = static_cast<float>(i);
                c->line(110.0f + fi, 240.0f, 110.0f + fi + 150.0f, 90.0f, accent, 2.0f, 0.65f);
            }
            c->text(122.0f, 102.0f, "clipped region", textColor, 14);
            c->popClip();
            c->strokeRect(110.0f, 90.0f, 230.0f, 150.0f, accent, 2.0f);

            // Filled and stroked rectangles plus a polyline.
            c->fillRect(440.0f, 80.0f, 150.0f, 95.0f, accent, 0.85f);
            c->strokeRect(440.0f, 80.0f, 150.0f, 95.0f, textColor, 2.0f);
            c->text(452.0f, 92.0f, "filled rect", {20, 24, 32, 255}, 14);

            c->strokeRect(540.0f, 230.0f, 180.0f, 120.0f, accent, 3.0f);
            c->line(440.0f, 230.0f, 720.0f, 230.0f, accent, 2.0f, 0.8f);

            const SDL_FPoint polyline[] = {
                {30.0f, 420.0f}, {90.0f, 350.0f}, {150.0f, 410.0f},
                {220.0f, 340.0f}, {300.0f, 425.0f},
            };
            c->polyline(polyline, accent, 4.0f);
            c->text(40.0f, 432.0f, "polyline", textColor, 14);

            // Transform: a square scaled around its center by the slider.
            const float scale = static_cast<float>(scalePercent) / 100.0f;
            const float cx = 370.0f;
            const float cy = 330.0f;
            c->pushTransform(cx * (1.0f - scale), cy * (1.0f - scale), scale, scale);
            c->fillRect(cx - 45.0f, cy - 45.0f, 90.0f, 90.0f, accent, 0.9f);
            c->strokeRect(cx - 45.0f, cy - 45.0f, 90.0f, 90.0f, textColor, 2.0f / scale);
            c->popTransform();

            char scaleText[64];
            std::snprintf(scaleText, sizeof(scaleText), "scaled square: %.2fx", static_cast<double>(scale));
            c->text(305.0f, 418.0f, scaleText, textColor, 14);
        });

        auto status = std::make_unique<Label>(guiManager, 370, 496, "", 14);
        auto statusRef = guiManager.makeRef(status.get());
        guiManager.addElement(std::move(status));

        auto refreshStatus = [statusRef, &colorIndex, &mouseX, &mouseY]() {
            if (!statusRef) return;
            std::string text = std::string("Color: ") + kPalette[colorIndex].name;
            if (mouseX >= 0 && mouseY >= 0) {
                text += " | Mouse: " + std::to_string(mouseX) + ", " + std::to_string(mouseY);
            } else {
                text += " | Mouse: -, -";
            }
            statusRef->setText(text);
        };

        canvasRaw->setOnPointerMove([&mouseX, &mouseY, refreshStatus](GUIElement*, const PointerEvent& e) {
            mouseX = e.localX;
            mouseY = e.localY;
            refreshStatus();
            return false;
        });
        canvasRaw->setOnHoverLeave([&mouseX, &mouseY, refreshStatus](GUIElement*, const PointerEvent&) {
            mouseX = -1;
            mouseY = -1;
            refreshStatus();
            return false;
        });

        guiManager.addElement(std::move(canvas));
        refreshStatus();

        auto colorBtn = std::make_unique<Button>(guiManager, 20, 486, 110, 38, "Color");
        colorBtn->setOnClickCallback([&colorIndex, &cleared, canvasRef, refreshStatus](GUIElement*) {
            colorIndex = (colorIndex + 1) % static_cast<int>(sizeof(kPalette) / sizeof(kPalette[0]));
            cleared = false;
            if (canvasRef) canvasRef->markCommandsDirty();
            refreshStatus();
        });
        guiManager.addElement(std::move(colorBtn));

        auto clearBtn = std::make_unique<Button>(guiManager, 140, 486, 100, 38, "Clear");
        clearBtn->setOnClickCallback([&cleared, canvasRef](GUIElement*) {
            cleared = true;
            if (canvasRef) canvasRef->markCommandsDirty();
        });
        guiManager.addElement(std::move(clearBtn));

        auto redrawBtn = std::make_unique<Button>(guiManager, 250, 486, 100, 38, "Redraw");
        redrawBtn->setOnClickCallback([&cleared, canvasRef](GUIElement*) {
            cleared = false;
            if (canvasRef) canvasRef->markCommandsDirty();
        });
        guiManager.addElement(std::move(redrawBtn));

        auto scaleLabel = std::make_unique<Label>(guiManager, 20, 540, "Transform scale: 1.00", 14);
        auto scaleLabelRef = guiManager.makeRef(scaleLabel.get());
        guiManager.addElement(std::move(scaleLabel));

        auto scaleSlider = std::make_unique<Slider>(guiManager, 200, 535, 300, 30,
                                                    50, 150, scalePercent, Orientation::Horizontal);
        scaleSlider->setOnChangeCallback([&scalePercent, scaleLabelRef, canvasRef](GUIElement* e) {
            auto* slider = static_cast<Slider*>(e);
            if (!slider) return;
            scalePercent = slider->getValue();
            char text[64];
            std::snprintf(text, sizeof(text), "Transform scale: %.2f",
                          static_cast<double>(scalePercent) / 100.0);
            if (scaleLabelRef) scaleLabelRef->setText(text);
            if (canvasRef) canvasRef->markCommandsDirty();
        });
        guiManager.addElement(std::move(scaleSlider));

        auto hint = std::make_unique<Label>(guiManager, 520, 540,
            "Pointer callback reports local coordinates on the board.", 14);
        guiManager.addElement(std::move(hint));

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
