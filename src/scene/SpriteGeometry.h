#pragma once
#include "Entity.h"
#include "SpriteDefinition.h"
#include <utility>

struct WorldBounds {
    float left, right, bottom, top;

    bool contains(float x, float y) const {
        return x >= left && x <= right && y >= bottom && y <= top;
    }

    bool contains(const WorldBounds& other) const {
        return other.left >= left && other.right <= right &&
            other.bottom >= bottom && other.top <= top;
    }
};

inline std::pair<float, float> spriteCentre(const Entity& entity, const SpriteDefinition& sprite, float cellWidth, float cellHeight) {
    const float scale = sprite.pixelsPerWorldUnit;

    if (entity.baseCentered)
        return { (entity.gridX + 0.5f) * cellWidth, entity.gridY * cellHeight + sprite.height * 0.5f / scale };

    return { entity.gridX * cellWidth + (sprite.width * 0.5f - sprite.pivotX) / scale,
        entity.gridY * cellHeight + (sprite.height * 0.5f - sprite.pivotY) / scale };
}

inline WorldBounds getSpriteWorldBounds(const Entity& entity,
    const SpriteDefinition& sprite, float cellWidth, float cellHeight) {
    const auto [cx, cy] = spriteCentre(entity, sprite, cellWidth, cellHeight);
    const float halfWidth = sprite.width * 0.5f / sprite.pixelsPerWorldUnit;
    const float halfHeight = sprite.height * 0.5f / sprite.pixelsPerWorldUnit;
    return {cx - halfWidth, cx + halfWidth, cy - halfHeight, cy + halfHeight};
}
