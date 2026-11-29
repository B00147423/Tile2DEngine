#pragma once
#include <string>
#include <vector>
#include <algorithm>
#include <cstddef>
#include <utility>
enum class PaintTool {
    Brush,
    Rectangle,
    Bucket
};

enum class TerrainType {
    Empty,
    Grass,
    Dirt,
    Water
};

struct SpriteDefinition {
    std::string texturePath;

    // Source rectangle in pixels, measured from the image's top-left.
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;

    // Pivot in pixels, measured from the source rectangle's bottom-left.
    float pivotX = 0.0f;
    float pivotY = 0.0f;
    float pixelsPerWorldUnit = 1.0f;

    TerrainType terrainType = TerrainType::Empty;
};

struct TerrainCell {
    TerrainType type = TerrainType::Empty;
    std::string spriteName;
};
struct TerrainChange {
    int column;
    int row;
    TerrainCell before;
    TerrainCell after;
};

using TerrainAction = std::vector<TerrainChange>;

struct Entity {
    int id = 0;
    std::string type = "";
    int gridX = 0;   // Grid coordinate (column)
    int gridY = 0;   // Grid coordinate (row)
    int width = 1;   // Width in cells (default 1 cell)
    int height = 1;  // Height in cells (default 1 cell)
    int layer = 0;
    // Old maps keep their original placement; new objects can anchor by base.
    bool baseCentered = false;
};

inline bool entityDrawsBefore(const Entity& a, const Entity& b) {
    if (a.layer != b.layer) return a.layer < b.layer;
    // Higher rows are farther away: draw them before objects below them.
    if (a.gridY != b.gridY) return a.gridY > b.gridY;
    return a.gridX < b.gridX;
}

inline std::pair<float, float> spriteCentre(const Entity& entity,
    const SpriteDefinition& sprite, float cellWidth, float cellHeight) {
    const float scale = sprite.pixelsPerWorldUnit;
    if (entity.baseCentered)
        return { (entity.gridX + 0.5f) * cellWidth,
            entity.gridY * cellHeight + sprite.height * 0.5f / scale };
    return { entity.gridX * cellWidth + (sprite.width * 0.5f - sprite.pivotX) / scale,
        entity.gridY * cellHeight + (sprite.height * 0.5f - sprite.pivotY) / scale };
}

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
    GridSettings grid{};
    std::vector<Entity> entities;
    std::vector<TerrainCell> terrain;
    std::string path;
    float gameViewWidth = 0;   // Camera virtual width (red square width)
    float gameViewHeight = 0;  // Camera virtual height (red square height)

    CellBounds terrainBounds() const {
        const int left = -(grid.cols / 2);
        const int bottom = -(grid.rows / 2);
        return {left, left + grid.cols - 1, bottom, bottom + grid.rows - 1};
    }

    TerrainCell* terrainCell(int column, int row) {
        const auto bounds = terrainBounds();
        if (column < bounds.left || column > bounds.right ||
            row < bounds.bottom || row > bounds.top) return nullptr;
        const size_t index = static_cast<size_t>(row - bounds.bottom) * grid.cols +
            (column - bounds.left);
        return index < terrain.size() ? &terrain[index] : nullptr;
    }

    // Preserve world-cell positions when the array's row stride changes.
    bool resizeTerrain(int columns, int rows) {
        constexpr size_t maxCells = 4'000'000;
        if (columns <= 0 || rows <= 0 ||
            static_cast<size_t>(columns) > maxCells / rows) return false;
        const size_t count = static_cast<size_t>(columns) * rows;
        if (columns == grid.cols && rows == grid.rows && terrain.size() == count)
            return true;
        std::vector<TerrainCell> resized(count);
        const auto oldBounds = terrainBounds();
        const int left = -(columns / 2), bottom = -(rows / 2);
        for (int y = std::max(bottom, oldBounds.bottom);
             y <= std::min(bottom + rows - 1, oldBounds.top); ++y) {
            for (int x = std::max(left, oldBounds.left);
                 x <= std::min(left + columns - 1, oldBounds.right); ++x) {
                if (auto* cell = terrainCell(x, y))
                    resized[static_cast<size_t>(y - bottom) * columns + x - left] = *cell;
            }
        }
        terrain = std::move(resized);
        grid.cols = columns;
        grid.rows = rows;
        return true;
    }
};

