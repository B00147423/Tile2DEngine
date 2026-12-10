#pragma once

#include <string>
#include <cstddef>
#include <vector>
#include "physics/physics_component.h"
#include <optional>
#include "animation/animation_clip.h"
struct Entity {
    bool operator==(const Entity&) const = default;

    int id = 0;
    std::string type = "";
    int gridX = 0;
    int gridY = 0;
    int width = 1;
    int height = 1;
    int layer = 0;

    bool baseCentered = false;

    int rotation = 0;
    bool flipX = false;
    bool flipY = false;

    std::optional<Physics::PhysicsComponent> physicsOverride;
    std::optional<glm::vec2> runtimePosition;
    std::optional<float> runtimeRotation;

    std::optional<Animation::RuntimeAnimationFrame> runtimeAnimationFrame;

};

bool entityDrawsBefore(const Entity& a, const Entity& b);

enum class TerrainType {
    Empty,
    Grass,
    Dirt,
    Water
};

struct TerrainCell {
    TerrainType type = TerrainType::Empty;

    std::string spriteName;
    std::string autotileGroup;

    int autotileSpriteIndex = -1;

    int rotation = 0;
    bool flipX = false;
    bool flipY = false;
};

struct GridSettings {
    float cellWidth, cellHeight;
    int rows, cols;
};

struct CellBounds {
    int left;
    int right;
    int bottom;
    int top;
};

struct Scene {
    int nextEntityId = 1;

    std::string name;
    std::string path;

    GridSettings grid{};

    std::vector<Entity> entities;

    std::vector<TerrainCell> terrain;
    std::vector<std::vector<TerrainCell>> additionalTerrainLayers;

    static constexpr size_t maxTerrainCells = 4'000'000;

    float gameViewWidth = 0;
    float gameViewHeight = 0;

    CellBounds terrainBounds() const;

    int terrainLayerCount() const;

    const std::vector<TerrainCell>& getTerrainLayer(int layer) const;

    bool addTerrainLayer();

    TerrainCell* terrainCell(int column, int row, int layer = 0);

    const TerrainCell* terrainCell(int column, int row, int layer = 0) const;

    bool resizeTerrain(int columns, int rows);
};