#pragma once

#include "scene/scene.h"
#include <glm/glm.hpp>
#include <unordered_set>
#include <cstddef>
#include "editor_state.h"
#include "assets/asset_manager.h"
#include <algorithm>
#include <cmath>
#include "editor_selection.h"
#include "editor_history.h"
#include <queue>
struct EditorState;
class EditorSelection;
class EditorHistory;

class EditorPainting {
public:
    explicit EditorPainting(EditorState& state, EditorHistory& history, EditorSelection& selection)
        : m_state(state), history(history), selection(selection) {}

    CellBounds getRectangleBounds() const;
    void placeTile(int column, int row);
    void handleEntityPlacement();
    void handleRectangleTool(int column, int row, bool overScene,
        bool terrain, TerrainType type);
    void handleObjectTool(int column, int row, bool erase);
    void handleTerrainTool(int column, int row, bool erase, TerrainType type);
    glm::vec2 getMouseWorldPosition();
    bool getPlacementCell(int& column, int& row);
    TerrainCell* getTerrainCell(int column, int row);
    void paintTerrain(int column, int row, TerrainType type);
    void paintBrush(int column, int row, TerrainType type);
    void floodFill(int column, int row, TerrainType type);

private:
    EditorState& m_state;
    EditorHistory& history;
    EditorSelection& selection;

    std::unordered_set<std::size_t> dirtyTerrainCells;
    bool batchingTerrain = false;
    void beginTerrainBatch();
    void endTerrainBatch();

    void markTerrainDirty(int column, int row);
    void flushTerrainUpdates();

    bool ensureTerrainLayer();
};
