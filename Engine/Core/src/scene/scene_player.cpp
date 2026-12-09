#include "scene/scene_player.h"
#include "renderer/sprite_renderer.h"
#include "scene/scene_serializer.h"
#include "assets/asset_manager.h"
#include <algorithm>
#include <cmath>
#include <filesystem>

ScenePlayer::ScenePlayer(SpriteRenderer& renderer) : m_renderer(renderer) {}

bool ScenePlayer::loadMainScene(const std::string& mainScenePath, std::string& error) {
    Scene scene{};
    if (mainScenePath.empty() ||
        !SceneSerializer::loadBinary(scene, AssetManager::ProjectRelativePath(mainScenePath))) {
        error = "Could not load main scene. Save it and select it again.";
        return false;
    }
    if (!std::isfinite(scene.gameViewWidth) || scene.gameViewWidth <= 0 ||
        !std::isfinite(scene.gameViewHeight) || scene.gameViewHeight <= 0 ||
        !std::isfinite(scene.grid.cellWidth) || scene.grid.cellWidth <= 0 ||
        !std::isfinite(scene.grid.cellHeight) || scene.grid.cellHeight <= 0) {
        error = "Main scene has invalid dimensions.";
        return false;
    }
    std::stable_sort(scene.entities.begin(), scene.entities.end(),
        entityDrawsBefore);
    scene.name = std::filesystem::path(mainScenePath).stem().string();
    runtimeScene = std::move(scene);
    m_physics.Build(runtimeScene);

    const auto bounds = runtimeScene.terrainBounds();
    runtimeCamera.setPosition(
        (bounds.left + runtimeScene.grid.cols * 0.5f) * runtimeScene.grid.cellWidth,
        (bounds.bottom + runtimeScene.grid.rows * 0.5f) * runtimeScene.grid.cellHeight);
    runtimeCamera.setZoom(1.0f);
    runtimeScene.gameViewWidth = runtimeScene.grid.cols * runtimeScene.grid.cellWidth;
    runtimeScene.gameViewHeight = runtimeScene.grid.rows * runtimeScene.grid.cellHeight;
    runtimeCamera.setVirtualSize(runtimeScene.gameViewWidth, runtimeScene.gameViewHeight);
    error.clear();
    loaded = true;
    return true;
}


void ScenePlayer::update(float deltaSeconds) {
    // Shared simulation updates belong here; game rules stay in the game project.
    (void)deltaSeconds;
    if (!loaded) return;

    m_physics.Update(runtimeScene, deltaSeconds);
}

void ScenePlayer::render(int width, int height) {
    if (!loaded || width <= 0 || height <= 0) return;
    const double aspect = static_cast<double>(runtimeScene.gameViewWidth) / runtimeScene.gameViewHeight;
    int viewWidth, viewHeight;
    if (static_cast<double>(width) / height > aspect) {
        viewHeight = height;
        viewWidth = std::max(1, static_cast<int>(height * aspect));
    } else {
        viewWidth = width;
        viewHeight = std::max(1, static_cast<int>(width / aspect));
    }
    glViewport((width - viewWidth) / 2, (height - viewHeight) / 2, viewWidth, viewHeight);
    runtimeCamera.resize(viewWidth, viewHeight);


    m_renderer.drawScene(runtimeScene, runtimeCamera.getProjection(), runtimeScene.grid.cellWidth, runtimeScene.grid.cellHeight);
}

void ScenePlayer::stop() {
    runtimeScene = Scene{};
    loaded = false;
    m_physics.Clear();
}
