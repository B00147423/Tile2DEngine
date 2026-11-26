#pragma once
#include "../camera.h"
#include "../editor/Entity.h"
#include <string>
class SpriteRenderer;

class Game {
public:
    explicit Game(SpriteRenderer& renderer);
    bool loadMainScene(const std::string& path, std::string& error);
    void update(float deltaSeconds);
    void render(int framebufferWidth, int availableHeight);
    void stop();
    const std::string& sceneName() const { return runtimeScene.name; }
private:
    SpriteRenderer& m_renderer;
    Scene runtimeScene{};
    Camera runtimeCamera;
    bool loaded = false;
};
