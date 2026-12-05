#pragma once
#include "scene/scene.h"
#include "scene/sprite.h"
#include "editor/shader.h"

class SpriteRenderer {
public:
    SpriteRenderer();
    ~SpriteRenderer();
    SpriteRenderer(const SpriteRenderer&) = delete;
    SpriteRenderer& operator=(const SpriteRenderer&) = delete;
    void drawScene(const Scene& scene, const glm::mat4& projection,
        float cellWidth, float cellHeight, const Entity* preview = nullptr);
    void drawSprite(const Entity& entity, const glm::mat4& projection,
        float cellWidth, float cellHeight, float opacity = 1.0f);
private:
    void drawSpriteDefinition(const Entity& entity, const SpriteDefinition& sprite, const glm::mat4& projection, float gridWidth, float gridHeight, float opacity = 1.0f);
    Shader m_spriteShader;
    GLuint m_quadVAO = 0, m_quadVBO = 0, m_EBO = 0;
    GLint uMVPLoc = -1, uUVRectLoc = -1, uOpacityLoc = -1;
};
