#pragma once
#include "camera/camera.h"
#include "scene/scene.h"
#include <string>
#include "physics/scene_physics.h"
#include "renderer/sprite_renderer.h"
#include "scene/scene_serializer.h"
#include "assets/asset_manager.h"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include "animation/scene_animation.h"
class SpriteRenderer;

class ScenePlayer {
public:
    explicit ScenePlayer(SpriteRenderer& renderer);
    bool loadMainScene(const std::string& path, std::string& error);
    void update(float deltaSeconds);
    void render(int framebufferWidth, int availableHeight);
    void stop();
    const std::string& sceneName() const { return runtimeScene.name; }
    Physics::ScenePhysics& GetPhysics()
    {
        return m_physics;
    }
    Animation::SceneAnimation& GetAnimations()
    {
        return m_animations;
    }

    const Scene& GetScene() const
    {
        return runtimeScene;
    }

private:
    SpriteRenderer& m_renderer;
    Scene runtimeScene{};
    Camera runtimeCamera;
    bool loaded = false;
    Physics::ScenePhysics m_physics;

    Animation::SceneAnimation m_animations;

};
