#include "editor_history.h"
#include "editor_state.h"
#include "assets/asset_manager.h"
#include <algorithm>
#include <cmath>
#include "editor_selection.h"
#include <unordered_set>


void EditorHistory::clearEditHistory() {
    m_state.undoStack.clear();
    m_state.redoStack.clear();
    m_state.currentAction.clear();
    terrainChangeIndices.clear();
    m_state.pendingObjectChanges.clear();
    m_state.pendingObjectIndices.clear();
    m_state.recordingObjects = false;
    m_state.paintingStroke = false;
    m_state.strokeButton = -1;
    m_state.draggingRectangle = false;
    m_state.draggingSelection = false;
}

void EditorHistory::beginTerrainHistoryAction() {
    commitObjectHistoryAction();
    m_state.currentAction.clear();
    terrainChangeIndices.clear();
}

void EditorHistory::beginObjectHistoryAction() {
    if (m_state.recordingObjects) return;
    commitTerrainHistoryAction();
    m_state.pendingObjectChanges.clear();
    m_state.pendingObjectIndices.clear();
    m_state.recordingObjects = true;
}

void EditorHistory::recordObjectBeforeChange(int id) {
    beginObjectHistoryAction();
    if (m_state.pendingObjectIndices.contains(id)) return;
    ObjectChange change{id};
    const auto& entities = m_state.currentScene.entities;
    const auto found = std::find_if(entities.begin(), entities.end(),
        [&](const Entity& entity) { return entity.id == id; });
    if (found != entities.end()) {
        change.before = *found;
        change.beforeIndex = static_cast<size_t>(found - entities.begin());
    }
    m_state.pendingObjectIndices[id] = m_state.pendingObjectChanges.size();
    m_state.pendingObjectChanges.push_back(std::move(change));
}

void EditorHistory::commitObjectHistoryAction() {
    if (!m_state.recordingObjects) return;
    m_state.recordingObjects = false;
    // Capture only the objects touched by this gesture, even if rendering sorted them.
    for (size_t i = 0; i < m_state.currentScene.entities.size(); ++i) {
        const auto& entity = m_state.currentScene.entities[i];
        const auto found = m_state.pendingObjectIndices.find(entity.id);
        if (found == m_state.pendingObjectIndices.end()) continue;
        auto& change = m_state.pendingObjectChanges[found->second];
        change.after = entity;
        change.afterIndex = i;
    }
    std::erase_if(m_state.pendingObjectChanges, [](const ObjectChange& change) {
        return change.before == change.after;
    });
    m_state.pendingObjectIndices.clear();
    if (m_state.pendingObjectChanges.empty()) return;

    EditorAction action;
    action.objects = std::move(m_state.pendingObjectChanges);
    m_state.undoStack.push_back(std::move(action));
    m_state.redoStack.clear();
    std::unordered_set<int> present;
    for (const auto& entity : m_state.currentScene.entities) present.insert(entity.id);
    std::erase_if(m_state.selectedEntityIds, [&](int id) { return !present.contains(id); });
}

void EditorHistory::commitTerrainHistoryAction() {
    m_state.paintingStroke = false;
    m_state.strokeButton = -1;
	terrainChangeIndices.clear();
    if (m_state.currentAction.empty()) return;
    EditorAction action;
    action.terrain = std::move(m_state.currentAction);
    m_state.currentAction.clear();
    m_state.undoStack.push_back(std::move(action));
    m_state.redoStack.clear();
}

void EditorHistory::applyHistoryAction(const EditorAction& action, bool undo) {
    // A stroke may touch a cell repeatedly; reverse replay restores its original value.
    if (undo) {
        for (auto it = action.terrain.rbegin(); it != action.terrain.rend(); ++it)
            if (auto* cell = m_state.currentScene.terrainCell(it->column, it->row, it->layer)) *cell = it->before;
    } else {
        for (const auto& change : action.terrain)
            if (auto* cell = m_state.currentScene.terrainCell(change.column, change.row, change.layer)) *cell = change.after;
    }
    if (action.objects.empty()) return;

    auto& entities = m_state.currentScene.entities;
    std::unordered_set<int> changedIds;
    std::vector<std::pair<size_t, const Entity*>> restored;
    for (const auto& change : action.objects) {
        changedIds.insert(change.id);
        const auto& state = undo ? change.before : change.after;
        if (state) restored.emplace_back(undo ? change.beforeIndex : change.afterIndex, &*state);
    }
    std::erase_if(entities, [&](const Entity& entity) { return changedIds.contains(entity.id); });
    std::stable_sort(restored.begin(), restored.end(),
        [](const auto& a, const auto& b) { return a.first < b.first; });
    for (const auto& [index, entity] : restored)
        entities.insert(entities.begin() + std::min(index, entities.size()), *entity);

    m_state.selectedEntityIds = undo ? action.selectionBefore : std::vector<int>{};
    m_state.entitiesNeedSorting = true;
}

void EditorHistory::undoLastAction() {
    commitObjectHistoryAction();
    commitTerrainHistoryAction();
    if (m_state.undoStack.empty()) return;
    m_state.draggingSelection = m_state.draggingRectangle = false;
    EditorAction action = std::move(m_state.undoStack.back());
    m_state.undoStack.pop_back();
    applyHistoryAction(action, true);
    m_state.redoStack.push_back(std::move(action));
}

void EditorHistory::redoLastAction() {
    commitObjectHistoryAction();
    commitTerrainHistoryAction();
    if (m_state.redoStack.empty()) return;
    m_state.draggingSelection = m_state.draggingRectangle = false;
    EditorAction action = std::move(m_state.redoStack.back());
    m_state.redoStack.pop_back();
    applyHistoryAction(action, false);
    m_state.undoStack.push_back(std::move(action));
}

void EditorHistory::handleEditorShortcuts(EditorSelection& selection) {
    const ImGuiIO& io = ImGui::GetIO();

    // Leave keys to UI fields and other active controls.
    if (!m_state.inputActive || !m_state.sceneVisible ||
        io.WantTextInput || io.WantCaptureKeyboard ||
        ImGui::IsAnyItemActive())
        return;

    // Finish the current mouse gesture before accepting shortcuts.
    if (m_state.draggingSelection || m_state.draggingRectangle || m_state.paintingStroke || m_state.recordingObjects)
        return;

    if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_Z, false)) {
        undoLastAction();
    }
    else if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_Y, false)) {
        redoLastAction();
    }
    else if (m_state.editorMode == EditorMode::Select &&
             ImGui::IsKeyPressed(ImGuiKey_Delete, false)) {
        selection.deleteSelectedEntities();
    }
}

void EditorHistory::recordTerrainChange(int column, int row, const TerrainCell& before, const TerrainCell& after) {
	auto& changes = m_state.currentAction;

    const int layer = m_state.placementLayer;

    const std::uint64_t key =
        (static_cast<std::uint64_t>(
            static_cast<std::uint32_t>(column)) << 32) |
        static_cast<std::uint32_t>(row);

    auto& indices = terrainChangeIndices[layer];

    auto existing = indices.find(key);

    if (existing != indices.end()) {
        changes[existing->second].after = after;
    }
    else {
        indices[key] = changes.size();

        changes.push_back({
            column,
            row,
            before,
            after,
            layer
            });
    }
}