#include "editor_scene.h"
#include "editor_state.h"
#include "assets/asset_manager.h"
#include <algorithm>
#include <cmath>
#include "editor_history.h"
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>

namespace fs = std::filesystem;
using json = nlohmann::json;

#include "scene/scene_serializer.h"
void EditorScene::newScene(const std::string& name) {
    history.clearEditHistory();
    m_state.selectedEntityIds.clear();
    m_state.currentScene = Scene{};
    m_state.placementLayer = 0;
    m_state.currentScene.path.clear();
    m_state.currentScene.name = name;
    m_state.currentScene.grid.cellWidth = m_state.cellWidth;
    m_state.currentScene.grid.cellHeight = m_state.cellHeight;
    syncTerrainSize();

    m_state.currentScene.gameViewWidth = m_state.gameViewWidth;   // Initialize from editor
    m_state.currentScene.gameViewHeight = m_state.gameViewHeight;  // Initialize from editor
    m_state.entitiesNeedSorting = false; // No need to sort empty list
}

void EditorScene::saveScene(const std::string& path) {
    if (path.empty() || !syncTerrainSize()) return;
    fs::path binaryPath(path);
    binaryPath.replace_extension(".map");
    fs::path jsonPath(binaryPath);
    jsonPath.replace_extension(".json");
    std::error_code error;
    if (binaryPath.has_parent_path())
        fs::create_directories(binaryPath.parent_path(), error);
    if (error) {
        m_state.playMessage = "Could not create the scene folder.";
        return;
    }
    // Sync current editor values to scene before saving
    // Sync grid settings from editor to scene (like gameViewWidth/Height)
    m_state.currentScene.grid.cellWidth = m_state.cellWidth;
    m_state.currentScene.grid.cellHeight = m_state.cellHeight;
    m_state.currentScene.gameViewWidth = m_state.gameViewWidth;
    m_state.currentScene.gameViewHeight = m_state.gameViewHeight;
    m_state.currentScene.name = binaryPath.stem().string();
    // Binary for runtime (fast)
    if (!SceneSerializer::saveBinary(m_state.currentScene, binaryPath.string())) {
        m_state.playMessage = "Could not save scene.";
        return;
    }

    // JSON for debugging readable
    m_state.currentScene.path = binaryPath.generic_string();
    if (!SceneSerializer::saveJSON(m_state.currentScene, jsonPath.string()))
        std::cerr << "Failed to save JSON companion: " << jsonPath << "\n";

    std::cout << "Saved scene: " << m_state.currentScene.name << " → " << path << "\n";
}

void EditorScene::setMainScene() {
    if (m_state.currentScene.path.empty()) return;
    std::ofstream settings("project.json");
    settings << json{{"mainScene", m_state.currentScene.path}}.dump(2);
    settings.close();
    if (!settings) {
        m_state.playMessage = "Could not save project.json.";
        return;
    }
    m_state.mainScenePath = m_state.currentScene.path;
    m_state.playMessage = "Play loads the saved scene. Save edits before playing.";
}

void EditorScene::loadScene(const std::string& path) {
    Scene loaded{};
    if (!SceneSerializer::loadBinary(loaded, path)) {
        std::cerr << "Failed to load binary scene: " << path << "\n";
        return;
    }

    history.clearEditHistory();
    m_state.selectedEntityIds.clear();
    m_state.currentScene = std::move(loaded);
    m_state.placementLayer = 0;
    m_state.currentScene.path = path;

    // Set the name from the path (if the serializer didn't do it)
    m_state.currentScene.name = fs::path(path).stem().string();

    // Sync loaded scene values to editor UI (same pattern as saveScene)
    // Sync grid settings from scene to editor
    m_state.cellWidth = m_state.currentScene.grid.cellWidth;
    m_state.cellHeight = m_state.currentScene.grid.cellHeight;
    // Sync camera view size from scene to editor
    m_state.gameViewWidth = m_state.currentScene.gameViewWidth;
    m_state.gameViewHeight = m_state.currentScene.gameViewHeight;

    // Update camera virtual size when loading scene (not during editing)
    m_state.m_camera.setVirtualSize(m_state.gameViewWidth, m_state.gameViewHeight);

    m_state.entitiesNeedSorting = true;

    std::cout << "Loaded scene: " << m_state.currentScene.name << " (" << path << ")\n";
    std::cout << "  Grid: " << m_state.cellWidth << "x" << m_state.cellHeight << " (rows: " << m_state.currentScene.grid.rows << ", cols: " << m_state.currentScene.grid.cols << ")\n";
    std::cout << "  View: " << m_state.gameViewWidth << "x" << m_state.gameViewHeight << "\n";
}

bool EditorScene::syncTerrainSize() {
    if (!std::isfinite(m_state.cellWidth) || !std::isfinite(m_state.cellHeight) ||
        !std::isfinite(m_state.gameViewWidth) || !std::isfinite(m_state.gameViewHeight) ||
        m_state.cellWidth <= 0 || m_state.cellHeight <= 0 || m_state.gameViewWidth <= 0 || m_state.gameViewHeight <= 0)
        return false;

    const double columns = std::ceil(static_cast<double>(m_state.gameViewWidth) / m_state.cellWidth);
    const double rows = std::ceil(static_cast<double>(m_state.gameViewHeight) / m_state.cellHeight);
    
    if (columns * rows * m_state.currentScene.terrainLayerCount() > 4'000'000) {
        m_state.playMessage = "World is too large for terrain (maximum 4 million cells across all terrain layers).";
        return false;
    }
    if (columns != m_state.currentScene.grid.cols || rows != m_state.currentScene.grid.rows ||
        m_state.currentScene.terrain.size() != static_cast<size_t>(columns * rows)) {
        if (!m_state.currentScene.resizeTerrain(static_cast<int>(columns), static_cast<int>(rows))) {
            return false;
        }
        const auto bounds = m_state.currentScene.terrainBounds();
        for (int layer = 0; layer < m_state.currentScene.terrainLayerCount(); ++layer) {
            for (int y = bounds.bottom; y <= bounds.top; ++y) {
                for (int x = bounds.left; x <= bounds.right; ++x) {
                    m_state.autotile.updateTile(x, y, m_state.currentScene, layer);
                }
            }
        }

        history.clearEditHistory();
    }

    
    m_state.currentScene.grid.cellWidth = m_state.cellWidth;
    m_state.currentScene.grid.cellHeight = m_state.cellHeight;
    m_state.currentScene.gameViewWidth = m_state.gameViewWidth;
    m_state.currentScene.gameViewHeight = m_state.gameViewHeight;
    return true;
}
