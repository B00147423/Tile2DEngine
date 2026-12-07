#include "editor_selection.h"
#include "editor_state.h"
#include "assets/asset_manager.h"
#include <algorithm>
#include <cmath>
#include "editor_painting.h"
#include "editor_history.h"

#include <unordered_set>

void EditorSelection::sortEntitiesIfNeeded() {
    if (!m_state.entitiesNeedSorting) return;
    std::stable_sort(m_state.currentScene.entities.begin(), m_state.currentScene.entities.end(), entityDrawsBefore);
    m_state.entitiesNeedSorting = false;
}

int EditorSelection::findObjectAtWorldPoint(const glm::vec2& point) {
    sortEntitiesIfNeeded();
    for (auto it = m_state.currentScene.entities.rbegin(); it != m_state.currentScene.entities.rend(); ++it) {
        if (it->layer != m_state.placementLayer) continue;
        const auto sprite = AssetManager::ResolveSprite(it->type);
        if (!sprite || !AssetManager::IsSpriteValid(*sprite)) continue;
        if (getSpriteWorldBounds(*it, *sprite, m_state.cellWidth, m_state.cellHeight).contains(point.x, point.y))
            return it->id;
    }
    return 0;
}

bool EditorSelection::isEntitySelected(int id) const {
    return std::find(m_state.selectedEntityIds.begin(), m_state.selectedEntityIds.end(), id) != m_state.selectedEntityIds.end();
}

void EditorSelection::handleSelection(EditorPainting& painting) {
    if (m_state.draggingSelection) {
        handleSelectionDrag(painting);
        return;
    }
    if (!m_state.sceneHovered || !ImGui::IsMouseClicked(0)) return;

    const glm::vec2 mouse = painting.getMouseWorldPosition();
    const int clickedId = findObjectAtWorldPoint(mouse);
    if (!ImGui::GetIO().KeyShift) m_state.selectedEntityIds.clear();

    if (clickedId == 0) {
        m_state.draggingSelection = true;
        m_state.selectionStart = m_state.selectionEnd = mouse;
    } else if (isEntitySelected(clickedId)) {
        std::erase(m_state.selectedEntityIds, clickedId);
    } else {
        m_state.selectedEntityIds.push_back(clickedId);
    }
}

void EditorSelection::handleSelectionDrag(EditorPainting& painting) {
    m_state.selectionEnd = painting.getMouseWorldPosition();
    if (ImGui::IsKeyPressed(ImGuiKey_Escape, false)) {
        m_state.draggingSelection = false;
        return;
    }

    if (ImGui::IsMouseReleased(0)) {
        const WorldBounds box{
            std::min(m_state.selectionStart.x, m_state.selectionEnd.x), std::max(m_state.selectionStart.x, m_state.selectionEnd.x),
            std::min(m_state.selectionStart.y, m_state.selectionEnd.y), std::max(m_state.selectionStart.y, m_state.selectionEnd.y)
        };
        for (const auto& entity : m_state.currentScene.entities) {
            if (entity.layer != m_state.placementLayer || isEntitySelected(entity.id)) continue;
            const auto sprite = AssetManager::ResolveSprite(entity.type);
            if (!sprite || !AssetManager::IsSpriteValid(*sprite)) continue;
            if (box.contains(getSpriteWorldBounds(entity, *sprite, m_state.cellWidth, m_state.cellHeight)))
                m_state.selectedEntityIds.push_back(entity.id);
        }
    }
    if (!ImGui::IsMouseDown(0)) m_state.draggingSelection = false;
}

void EditorSelection::eraseObjectsByIds(const std::vector<int>& ids) {
    const std::unordered_set<int> removed(ids.begin(), ids.end());
    for (const auto& entity : m_state.currentScene.entities) {
        if (removed.contains(entity.id)) history.recordObjectBeforeChange(entity.id);
    }
    if (std::erase_if(m_state.currentScene.entities, [&](const Entity& entity) {
        return removed.contains(entity.id);
    }) != 0) m_state.entitiesNeedSorting = true;
}

void EditorSelection::deleteSelectedEntities() {
    history.commitObjectHistoryAction();
    history.commitTerrainHistoryAction();
    if (m_state.selectedEntityIds.empty()) return;
    const auto selection = m_state.selectedEntityIds;
    const size_t previousHistorySize = m_state.undoStack.size();
    eraseObjectsByIds(selection);
    history.commitObjectHistoryAction();
    if (m_state.undoStack.size() != previousHistorySize)
        m_state.undoStack.back().selectionBefore = selection;
    m_state.selectedEntityIds.clear();
}
