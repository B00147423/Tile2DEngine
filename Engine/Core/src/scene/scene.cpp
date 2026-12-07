#include "scene/scene.h"
#include <algorithm>
#include <utility>

bool entityDrawsBefore(const Entity& a, const Entity& b) {
    if (a.layer != b.layer)
        return a.layer < b.layer;

    // Higher rows are farther away.
    if (a.gridY != b.gridY)
        return a.gridY > b.gridY;

    return a.gridX < b.gridX;
}

CellBounds Scene::terrainBounds() const {
    const int left = -(grid.cols / 2);
    const int bottom = -(grid.rows / 2);

    return {
        left,
        left + grid.cols - 1,
        bottom,
        bottom + grid.rows - 1
    };
}

int Scene::terrainLayerCount() const {
    return 1 + static_cast<int>(additionalTerrainLayers.size());
}

const std::vector<TerrainCell>& Scene::getTerrainLayer(int layer) const {
    if (layer == 0)
        return terrain;

    return additionalTerrainLayers.at(layer - 1);
}

bool Scene::addTerrainLayer() {
    if (grid.cols <= 0 || grid.rows <= 0)  return false;

    if (static_cast<size_t>(grid.cols) > maxTerrainCells / grid.rows)  return false;

    const size_t count =  static_cast<size_t>(grid.cols) * grid.rows;

    if (additionalTerrainLayers.size() + 2 >  maxTerrainCells / count)    return false;

    additionalTerrainLayers.emplace_back(count);

    return true;
}

TerrainCell* Scene::terrainCell(int column, int row, int layer) {
    const auto bounds = terrainBounds();

    if (column < bounds.left ||
        column > bounds.right ||
        row < bounds.bottom ||
        row > bounds.top)
        return nullptr;

    if (layer < 0 || layer >= terrainLayerCount())
        return nullptr;

    const size_t index =
        static_cast<size_t>(row - bounds.bottom) * grid.cols +
        (column - bounds.left);

    auto& cells = layer == 0
        ? terrain
        : additionalTerrainLayers[layer - 1];

    return index < cells.size()
        ? &cells[index]
        : nullptr;
}

const TerrainCell* Scene::terrainCell(int column, int row, int layer) const {
    return const_cast<Scene*>(this)->terrainCell(
        column, row, layer
    );
}

// Preserve world-cell positions when resizing terrain.
bool Scene::resizeTerrain(int columns, int rows) {
    if (columns <= 0 || rows <= 0 ||static_cast<size_t>(columns) > maxTerrainCells / terrainLayerCount() / rows){
        return false;
    }
        

    const size_t count =   static_cast<size_t>(columns) * rows;

    if (columns == grid.cols &&
        rows == grid.rows &&
        terrain.size() == count &&
        std::all_of(
            additionalTerrainLayers.begin(),
            additionalTerrainLayers.end(),
            [count](const auto& layer) {
                return layer.size() == count;
            }))
        return true;

    const auto oldBounds = terrainBounds();

    const int left = -(columns / 2);
    const int bottom = -(rows / 2);

    auto resizeLayer = [&](std::vector<TerrainCell>& cells) {
        std::vector<TerrainCell> resized(count);

        for (int y = std::max(bottom, oldBounds.bottom); y <= std::min(bottom + rows - 1, oldBounds.top); ++y) {
            for (int x = std::max(left, oldBounds.left); x <= std::min(left + columns - 1, oldBounds.right);  x++) {

                const size_t oldIndex =     static_cast<size_t>(y - oldBounds.bottom) *   grid.cols + x - oldBounds.left;
                const size_t newIndex =     static_cast<size_t>(y - bottom) *         columns + x - left;

                if (oldIndex < cells.size())
                    resized[newIndex] = cells[oldIndex];
            }
        }

        cells = std::move(resized);
        };

    resizeLayer(terrain);

    for (auto& layer : additionalTerrainLayers)
        resizeLayer(layer);

    grid.cols = columns;
    grid.rows = rows;

    return true;
}