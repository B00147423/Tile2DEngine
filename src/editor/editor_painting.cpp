#include "editor_painting.h"
#include "editor_state.h"
#include "asset_manager.h"
#include <algorithm>
#include <cmath>
#include "editor_selection.h"
#include "editor_history.h"
#include <queue>

CellBounds EditorPainting::getRectangleBounds() const
{
    return {
        std::min(m_state.rectangleStartColumn, m_state.rectangleEndColumn),
        std::max(m_state.rectangleStartColumn, m_state.rectangleEndColumn),
        std::min(m_state.rectangleStartRow, m_state.rectangleEndRow),
        std::max(m_state.rectangleStartRow, m_state.rectangleEndRow)
    };
}

void EditorPainting::placeTile(int column, int row){
    if (m_state.selectedType.empty()) return;

    const auto sprite = AssetManager::ResolveSprite(m_state.selectedType);

    if (!sprite ||
        !AssetManager::IsSpriteValid(*sprite)) {
        return;
    }

    const auto existing = std::find_if(
        m_state.currentScene.entities.begin(),
        m_state.currentScene.entities.end(),
        [&](const Entity& entity) {
            return
                entity.gridX == column &&
                entity.gridY == row &&
                entity.layer == m_state.placementLayer;
        }
    );

    if (existing != m_state.currentScene.entities.end()) {
        if (existing->type == m_state.selectedType &&
            existing->baseCentered == m_state.placeObjectAtBase) return;

        history.recordObjectBeforeChange(existing->id);
        // Replace the existing entity's sprite.
        existing->type = m_state.selectedType;
        existing->baseCentered = m_state.placeObjectAtBase;
        return;
    }

    Entity entity{};
    entity.id = m_state.currentScene.nextEntityId++;
    entity.type = m_state.selectedType;
    entity.gridX = column;
    entity.gridY = row;
    entity.layer = m_state.placementLayer;
    entity.baseCentered = m_state.placeObjectAtBase;

    history.recordObjectBeforeChange(entity.id);
    m_state.currentScene.entities.push_back(entity);
    m_state.entitiesNeedSorting = true;
}

// Route scene input to the active tool.
void EditorPainting::handleEntityPlacement() {
    if (m_state.recordingObjects && !ImGui::IsMouseDown(0))
        history.commitObjectHistoryAction();

    if (m_state.editorMode != EditorMode::Paint) {
        history.commitObjectHistoryAction();
        history.commitTerrainHistoryAction();
        m_state.draggingRectangle = false;
        selection.handleSelection(*this);
        return;
    }
    if (m_state.paintingStroke && (m_state.strokeButton < 0 || !ImGui::IsMouseDown(m_state.strokeButton)))
        history.commitTerrainHistoryAction();

    const auto sprite = AssetManager::ResolveSprite(m_state.selectedType);
    const auto autoSet = AssetManager::autotileSets.find(m_state.selectedAutotile);
    bool terrain = false;
    TerrainType type = TerrainType::Empty;
    if (m_state.autotileEnabled && autoSet != AssetManager::autotileSets.end()) {
        type = autoSet->second.terrainType;
        terrain = type != TerrainType::Empty;
    } else if (sprite != nullptr && AssetManager::IsSpriteValid(*sprite)) {
        type = sprite->terrainType;
        terrain = type != TerrainType::Empty;
    }
    int column = 0, row = 0;
    const bool overScene = getPlacementCell(column, row);

    // Process releases and cancellation even when the mouse leaves the scene.
    if (m_state.paintTool == PaintTool::Rectangle) {
        handleRectangleTool(column, row, overScene, terrain, type);
        return;
    }
    if (!overScene) return;

    const bool erase = ImGui::IsMouseDown(1) || ImGui::IsMouseClicked(1);
    if (terrain)
        handleTerrainTool(column, row, erase, type);
    else
        handleObjectTool(column, row, erase);
}

