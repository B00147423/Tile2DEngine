#include "Editor.h"
#include "SceneSerializer.h"
#include <cmath>
void Editor::newScene(const std::string& name) {
    resetTerrainHistory();
    currentScene = Scene{};
    currentScene.path.clear();
    currentScene.name = name;
    currentScene.grid.cellWidth = cellWidth;
    currentScene.grid.cellHeight = cellHeight;
    syncTerrainSize();

    currentScene.gameViewWidth = gameViewWidth;   // Initialize from editor
    currentScene.gameViewHeight = gameViewHeight;  // Initialize from editor
    entitiesNeedSorting = false; // No need to sort empty list
}

void Editor::saveScene(const std::string& path) {
    if (path.empty() || !syncTerrainSize()) return;
    fs::path binaryPath(path);
    binaryPath.replace_extension(".map");
    fs::path jsonPath(binaryPath);
    jsonPath.replace_extension(".json");
    std::error_code error;
    if (binaryPath.has_parent_path())
        fs::create_directories(binaryPath.parent_path(), error);
    if (error) {
        playMessage = "Could not create the scene folder.";
        return;
    }
    // Sync current editor values to scene before saving
    // Sync grid settings from editor to scene (like gameViewWidth/Height)
    currentScene.grid.cellWidth = cellWidth;
    currentScene.grid.cellHeight = cellHeight;
    currentScene.gameViewWidth = gameViewWidth;
    currentScene.gameViewHeight = gameViewHeight;
    currentScene.name = binaryPath.stem().string();
    // Binary for runtime (fast)
    if (!SceneSerializer::saveBinary(currentScene, binaryPath.string())) {
        playMessage = "Could not save scene.";
        return;
    }

    // JSON for debugging readable
    currentScene.path = binaryPath.generic_string();
    if (!SceneSerializer::saveJSON(currentScene, jsonPath.string()))
        std::cerr << "Failed to save JSON companion: " << jsonPath << "\n";

    std::cout << "Saved scene: " << currentScene.name << " → " << path << "\n";
}

void Editor::setMainScene() {
    if (currentScene.path.empty()) return;
    std::ofstream settings("project.json");
    settings << json{{"mainScene", currentScene.path}}.dump(2);
    settings.close();
    if (!settings) {
        playMessage = "Could not save project.json.";
        return;
    }
    mainScenePath = currentScene.path;
    playMessage = "Play loads the saved scene. Save edits before playing.";
}

void Editor::loadScene(const std::string& path) {
    Scene loaded{};
    if (!SceneSerializer::loadBinary(loaded, path)) {
        std::cerr << "Failed to load binary scene: " << path << "\n";
        return;
    }

    resetTerrainHistory();
    currentScene = std::move(loaded);
    currentScene.path = path;

    // Set the name from the path (if the serializer didn't do it)
    currentScene.name = fs::path(path).stem().string();

    // Sync loaded scene values to editor UI (same pattern as saveScene)
    // Sync grid settings from scene to editor
    cellWidth = currentScene.grid.cellWidth;
    cellHeight = currentScene.grid.cellHeight;
    // Sync camera view size from scene to editor
    gameViewWidth = currentScene.gameViewWidth;
    gameViewHeight = currentScene.gameViewHeight;

    // Update camera virtual size when loading scene (not during editing)
    m_camera.setVirtualSize(gameViewWidth, gameViewHeight);

    entitiesNeedSorting = true;

    std::cout << "Loaded scene: " << currentScene.name << " (" << path << ")\n";
    std::cout << "  Grid: " << cellWidth << "x" << cellHeight << " (rows: " << currentScene.grid.rows << ", cols: " << currentScene.grid.cols << ")\n";
    std::cout << "  View: " << gameViewWidth << "x" << gameViewHeight << "\n";
}

bool Editor::syncTerrainSize() {
    if (!std::isfinite(cellWidth) || !std::isfinite(cellHeight) ||
        !std::isfinite(gameViewWidth) || !std::isfinite(gameViewHeight) ||
        cellWidth <= 0 || cellHeight <= 0 || gameViewWidth <= 0 || gameViewHeight <= 0)
        return false;
    const double columns = std::ceil(static_cast<double>(gameViewWidth) / cellWidth);
    const double rows = std::ceil(static_cast<double>(gameViewHeight) / cellHeight);
    if (columns * rows > 4'000'000) {
        playMessage = "World is too large for terrain (maximum 4 million cells).";
        return false;
    }
    if (columns != currentScene.grid.cols || rows != currentScene.grid.rows ||
        currentScene.terrain.size() != static_cast<size_t>(columns * rows)) {
        if (!currentScene.resizeTerrain(static_cast<int>(columns), static_cast<int>(rows)))
            return false;
        resetTerrainHistory();
    }
    currentScene.grid.cellWidth = cellWidth;
    currentScene.grid.cellHeight = cellHeight;
    currentScene.gameViewWidth = gameViewWidth;
    currentScene.gameViewHeight = gameViewHeight;
    return true;
}

void Editor::resetTerrainHistory() {
    undoStack.clear();
    redoStack.clear();
    currentAction.clear();
    paintingStroke = false;
    strokeButton = -1;
    draggingRectangle = false;
}
