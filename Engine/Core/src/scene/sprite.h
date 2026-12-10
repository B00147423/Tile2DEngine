#pragma once

#include "scene/scene.h"
#include <utility>
#include "physics/physics_component.h"

struct SpriteDefinition {
    std::string texturePath;

    // Source rectangle in pixels.
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;

    // Pivot measured from the bottom-left.
    float pivotX = 0.0f;
    float pivotY = 0.0f;
    float pixelsPerWorldUnit = 1.0f;

    TerrainType terrainType = TerrainType::Empty;
    Physics::PhysicsComponent physics;
};

struct WorldBounds {
    float left;
    float right;
    float bottom;
    float top;

    bool contains(float x, float y) const;

    bool contains(const WorldBounds& other) const;
};

std::pair<float, float> spriteCentre(
    const Entity& entity,
    const SpriteDefinition& sprite,
    float cellWidth,
    float cellHeight
);

WorldBounds getSpriteWorldBounds(
    const Entity& entity,
    const SpriteDefinition& sprite,
    float cellWidth,
    float cellHeight
);