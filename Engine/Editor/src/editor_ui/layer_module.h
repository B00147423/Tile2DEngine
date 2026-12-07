#pragma once
#include "editor_ui/editor_imgui_modules.h"
#include "imgui.h"

struct LayerModule : public EditorImguiModules<LayerModule> {
    int& placementLayer;

    LayerModule(int& layer) : placementLayer(layer) {}

    void renderImpl() {
        ImGui::SliderInt("Layer", &placementLayer, 0, 10);
        ImGui::Text("Placing on layer: %d", placementLayer);
        ImGui::Separator();
    }
};
