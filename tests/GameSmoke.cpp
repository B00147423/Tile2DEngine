#include "game/Game.h"
#include "SpriteRenderer.h"
#include "editor/AssetManager.h"
#include "editor/SceneSerializer.h"
#include <GLFW/glfw3.h>
#include <cassert>
#include <filesystem>
#include <iostream>

int main() {
    assert(glfwInit());
    glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    auto* window = glfwCreateWindow(128, 128, "Runtime smoke test", nullptr, nullptr);
    assert(window);
    glfwMakeContextCurrent(window);
    assert(gladLoadGLLoader((GLADloadproc)glfwGetProcAddress));
    AssetManager::Init();
    std::string error;
    const auto names = AssetManager::LoadProjectAssets(error);
    assert(!names.empty());
    assert(!AssetManager::sprites.empty());
    const auto folder = std::filesystem::temp_directory_path() /
        ("tile2d-smoke-" + std::to_string(reinterpret_cast<uintptr_t>(window)));
    assert(std::filesystem::create_directory(folder));
    const auto file = folder / "main.map";
    {
        SpriteRenderer renderer;
        Game game(renderer);
        assert(!game.loadMainScene((folder / "missing.map").string(), error));
        assert(!error.empty());
        Scene scene{};
        scene.name = "test";
        scene.grid = {16, 16, 0, 0};
        assert(scene.resizeTerrain(4, 4));
        scene.gameViewWidth = 64;
        scene.gameViewHeight = 64;
        Entity entity{};
        entity.type = AssetManager::sprites.begin()->first;
        // Terrain must render in Game even when there are no decoration entities.
        SpriteDefinition solid = AssetManager::sprites.begin()->second;
        solid.x = solid.y = 0;
        solid.width = solid.height = 1;
        solid.pivotX = solid.pivotY = 0;
        solid.pixelsPerWorldUnit = 1.0f / 16.0f;
        AssetManager::sprites["__smoke_terrain"] = solid;
        glBindTexture(GL_TEXTURE_2D, AssetManager::GetGPUHandle(solid.texturePath));
        const unsigned char magenta[] = {255, 0, 255, 255};
        const int textureHeight = AssetManager::GetTextureData(solid.texturePath)->height;
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, textureHeight - 1, 1, 1, GL_RGBA,
            GL_UNSIGNED_BYTE, magenta);
        auto* cell = scene.terrainCell(-2, -2);
        assert(cell);
        *cell = {TerrainType::Grass, "__smoke_terrain"};
        assert(!scene.terrainCell(-3, 0));
        assert(scene.resizeTerrain(6, 6));
        assert(scene.terrainCell(-2, -2)->spriteName == "__smoke_terrain");
        assert(scene.resizeTerrain(4, 4));
        assert(scene.terrainCell(-2, -2)->type == TerrainType::Grass);
        assert(SceneSerializer::saveBinary(scene, file.string()));
        for (int i = 0; i < 3; ++i) {
            assert(game.loadMainScene(file.string(), error));
            assert(error.empty());
            assert(game.sceneName() == "main");
            game.update(1.0f / 60.0f);
            glClearColor(0, 0, 0, 1);
            glClear(GL_COLOR_BUFFER_BIT);
            game.render(128, 128);
            unsigned char pixel[4]{};
            glReadPixels(16, 16, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel);
            assert(pixel[0] == 255 && pixel[1] == 0 && pixel[2] == 255);
            GLint viewport[4];
            glGetIntegerv(GL_VIEWPORT, viewport);
            assert(viewport[2] == 128 && viewport[3] == 128);
            game.render(128, 64);
            glGetIntegerv(GL_VIEWPORT, viewport);
            assert(viewport[0] == 32 && viewport[2] == 64);
            assert(glGetError() == GL_NO_ERROR);
            game.stop();
            assert(game.sceneName().empty());
            glViewport(1, 2, 3, 4);
            game.render(128, 128);
            glGetIntegerv(GL_VIEWPORT, viewport);
            assert(viewport[0] == 1 && viewport[2] == 3);
        }
        Scene restored{};
        assert(SceneSerializer::loadBinary(restored, file.string()));
        assert(restored.terrainCell(-2, -2)->spriteName == "__smoke_terrain");
        const auto jsonFile = folder / "main.json";
        assert(SceneSerializer::saveJSON(scene, jsonFile.string()));
        assert(SceneSerializer::loadJSON(restored, jsonFile.string()));
        assert(restored.terrainCell(-2, -2)->type == TerrainType::Grass);
        std::filesystem::remove(jsonFile);
        Scene inconsistent = scene;
        inconsistent.grid.cols += 1;
        assert(!SceneSerializer::saveBinary(inconsistent, file.string()));
        assert(SceneSerializer::loadBinary(restored, file.string()));
        scene.gameViewWidth = 0;
        assert(SceneSerializer::saveBinary(scene, file.string()));
        assert(!game.loadMainScene(file.string(), error));
        assert(!error.empty());
    }
    std::filesystem::remove(file);
    std::filesystem::remove(folder);
    AssetManager::Shutdown();
    assert(AssetManager::sprites.empty());
    glfwDestroyWindow(window);
    glfwTerminate();
    std::cout << "PASS: shared assets, scene load/failure, render, aspect fit, stop and reload.\n";
}