void EditorPainting::handleRectangleTool(int column, int row, bool overScene,
    bool terrain, TerrainType type) {
    if (overScene && (ImGui::IsMouseClicked(0) || ImGui::IsMouseClicked(1))) {
        m_state.draggingRectangle = true;
        m_state.strokeButton = ImGui::IsMouseClicked(1) ? 1 : 0;
        m_state.rectangleStartColumn = m_state.rectangleEndColumn = column;
        m_state.rectangleStartRow = m_state.rectangleEndRow = row;
    }
    if (m_state.draggingRectangle && overScene) {
        m_state.rectangleEndColumn = column;
        m_state.rectangleEndRow = row;
    }
    if (ImGui::IsKeyPressed(ImGuiKey_Escape, false)) m_state.draggingRectangle = false;
    if (m_state.draggingRectangle && ImGui::IsMouseReleased(m_state.strokeButton)) {
        m_state.draggingRectangle = false;
        if (overScene) {
            auto bounds = getRectangleBounds();
            const bool erase = m_state.strokeButton == 1;
            history.beginTerrainHistoryAction();
            if (terrain) {
                const auto world = m_state.currentScene.terrainBounds();
                bounds.left = std::max(bounds.left, world.left);
                bounds.right = std::min(bounds.right, world.right);
                bounds.bottom = std::max(bounds.bottom, world.bottom);
                bounds.top = std::min(bounds.top, world.top);
            }
            if (!terrain && erase) {
                std::vector<int> ids;
                for (const auto& entity : m_state.currentScene.entities) {
                    if (entity.layer == m_state.placementLayer &&
                        entity.gridX >= bounds.left && entity.gridX <= bounds.right &&
                        entity.gridY >= bounds.bottom && entity.gridY <= bounds.top)
                        ids.push_back(entity.id);
                }
                selection.eraseObjectsByIds(ids);
            } else {
                for (int y = bounds.bottom; y <= bounds.top; ++y)
                    for (int x = bounds.left; x <= bounds.right; ++x) {
                        if (terrain) paintTerrain(x, y, erase ? TerrainType::Empty : type);
                        else placeTile(x, y);
                    }
            }
            history.commitTerrainHistoryAction();
            history.commitObjectHistoryAction();
        }
    }
}

void EditorPainting::handleObjectTool(int column, int row, bool erase) {
    if (erase) {
        if (!ImGui::IsMouseClicked(1)) return;
        const int id = selection.findObjectAtWorldPoint(getMouseWorldPosition());
        if (id != 0) {
            history.commitObjectHistoryAction();
            selection.eraseObjectsByIds({id});
            history.commitObjectHistoryAction();
        }
        return;
    }

    if (ImGui::IsMouseDown(0) || ImGui::IsMouseClicked(0)) {
        placeTile(column, row);
    }
}

void EditorPainting::handleTerrainTool(int column, int row, bool erase, TerrainType type) {
    const int button = erase ? 1 : 0;
    const TerrainType target = erase ? TerrainType::Empty : type;
    if (m_state.paintTool == PaintTool::Bucket) {
        if (ImGui::IsMouseClicked(button)) {
            history.beginTerrainHistoryAction();
            floodFill(column, row, target);
            history.commitTerrainHistoryAction();
        }
    } else {
        if (ImGui::IsMouseClicked(button)) {
            history.commitTerrainHistoryAction();
            history.beginTerrainHistoryAction();
            m_state.paintingStroke = true;
            m_state.strokeButton = button;
        }
        if (m_state.paintingStroke && m_state.strokeButton == button &&
            (ImGui::IsMouseDown(button) || ImGui::IsMouseClicked(button)))
            paintBrush(column, row, target);
    }
}

glm::vec2 EditorPainting::getMouseWorldPosition() {
    const ImVec2 mouse = ImGui::GetMousePos();
    const float viewportWidth = m_state.sceneSize.x;
    const float viewportHeight = m_state.sceneSize.y;
    const float viewX = mouse.x - m_state.sceneOrigin.x;
    const float viewY = viewportHeight - (mouse.y - m_state.sceneOrigin.y);
    const float normalizedX = (viewX / viewportWidth) * 2.0f - 1.0f;
    const float normalizedY = (viewY / viewportHeight) * 2.0f - 1.0f;

    // Get camera properties
    glm::vec2 camPos = m_state.m_camera.getPosition();
    float zoom = m_state.m_camera.getZoom();

    // Match camera projection calculation exactly
    // Use camera's actual virtual size (gameViewWidth/gameViewHeight)
    float virtualWidth = m_state.m_camera.getVirtualWidth();   // Use camera's virtual width
    float virtualHeight = m_state.m_camera.getVirtualHeight(); // Use camera's virtual height
    float aspect = static_cast<float>(viewportWidth) / static_cast<float>(viewportHeight);

    float halfHeight = (virtualHeight * 0.5f) / zoom;
    float halfWidth = halfHeight * aspect;

    // Convert normalized coordinates to world space
    float worldX = camPos.x + normalizedX * halfWidth;
    float worldY = camPos.y + normalizedY * halfHeight;

    return { worldX, worldY };
}

