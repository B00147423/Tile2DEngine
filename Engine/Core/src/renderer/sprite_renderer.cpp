#include "renderer/sprite_renderer.h"
#include "assets/asset_manager.h"
#include <glm/gtc/matrix_transform.hpp>

SpriteRenderer::SpriteRenderer()
    : m_spriteShader(AssetManager::EnginePath("Core/src/shaders/sprite.vert"), AssetManager::EnginePath("Core/src/shaders/sprite.frag")) {
    // ===== Quad geometry =====
    float verts[] = {
        // pos      // tex
        -0.5f, -0.5f, 0.0f, 0.0f,
         0.5f, -0.5f, 1.0f, 0.0f,
         0.5f,  0.5f, 1.0f, 1.0f,
        -0.5f,  0.5f, 0.0f, 1.0f
    };

    unsigned int indices[] = { 0, 1, 2, 2, 3, 0 };

    glGenVertexArrays(1, &m_quadVAO);
    glGenBuffers(1, &m_quadVBO);
    glGenBuffers(1, &m_EBO);

    glBindVertexArray(m_quadVAO);

    glBindBuffer(GL_ARRAY_BUFFER, m_quadVBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(verts), verts, GL_STATIC_DRAW);

    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, m_EBO);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(indices), indices, GL_STATIC_DRAW);

    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);

    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)(2 * sizeof(float)));
    glEnableVertexAttribArray(1);


    // Cache sprite MVP uniform
    uMVPLoc = glGetUniformLocation(m_spriteShader.id, "uMVP");
    uUVRectLoc =  glGetUniformLocation(m_spriteShader.id, "uUVRect");
    uOpacityLoc =  glGetUniformLocation(m_spriteShader.id, "uOpacity");

    m_spriteShader.use();

    glUniform1i(
        glGetUniformLocation(m_spriteShader.id, "uTexture"),
        0
    );
}

SpriteRenderer::~SpriteRenderer() {
    glDeleteBuffers(1, &m_EBO);
    glDeleteBuffers(1, &m_quadVBO);
    glDeleteVertexArrays(1, &m_quadVAO);
}

void SpriteRenderer::drawScene(const Scene& scene, const glm::mat4& projection,
    float cellWidth, float cellHeight, const Entity* preview) {
    const auto bounds = scene.terrainBounds();

    for (int layer = 0; layer < scene.terrainLayerCount(); ++layer) {
        const auto& cells = scene.getTerrainLayer(layer);
        for (size_t i = 0; i < cells.size(); ++i) {
            const auto& cell = cells[i];
            if (cell.type == TerrainType::Empty || scene.grid.cols <= 0) continue;
    
            Entity tile{};
            tile.type = cell.spriteName;
            tile.gridX = bounds.left + static_cast<int>(i % scene.grid.cols);
            tile.gridY = bounds.bottom + static_cast<int>(i / scene.grid.cols);
            tile.rotation = cell.rotation;
            tile.flipX = cell.flipX;
            tile.flipY = cell.flipY;
    
            if (!cell.autotileGroup.empty()) {

                const auto set = AssetManager::autotileSets.find(
                    cell.autotileGroup
                );

                if (set != AssetManager::autotileSets.end()) {

                    const auto sprite = AssetManager::ResolveTerrainSprite(
                        set->second,
                        scene,
                        tile.gridX,
                        tile.gridY,
                        layer,
                        cell.autotileSpriteIndex
                    );

                    drawSpriteDefinition(
                        tile, sprite, projection,
                        cellWidth, cellHeight
                    );
                }
            }
            else {
                drawSprite(tile, projection, cellWidth, cellHeight);
            }
        }
    }

    // Merge the translucent brush into the same depth order as placed objects.
    for (const auto& entity : scene.entities) {
        if (preview && entityDrawsBefore(*preview, entity)) {
            drawSprite(*preview, projection, cellWidth, cellHeight, 0.45f);
            preview = nullptr;
        }
        drawSprite(entity, projection, cellWidth, cellHeight);
    }
    if (preview) drawSprite(*preview, projection, cellWidth, cellHeight, 0.45f);
}

void SpriteRenderer::drawSprite(const Entity& entity, const glm::mat4& projection, float gridWidth, float gridHeight, float opacity)
{
    const auto* sprite = AssetManager::ResolveSprite(entity.type);

    if (!sprite)
        return;

    if (entity.runtimeAnimationFrame.has_value())
    {
        const auto& animation = *entity.runtimeAnimationFrame;

        SpriteDefinition animatedSprite = *sprite;

        animatedSprite.texturePath = animation.texturePath;
        animatedSprite.x = animation.frame.x;
        animatedSprite.y = animation.frame.y;
        animatedSprite.width = animation.frame.width;
        animatedSprite.height = animation.frame.height;

        if (AssetManager::IsSpriteValid(animatedSprite))
        {
            drawSpriteDefinition(entity, animatedSprite, projection, gridWidth, gridHeight, opacity);
            return;
        }
    }

    drawSpriteDefinition(entity, *sprite, projection, gridWidth, gridHeight, opacity);
}
void SpriteRenderer::drawSpriteDefinition(const Entity& entity, const SpriteDefinition& sprite, const glm::mat4& projection, float gridWidth, float gridHeight, float opacity) 
{

    if (!AssetManager::IsSpriteValid(sprite)) return;

    const TextureData* texture =    AssetManager::GetTextureData(sprite.texturePath);

    const GLuint textureID =        AssetManager::GetGPUHandle(sprite.texturePath);

    if (!texture || textureID == 0)  return;

    const float tw = static_cast<float>(texture->width);
    const float th = static_cast<float>(texture->height);

    // Rectangle coordinates are top-left based.
    // The loader flips the PNG for OpenGL, so invert Y here.
    const float uLeft = sprite.x / tw;
    const float uRight = (sprite.x + sprite.width) / tw;

    const float vBottom = 1.0f - (sprite.y + sprite.height) / th;

    const float vTop = 1.0f - sprite.y / th;

    const float pixelsPerUnit = sprite.pixelsPerWorldUnit;

    const float worldWidth = sprite.width / pixelsPerUnit;
    const float worldHeight = sprite.height / pixelsPerUnit;

    // Shared by the editor preview and saved scenes in the game.
    const auto [centreX, centreY] = spriteCentre(entity, sprite, gridWidth, gridHeight);

    glm::mat4 model = glm::translate(
        glm::mat4(1.0f),
        glm::vec3(centreX, centreY, entity.layer * 0.01f)
    );
    const float rotation = entity.runtimeRotation.value_or(static_cast<float>(entity.rotation));

    model = glm::rotate(model, glm::radians(rotation), glm::vec3(0.0f, 0.0f, 1.0f));

    model = glm::scale(model, glm::vec3(worldWidth, worldHeight, 1.0f));

    const glm::mat4 mvp = projection * model;

    m_spriteShader.use();
    glBindVertexArray(m_quadVAO);

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, textureID);

    glUniformMatrix4fv(uMVPLoc,  1, GL_FALSE, glm::value_ptr(mvp) );

    glUniform4f(
        uUVRectLoc,
        entity.flipX ? uRight : uLeft,
        entity.flipY ? vTop : vBottom,
        entity.flipX ? uLeft : uRight,
        entity.flipY ? vBottom : vTop
    );

    glUniform1f(uOpacityLoc, opacity);

    glDrawElements(  GL_TRIANGLES, 6,GL_UNSIGNED_INT, nullptr);
}
