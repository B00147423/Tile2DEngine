#pragma once

#include <imgui.h>
#include <string>

namespace EditorUi {
struct PlayBarResult {
    bool stopRequested;
    float height;
};

inline PlayBarResult renderPlayBar(const std::string& sceneName) {
    bool stopRequested = false;
    if (ImGui::BeginMainMenuBar()) {
        stopRequested = ImGui::MenuItem("Stop (Esc)");
        ImGui::Text("Playing: %s", sceneName.c_str());
        ImGui::EndMainMenuBar();
    }
    stopRequested |= ImGui::IsKeyPressed(ImGuiKey_Escape, false);
    return { stopRequested, ImGui::GetFrameHeight() };
}
}
