#include "Editor.h"
#include <unordered_set>

void Editor::sortEntitiesIfNeeded() {
    if (!entitiesNeedSorting) return;
    std::stable_sort(currentScene.entities.begin(), currentScene.entities.end(), entityDrawsBefore);
    entitiesNeedSorting = false;
}

int Editor::findObjectAtWorldPoint(const glm::vec2& point) {
    sortEntitiesIfNeeded();
    for (auto it = currentScene.entities.rbegin(); it != currentScene.entities.rend(); ++it) {
        if (it->layer != placementLayer) continue;
        const auto sprite = assets.sprites.find(it->type);
        if (sprite == assets.sprites.end() || !assets.valid(sprite->second)) continue;
        if (getSpriteWorldBounds(*it, sprite->second, cellWidth, cellHeight).contains(point.x, point.y))
            return it->id;
    }
    return 0;
}

bool Editor::isEntitySelected(int id) const {
    return std::find(selectedEntityIds.begin(), selectedEntityIds.end(), id) != selectedEntityIds.end();
}

void Editor::handleSelection() {
    if (draggingSelection) {
        handleSelectionDrag();
        return;
    }
    if (!sceneHovered || !ImGui::IsMouseClicked(0)) return;

    const glm::vec2 mouse = getMouseWorldPosition();
    const int clickedId = findObjectAtWorldPoint(mouse);
    if (!ImGui::GetIO().KeyShift) selectedEntityIds.clear();

    if (clickedId == 0) {
        draggingSelection = true;
        selectionStart = selectionEnd = mouse;
    } else if (isEntitySelected(clickedId)) {
        std::erase(selectedEntityIds, clickedId);
    } else {
        selectedEntityIds.push_back(clickedId);
    }
}

void Editor::handleSelectionDrag() {
    selectionEnd = getMouseWorldPosition();
    if (ImGui::IsKeyPressed(ImGuiKey_Escape, false)) {
        draggingSelection = false;
        return;
    }

    if (ImGui::IsMouseReleased(0)) {
        const WorldBounds box{
            std::min(selectionStart.x, selectionEnd.x), std::max(selectionStart.x, selectionEnd.x),
            std::min(selectionStart.y, selectionEnd.y), std::max(selectionStart.y, selectionEnd.y)
        };
        for (const auto& entity : currentScene.entities) {
            if (entity.layer != placementLayer || isEntitySelected(entity.id)) continue;
            const auto sprite = assets.sprites.find(entity.type);
            if (sprite == assets.sprites.end() || !assets.valid(sprite->second)) continue;
            if (box.contains(getSpriteWorldBounds(entity, sprite->second, cellWidth, cellHeight)))
                selectedEntityIds.push_back(entity.id);
        }
    }
    if (!ImGui::IsMouseDown(0)) draggingSelection = false;
}

void Editor::eraseObjectsByIds(const std::vector<int>& ids) {
    const std::unordered_set<int> removed(ids.begin(), ids.end());
    for (const auto& entity : currentScene.entities) {
        if (removed.contains(entity.id)) recordObjectBeforeChange(entity.id);
    }
    if (std::erase_if(currentScene.entities, [&](const Entity& entity) {
        return removed.contains(entity.id);
    }) != 0) entitiesNeedSorting = true;
}

void Editor::deleteSelectedEntities() {
    commitObjectHistoryAction();
    commitTerrainHistoryAction();
    if (selectedEntityIds.empty()) return;
    const auto selection = selectedEntityIds;
    const size_t previousHistorySize = undoStack.size();
    eraseObjectsByIds(selection);
    commitObjectHistoryAction();
    if (undoStack.size() != previousHistorySize)
        undoStack.back().selectionBefore = selection;
    selectedEntityIds.clear();
}
