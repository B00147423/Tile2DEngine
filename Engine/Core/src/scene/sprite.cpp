#include "scene/sprite.h"
#include <utility>

bool WorldBounds::contains(float x, float y) const {
    return x >= left &&
        x <= right &&
        y >= bottom &&
        y <= top;
}

bool WorldBounds::contains(const WorldBounds& other) const {
    return other.left >= left &&
        other.right <= right &&
        other.bottom >= bottom &&
        other.top <= top;
}

std::pair<float, float> spriteCentre(
    const Entity& entity,
    const SpriteDefinition& sprite,
    float cellWidth,
    float cellHeight) {

    if (entity.runtimePosition.has_value())
    {
        return { entity.runtimePosition->x, entity.runtimePosition->y };
    }

    const float scale = sprite.pixelsPerWorldUnit;

    // Anchor the sprite's bottom edge to the grid cell.
    if (entity.baseCentered) {
        return {
            (entity.gridX + 0.5f) * cellWidth,
            entity.gridY * cellHeight +
                sprite.height * 0.5f / scale
        };
    }

    return {
        entity.gridX * cellWidth +
            (sprite.width * 0.5f - sprite.pivotX) / scale,

        entity.gridY * cellHeight +
            (sprite.height * 0.5f - sprite.pivotY) / scale
    };
}

WorldBounds getSpriteWorldBounds(const Entity& entity, const SpriteDefinition& sprite, float cellWidth, float cellHeight)
{
    const auto [cx, cy] = spriteCentre(entity, sprite, cellWidth, cellHeight);

    float halfWidth = sprite.width * 0.5f / sprite.pixelsPerWorldUnit;
    float halfHeight = sprite.height * 0.5f / sprite.pixelsPerWorldUnit;

    const float rotation = entity.runtimeRotation.value_or(static_cast<float>(entity.rotation));
    const float angle = glm::radians(rotation);

    const float c = std::abs(std::cos(angle));
    const float s = std::abs(std::sin(angle));

    const float rotatedHalfWidth = halfWidth * c + halfHeight * s;
    const float rotatedHalfHeight = halfWidth * s + halfHeight * c;

    return {
        cx - rotatedHalfWidth,
        cx + rotatedHalfWidth,
        cy - rotatedHalfHeight,
        cy + rotatedHalfHeight
    };
}