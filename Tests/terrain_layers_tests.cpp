#include "editor_state.h"
#include "editor_painting.h"
#include "editor_selection.h"
#include "editor_scene.h"
#include "scene/scene_serializer.h"
#include "scene/scene_player.h"
#include "renderer/sprite_renderer.h"
#include <GLFW/glfw3.h>
#include <glm/gtc/matrix_transform.hpp>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#define CHECK(x) do { if (!(x)) throw std::runtime_error(std::string("Failed at line ") + std::to_string(__LINE__) + ": " + #x); } while (0)

bool equalCell(const TerrainCell& a, const TerrainCell& b) {
    return a.type == b.type && a.spriteName == b.spriteName && a.autotileGroup == b.autotileGroup &&
        a.autotileSpriteIndex == b.autotileSpriteIndex && a.rotation == b.rotation && a.flipX == b.flipX && a.flipY == b.flipY;
}
bool equalLayer(const std::vector<TerrainCell>& a, const std::vector<TerrainCell>& b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i) if (!equalCell(a[i], b[i])) return false;
    return true;
}
bool equalTerrain(const Scene& a, const Scene& b) {
    if (a.grid.cols != b.grid.cols || a.grid.rows != b.grid.rows || a.terrainLayerCount() != b.terrainLayerCount()) return false;
    for (int l = 0; l < a.terrainLayerCount(); ++l) if (!equalLayer(a.getTerrainLayer(l), b.getTerrainLayer(l))) return false;
    return true;
}
Scene makeScene(int w, int h) {
    Scene scene; scene.grid.cellWidth = scene.grid.cellHeight = 16;
    CHECK(scene.resizeTerrain(w, h)); scene.gameViewWidth = w * 16.f; scene.gameViewHeight = h * 16.f;
    return scene;
}
int main(int argc, char** argv) {
    try {
        CHECK(argc == 2);
        const auto root = std::filesystem::absolute(argv[1]);
        const auto output = root / "obj/TerrainLayersTests/output";
        std::filesystem::create_directories(output);
        CHECK(glfwInit()); glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3); glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
        auto* window = glfwCreateWindow(64, 64, "Terrain layer tests", nullptr, nullptr); CHECK(window);
        glfwMakeContextCurrent(window); CHECK(gladLoadGLLoader((GLADloadproc)glfwGetProcAddress));
        AssetManager::Init((root / "Game").string()); std::string message; AssetManager::LoadProjectAssets(message);
        ImGui::CreateContext(); auto& io = ImGui::GetIO(); io.IniFilename = nullptr; io.DisplaySize = {64, 64}; io.DeltaTime = 1.f / 60;
        unsigned char* pixels; int width, height; io.Fonts->GetTexDataAsRGBA32(&pixels, &width, &height);
        EditorState state; state.currentScene = makeScene(5, 5);
        EditorHistory history(state); EditorSelection selection(state, history); EditorPainting painting(state, history, selection);
        state.autotileEnabled = true; state.selectedAutotile = "47Tiles_grass";
        state.brushSize = 3;
        history.beginTerrainHistoryAction(); painting.paintBrush(0, 0, TerrainType::Grass); history.commitTerrainHistoryAction();
        const auto lower = state.currentScene.terrain;
        CHECK(state.currentScene.addTerrainLayer());
        state.selectedTerrainLayer = 1;
        history.beginTerrainHistoryAction(); painting.paintTerrain(0, 0, TerrainType::Grass); history.commitTerrainHistoryAction();
        CHECK(equalLayer(state.currentScene.terrain, lower));
        CHECK(state.currentScene.terrainCell(0, 0, 1)->autotileSpriteIndex == state.autotile.getSpriteIndex(0));
        CHECK(state.currentScene.terrainCell(0, 0, 0)->autotileSpriteIndex == state.autotile.getSpriteIndex(255));
        history.beginTerrainHistoryAction(); painting.paintTerrain(1, 0, TerrainType::Grass); history.commitTerrainHistoryAction();
        CHECK(state.currentScene.terrainCell(0, 0, 1)->autotileSpriteIndex == state.autotile.getSpriteIndex(16));
        CHECK(equalLayer(state.currentScene.terrain, lower));
        const Scene beforeErase = state.currentScene;
        history.beginTerrainHistoryAction(); painting.paintTerrain(1, 0, TerrainType::Empty); history.commitTerrainHistoryAction();
        CHECK(state.currentScene.terrainCell(0, 0, 1)->autotileSpriteIndex == state.autotile.getSpriteIndex(0));
        state.selectedTerrainLayer = 0; history.undoLastAction(); CHECK(equalTerrain(state.currentScene, beforeErase));
        history.redoLastAction(); CHECK(state.currentScene.terrainCell(1, 0, 1)->type == TerrainType::Empty);
        CHECK(equalLayer(state.currentScene.terrain, lower));
        AutotileSet groupA, groupB;
        groupA.connectedGroups.insert("test.B");
        AssetManager::autotileSets["test.A"] = groupA;
        AssetManager::autotileSets["test.B"] = groupB;
        Scene connections = makeScene(3, 3); CHECK(connections.addTerrainLayer());
        connections.terrainCell(0, 0, 1)->autotileGroup = "test.A";
        connections.terrainCell(1, 0, 1)->autotileGroup = "test.B";
        state.autotile.updateNeighbors(0, 0, connections, 1);
        CHECK(connections.terrainCell(0, 0, 1)->autotileSpriteIndex == state.autotile.getSpriteIndex(16));
        CHECK(connections.terrainCell(1, 0, 1)->autotileSpriteIndex == state.autotile.getSpriteIndex(0));
        connections.terrainCell(1, 0, 1)->autotileGroup.clear();
        connections.terrainCell(1, 0, 0)->autotileGroup = "test.B";
        state.autotile.updateTile(0, 0, connections, 1);
        CHECK(connections.terrainCell(0, 0, 1)->autotileSpriteIndex == state.autotile.getSpriteIndex(0));
        std::cout << "PASS: independent grass/path storage, layer-local neighbours, upper-layer erase and history after changing selection\n";

        // The real rectangle UI path commits one action and targets the selected layer.
        state.selectedTerrainLayer = 1;
        auto rectangle = [&](int x1, int y1, int x2, int y2, bool erase) {
            int button = erase ? 1 : 0;
            io.AddMouseButtonEvent(button, true); ImGui::NewFrame();
            painting.handleRectangleTool(x1, y1, true, true, TerrainType::Grass); ImGui::EndFrame();
            io.AddMouseButtonEvent(button, false); ImGui::NewFrame();
            painting.handleRectangleTool(x2, y2, true, true, TerrainType::Grass); ImGui::EndFrame();
        };
        const auto undoCount = state.undoStack.size(); rectangle(-1, -1, 1, 1, false);
        CHECK(state.undoStack.size() == undoCount + 1);
        CHECK(equalLayer(state.currentScene.terrain, lower));
        CHECK(state.currentScene.terrainCell(0, 0, 1)->autotileSpriteIndex == state.autotile.getSpriteIndex(255));
        const Scene rect = state.currentScene;
        history.beginTerrainHistoryAction(); painting.floodFill(0, 0, TerrainType::Empty); history.commitTerrainHistoryAction();
        for (const auto& cell : state.currentScene.getTerrainLayer(1)) CHECK(cell.type == TerrainType::Empty);
        CHECK(equalLayer(state.currentScene.terrain, lower)); history.undoLastAction(); CHECK(equalTerrain(state.currentScene, rect));
        rectangle(-1, -1, 1, 1, true); CHECK(equalLayer(state.currentScene.terrain, lower)); history.undoLastAction(); CHECK(equalTerrain(state.currentScene, rect));
        CHECK(state.currentScene.addTerrainLayer());
        state.selectedTerrainLayer = 2; state.brushSize = 1; state.autotileEnabled = false; state.selectedType = "test-manual";
        state.placementTransform().rotation = 90; state.placementTransform().flipX = true; state.placementTransform().flipY = true;
        history.beginTerrainHistoryAction(); painting.floodFill(0, 0, TerrainType::Dirt); history.commitTerrainHistoryAction();
        for (const auto& cell : state.currentScene.getTerrainLayer(2)) CHECK(cell.rotation == 90 && cell.flipX && cell.flipY && cell.type == TerrainType::Dirt);
        CHECK(equalLayer(state.currentScene.terrain, lower));
        // Same coordinate on different layers must not coalesce into one history record.
        const Scene beforeMixed = state.currentScene;
        history.beginTerrainHistoryAction(); state.selectedTerrainLayer = 0; painting.paintTerrain(0, 0, TerrainType::Empty);
        state.selectedTerrainLayer = 2; painting.paintTerrain(0, 0, TerrainType::Empty); history.commitTerrainHistoryAction();
        history.undoLastAction(); CHECK(equalTerrain(state.currentScene, beforeMixed));
        std::cout << "PASS: rectangle paint/erase, flood-fill, brush, independent transforms and multi-layer undo records\n";

        EditorState resizeState;
        resizeState.currentScene = makeScene(5, 5);
        EditorHistory resizeHistory(resizeState); EditorScene resizeEditor(resizeState, resizeHistory);
        Scene& resized = resizeState.currentScene;
        CHECK(resized.addTerrainLayer()); CHECK(resized.addTerrainLayer());
        for (int layer = 0; layer < 3; ++layer) {
            for (int x : {1, 2}) { auto* c = resized.terrainCell(x, 0, layer); c->type = TerrainType::Grass; c->autotileGroup = "47Tiles_grass"; }
        }
        for (int layer = 0; layer < resized.terrainLayerCount(); ++layer)
            for (int x : {1, 2}) state.autotile.updateTile(x, 0, resized, layer);
        resizeState.gameViewWidth = resizeState.gameViewHeight = 48;
        CHECK(resizeEditor.syncTerrainSize());
        for (int layer = 0; layer < 3; ++layer) CHECK(resized.terrainCell(1, 0, layer)->autotileSpriteIndex == state.autotile.getSpriteIndex(0));
        resizeState.gameViewWidth = 96; resizeState.gameViewHeight = 64;
        CHECK(resizeEditor.syncTerrainSize());
        for (int layer = 0; layer < 3; ++layer) {
            CHECK(resized.terrainCell(1, 0, layer)->type == TerrainType::Grass);
            CHECK(resized.terrainCell(-3, -2, layer)->type == TerrainType::Empty);
        }
        Scene limited = makeScene(1, 1);
        limited.grid.cols = 4'000'000; // A mismatched or oversized grid must be rejected before allocating.
        CHECK(!limited.addTerrainLayer());
        CHECK(!resized.resizeTerrain(0, 3)); CHECK(!resized.resizeTerrain(4000000, 4));
        CHECK(!resized.terrainCell(0, 0, -1)); CHECK(!resized.terrainCell(0, 0, 8));
        std::cout << "PASS: all-layer shrink/grow, exposed-edge correction, centred coordinates and bounds\n";

        const auto map = (output / "layers.map").string(), jsonPath = (output / "layers.json").string();
        CHECK(SceneSerializer::saveBinary(state.currentScene, map)); CHECK(SceneSerializer::saveJSON(state.currentScene, jsonPath));
        Scene binary, jsonScene; CHECK(SceneSerializer::loadBinary(binary, map)); CHECK(SceneSerializer::loadJSON(jsonScene, jsonPath));
        CHECK(equalTerrain(binary, state.currentScene)); CHECK(equalTerrain(jsonScene, state.currentScene));
        json oldJSON; std::ifstream(jsonPath) >> oldJSON; oldJSON.erase("additionalTerrainLayers");
        const auto oldJSONPath = output / "old.json"; std::ofstream(oldJSONPath) << oldJSON;
        CHECK(SceneSerializer::loadJSON(jsonScene, oldJSONPath.string())); CHECK(jsonScene.terrainLayerCount() == 1); CHECK(equalLayer(jsonScene.terrain, lower));
        Scene base = makeScene(3, 3); base.terrain[0].type = TerrainType::Dirt; base.terrain[0].rotation = 270; base.terrain[0].flipY = true;
        CHECK(SceneSerializer::saveBinary(base, (output / "base.map").string()));
        std::ifstream input(output / "base.map", std::ios::binary); std::vector<char> bytes((std::istreambuf_iterator<char>(input)), {});
        bytes.resize(bytes.size() - sizeof(int)); int version = 9; std::memcpy(bytes.data(), &version, sizeof(version));
        { std::ofstream legacy(output / "version9.map", std::ios::binary); legacy.write(bytes.data(), bytes.size()); }
        CHECK(SceneSerializer::loadBinary(binary, (output / "version9.map").string())); CHECK(equalTerrain(binary, base));
        CHECK(SceneSerializer::loadBinary(binary, "maps/starter_area.map")); CHECK(binary.terrainLayerCount() == 1);
        Scene unchanged = state.currentScene;
        json invalid = oldJSON; invalid["additionalTerrainLayers"] = json::array({json::array()}); std::ofstream(output / "invalid.json") << invalid;
        CHECK(!SceneSerializer::loadJSON(unchanged, (output / "invalid.json").string())); CHECK(equalTerrain(unchanged, state.currentScene));
        std::ifstream full(map, std::ios::binary); std::vector<char> truncated((std::istreambuf_iterator<char>(full)), {}); truncated.resize(truncated.size() - 3);
        { std::ofstream f(output / "truncated.map", std::ios::binary); f.write(truncated.data(), truncated.size()); }
        CHECK(!SceneSerializer::loadBinary(unchanged, (output / "truncated.map").string())); CHECK(equalTerrain(unchanged, state.currentScene));
        std::cout << "PASS: v10 binary/JSON layers and transforms, v9/older maps, invalid/truncated-load rollback\n";

        // Compare actual composited pixels, then load the same map through Game's shared player.
        SpriteDefinition dirt; dirt.texturePath = "assets/Tileset.png"; dirt.x = 96; dirt.y = 0; dirt.width = dirt.height = 16;
        SpriteDefinition edge = dirt; edge.x = 0;
        AssetManager::sprites["test.dirt"] = dirt; AssetManager::sprites["test.edge"] = edge;
        Scene visual = makeScene(4, 4); visual.terrainCell(0, 0)->type = TerrainType::Dirt; visual.terrainCell(0, 0)->spriteName = "test.dirt";
        CHECK(visual.addTerrainLayer()); visual.terrainCell(0, 0, 1)->type = TerrainType::Grass; visual.terrainCell(0, 0, 1)->spriteName = "test.edge";
        {
            SpriteRenderer renderer;
            auto capture = [&]() { std::vector<unsigned char> data(64 * 64 * 4); glReadPixels(0, 0, 64, 64, GL_RGBA, GL_UNSIGNED_BYTE, data.data()); CHECK(glGetError() == GL_NO_ERROR); return data; };
            auto draw = [&](const Scene& scene) { glViewport(0, 0, 64, 64); glClearColor(.1f, .1f, .1f, 1); glClear(GL_COLOR_BUFFER_BIT); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); renderer.drawScene(scene, glm::ortho(-32.f, 32.f, -32.f, 32.f), 16, 16); return capture(); };
            const auto upper = draw(visual); Scene lowerOnly = visual; lowerOnly.additionalTerrainLayers.clear(); const auto bottom = draw(lowerOnly);
            int same = 0, different = 0;
            for (int y = 32; y < 48; ++y) for (int x = 32; x < 48; ++x) {
                const int i = (y * 64 + x) * 4;
                if (upper[i] == bottom[i] && upper[i+1] == bottom[i+1] && upper[i+2] == bottom[i+2]) ++same; else ++different;
            }
            CHECK(same > 0 && different > 0);
            const auto visualPath = (output / "visual.map").string(); CHECK(SceneSerializer::saveBinary(visual, visualPath));
            ScenePlayer player(renderer); CHECK(player.loadMainScene(visualPath, message)); glClear(GL_COLOR_BUFFER_BIT); player.render(64, 64); CHECK(capture() == upper);
            *visual.terrainCell(0, 0, 1) = TerrainCell{}; CHECK(draw(visual) == bottom);
        }
        std::cout << "PASS: transparent upper terrain reveals lower pixels; Game player matches editor rendering; erase reveals original ground\n";
        ImGui::DestroyContext(); AssetManager::Shutdown(); glfwDestroyWindow(window); glfwTerminate();
        return 0;
    } catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
