#include "../src/editor/editor_painting.h"
#include "../src/editor/editor_scene.h"
#include "../src/editor/editor_scene_drawing.h"
#include "../src/editor/editor_selection.h"
#include "../src/editor/editor_history.h"
#include "../src/editor/editor_state.h"
#include "../src/editor/asset_manager.h"
#include <chrono>
#include <filesystem>
#include <iostream>
#include <stdexcept>

static void check(bool passed, const char* message) {
    if (!passed) throw std::runtime_error(message);
}

int main() {
    try {
        EditorState state;
        EditorHistory history(state);
        EditorScene scene(state, history);
        EditorSelection selection(state, history);
        EditorPainting painting(state, history, selection);
        state.gameViewWidth = state.gameViewHeight = 128.0f;
        scene.newScene("Component smoke");
        check(state.currentScene.grid.cols == 8 && state.currentScene.grid.rows == 8,
            "New scene must use the shared grid settings");

        state.selectedType = "test terrain";
        state.brushSize = 3;
        history.beginTerrainHistoryAction();
        painting.paintBrush(0, 0, TerrainType::Grass);
        history.commitTerrainHistoryAction();
        check(state.undoStack.size() == 1, "A brush stroke must be one undo action");
        check(painting.getTerrainCell(-1, -1)->type == TerrainType::Grass,
            "Brush must paint the shared scene");
        history.undoLastAction();
        check(painting.getTerrainCell(0, 0)->type == TerrainType::Empty,
            "Undo must restore painted terrain");
        history.redoLastAction();
        check(painting.getTerrainCell(1, 1)->type == TerrainType::Grass,
            "Redo must restore the whole brush stroke");
        history.beginTerrainHistoryAction();
        painting.floodFill(0, 0, TerrainType::Dirt);
        history.commitTerrainHistoryAction();
        check(painting.getTerrainCell(1, 1)->type == TerrainType::Dirt &&
            painting.getTerrainCell(2, 2)->type == TerrainType::Empty,
            "Flood fill must stop at the terrain boundary");

        // CPU-only texture loading is enough for placement and hit testing.
        const std::string texture = "src/assets/Tree1.png";
        check(AssetManager::LoadTextureAsync(texture).get() != nullptr,
            "Test texture must load");
        SpriteDefinition sprite;
        sprite.texturePath = texture;
        sprite.width = sprite.height = 16;
        AssetManager::sprites["component smoke object"] = sprite;
        state.selectedType = "component smoke object";
        painting.placeTile(0, 0);
        history.commitObjectHistoryAction();
        check(state.currentScene.entities.size() == 1, "Object placement must add an entity");
        const Entity entity = state.currentScene.entities.front();
        const auto bounds = getSpriteWorldBounds(entity, sprite, state.cellWidth, state.cellHeight);
        check(selection.findObjectAtWorldPoint({(bounds.left + bounds.right) * 0.5f,
            (bounds.bottom + bounds.top) * 0.5f}) == entity.id,
            "Selection must hit the placed object");
        state.selectedEntityIds = {entity.id};
        selection.deleteSelectedEntities();
        check(state.currentScene.entities.empty(), "Delete must remove selected objects");
        history.undoLastAction();
        check(state.currentScene.entities.size() == 1 && selection.isEntitySelected(entity.id),
            "Undo delete must restore the object and its selection");
        history.redoLastAction();
        check(state.currentScene.entities.empty(), "Redo delete must remove the object again");
        history.undoLastAction();

        const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
        const auto path = std::filesystem::temp_directory_path() /
            ("tile2d-editor-components-" + std::to_string(stamp) + ".map");
        scene.saveScene(path.string());
        check(std::filesystem::exists(path), "Scene save must write the map");
        scene.newScene("Empty");
        check(state.currentScene.entities.empty() && state.undoStack.empty(),
            "New scene must clear objects and history");
        scene.loadScene(path.string());
        check(state.currentScene.entities.size() == 1 &&
            painting.getTerrainCell(0, 0)->type == TerrainType::Dirt,
            "Scene load must restore objects and painted terrain");
        check(state.undoStack.empty() && state.selectedEntityIds.empty(),
            "Scene load must reset history and selection");
        auto jsonPath = path;
        jsonPath.replace_extension(".json");
        std::filesystem::remove(path);
        std::filesystem::remove(jsonPath);
        AssetManager::Shutdown();
        std::cout << "Editor component smoke checks passed.\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
