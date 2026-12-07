#pragma once

#include "editor_state.h"
#include "editor_painting.h"
#include "editor_scene.h"
#include "editor_scene_drawing.h"
#include "editor_selection.h"
#include "window/window.h"
#include "renderer/sprite_renderer.h"
#include "editor_ui/grid_module.h"
#include "editor_ui/camera_module.h"
#include "editor_ui/asset_module.h"
#include "editor_ui/layer_module.h"

class Editor {
private:
    EditorState m_state;
    Window& m_window;
    EditorHistory history{m_state};
    EditorScene scene{m_state, history};
    EditorSelection selection{m_state, history};
    EditorPainting painting{m_state, history, selection};
    EditorSceneDrawing drawing;

public:
    GridModule grid{m_state.cellWidth, m_state.cellHeight};
    CameraModule camera{m_state.gameViewWidth, m_state.gameViewHeight,
        m_state.cellWidth, m_state.cellHeight};
    AssetModule assets{m_state.assetList, m_state.selectedType,
        m_state.selectedAutotile, m_state.autotileEnabled};
    LayerModule layers{m_state.placementLayer};

    Editor(Window& window, SpriteRenderer& renderer,
        const std::vector<std::string>& textureNames);
    ~Editor();
    Editor(const Editor&) = delete;
    Editor& operator=(const Editor&) = delete;

    bool update();
    void render();
    void setActive(bool active);
    const std::string& getMainScenePath() const { return m_state.mainScenePath; }
    void setPlayMessage(const std::string& message) { m_state.playMessage = message; }

private:
    static void staticScrollCallback(GLFWwindow* window, double xoffset, double yoffset);
    static void staticMouseButtonCallback(GLFWwindow* window, int button, int action, int mods);
    static void staticCursorPosCallback(GLFWwindow* window, double xpos, double ypos);
    void setupCallbacks();
    void processViewportInput();
    bool renderMainMenuBar();
    void renderImGuiPanel();
    void renderScenePanel();
    void openSceneDialog();
    void saveSceneDialog();
};
