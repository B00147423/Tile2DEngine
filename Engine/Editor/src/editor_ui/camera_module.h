#pragma once
// camera_module.h
#include "editor_ui/editor_imgui_modules.h"
#include <algorithm>
#include <cmath>

struct CameraModule : public EditorImguiModules<CameraModule> {
    float& gameWidth;
    float& gameHeight;
    float& cellWidth;
    float& cellHeight;

    CameraModule(float& w, float& h, float& cw, float& ch)
        : gameWidth(w), gameHeight(h),
        cellWidth(cw), cellHeight(ch) {
    }

    void renderImpl() {
        ImGui::Text("World Size");

        ImGui::DragFloat(
            "Width (units)", &gameWidth,
            1.0f, 1.0f, 100000.0f, "%.0f"
        );

        ImGui::DragFloat(
            "Height (units)", &gameHeight,
            1.0f, 1.0f, 100000.0f, "%.0f"
        );

        gameWidth = std::max(1.0f, gameWidth);
        gameHeight = std::max(1.0f, gameHeight);

        if (cellWidth <= 0.0f || cellHeight <= 0.0f)
            return;

        int columns = static_cast<int>(
            std::ceil(gameWidth / cellWidth)
            );
        int rows = static_cast<int>(
            std::ceil(gameHeight / cellHeight)
            );

        if (ImGui::InputInt("Columns", &columns)) {
            columns = std::max(1, columns);
            gameWidth = columns * cellWidth;
        }

        if (ImGui::InputInt("Rows", &rows)) {
            rows = std::max(1, rows);
            gameHeight = rows * cellHeight;
        }
    }
};