bool EditorPainting::getPlacementCell(int& column, int& row) {
    if (!m_state.inputActive || m_state.isPanning)
        return false;

    if (!m_state.sceneVisible || !m_state.sceneHovered)
        return false;

    if (!std::isfinite(m_state.cellWidth) ||
        !std::isfinite(m_state.cellHeight) ||
        m_state.cellWidth <= 0.0f ||
        m_state.cellHeight <= 0.0f) {
        return false;
    }

    const ImVec2 mouse = ImGui::GetMousePos();
    if (m_state.sceneSize.x <= 0 || m_state.sceneSize.y <= 0 ||
        mouse.x < m_state.sceneOrigin.x || mouse.x >= m_state.sceneOrigin.x + m_state.sceneSize.x ||
        mouse.y < m_state.sceneOrigin.y || mouse.y >= m_state.sceneOrigin.y + m_state.sceneSize.y)
        return false;

    const glm::vec2 position = getMouseWorldPosition();

    column = static_cast<int>(
        std::floor(position.x / m_state.cellWidth)
    );

    row = static_cast<int>(
        std::floor(position.y / m_state.cellHeight)
    );

    return true;
}

TerrainCell* EditorPainting::getTerrainCell(int column, int row) {
    return m_state.currentScene.terrainCell(column, row);
}

void EditorPainting::paintTerrain(int column, int row, TerrainType type)
{
    TerrainCell* cell = getTerrainCell(column, row);

    if (!cell)
        return;

    TerrainCell next = *cell;

    next.type = type;

    if (type == TerrainType::Empty) {
        next.spriteName.clear();
        next.autotileGroup.clear();
        next.autotileSpriteIndex = -1;
    }
    else if (m_state.autotileEnabled) {
        next.spriteName.clear();
        next.autotileGroup = m_state.selectedAutotile;
        next.autotileSpriteIndex = -1;
    }
    else {
        next.spriteName = m_state.selectedType;
        next.autotileGroup.clear();
        next.autotileSpriteIndex = -1;
    }

    if (cell->type == next.type &&
        cell->spriteName == next.spriteName && cell->autotileGroup == next.autotileGroup) {
        return;
    }

    m_state.currentAction.push_back({column, row,  *cell, next  });

    *cell = next;

    // Record neighboring sprite changes in the same stroke so undo restores every edge.
    for (int y = -1; y <= 1; ++y) {
        for (int x = -1; x <= 1; ++x) {
            const int nx = column + x;
            const int ny = row + y;
            TerrainCell* neighbor = getTerrainCell(nx, ny);
            if (!neighbor) continue;
            const TerrainCell before = *neighbor;
            m_state.autotile.updateTile(nx, ny, m_state.currentScene);
            if (before.autotileSpriteIndex != neighbor->autotileSpriteIndex)
                m_state.currentAction.push_back({nx, ny, before, *neighbor});
        }
    }
}

void EditorPainting::paintBrush(int column, int row, TerrainType type)
{
    int start = -(m_state.brushSize / 2);

    for (int y = 0; y < m_state.brushSize; ++y) {
        for (int x = 0; x < m_state.brushSize; ++x) {

            paintTerrain(
                column + start + x,
                row + start + y,
                type
            );
        }
    }
}

void EditorPainting::floodFill(int column, int row, TerrainType type)
{
    TerrainCell* start = getTerrainCell(column, row);

    if (!start)
        return;

    const TerrainType original = start->type;
    const std::string originalGroup = start->autotileGroup;
    const std::string targetGroup = type != TerrainType::Empty && m_state.autotileEnabled ? m_state.selectedAutotile : "";
    const std::string targetSprite = type != TerrainType::Empty && !m_state.autotileEnabled ? m_state.selectedType : "";

    if (original == type &&
        start->autotileGroup == targetGroup && start->spriteName == targetSprite)
        return;

    const int cols = m_state.currentScene.grid.cols;
    const int rows = m_state.currentScene.grid.rows;
    const auto bounds = m_state.currentScene.terrainBounds();

    std::vector<bool> visited(cols * rows, false);

    std::queue<std::pair<int, int>> cells;

    cells.push({ column, row });

    while (!cells.empty()) {

        auto [x, y] = cells.front();
        cells.pop();

        if (x < bounds.left || y < bounds.bottom ||
            x > bounds.right || y > bounds.top) {
            continue;
        }

        int index = (y - bounds.bottom) * cols + x - bounds.left;

        if (visited[index])continue;

        visited[index] = true;

        TerrainCell* cell = getTerrainCell(x, y);

        if (!cell || cell->type != original || cell->autotileGroup != originalGroup) continue;

        paintTerrain(x, y, type);

        cells.push({ x + 1, y });
        cells.push({ x - 1, y });
        cells.push({ x, y + 1 });
        cells.push({ x, y - 1 });
    }
}
