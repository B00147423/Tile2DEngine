#include "Editor.h"
#include <unordered_set>

void Editor::clearEditHistory() {
    undoStack.clear();
    redoStack.clear();
    currentAction.clear();
    pendingObjectChanges.clear();
    pendingObjectIndices.clear();
    recordingObjects = false;
    paintingStroke = false;
    strokeButton = -1;
    draggingRectangle = false;
    draggingSelection = false;
}

void Editor::beginTerrainHistoryAction() {
    commitObjectHistoryAction();
    currentAction.clear();
}

void Editor::beginObjectHistoryAction() {
    if (recordingObjects) return;
    commitTerrainHistoryAction();
    pendingObjectChanges.clear();
    pendingObjectIndices.clear();
    recordingObjects = true;
}

void Editor::recordObjectBeforeChange(int id) {
    beginObjectHistoryAction();
    if (pendingObjectIndices.contains(id)) return;
    ObjectChange change{id};
    const auto& entities = currentScene.entities;
    const auto found = std::find_if(entities.begin(), entities.end(),
        [&](const Entity& entity) { return entity.id == id; });
    if (found != entities.end()) {
        change.before = *found;
        change.beforeIndex = static_cast<size_t>(found - entities.begin());
    }
    pendingObjectIndices[id] = pendingObjectChanges.size();
    pendingObjectChanges.push_back(std::move(change));
}

void Editor::commitObjectHistoryAction() {
    if (!recordingObjects) return;
    recordingObjects = false;
    // Capture only the objects touched by this gesture, even if rendering sorted them.
    for (size_t i = 0; i < currentScene.entities.size(); ++i) {
        const auto& entity = currentScene.entities[i];
        const auto found = pendingObjectIndices.find(entity.id);
        if (found == pendingObjectIndices.end()) continue;
        auto& change = pendingObjectChanges[found->second];
        change.after = entity;
        change.afterIndex = i;
    }
    std::erase_if(pendingObjectChanges, [](const ObjectChange& change) {
        return change.before == change.after;
    });
    pendingObjectIndices.clear();
    if (pendingObjectChanges.empty()) return;

    EditorAction action;
    action.objects = std::move(pendingObjectChanges);
    undoStack.push_back(std::move(action));
    redoStack.clear();
    std::unordered_set<int> present;
    for (const auto& entity : currentScene.entities) present.insert(entity.id);
    std::erase_if(selectedEntityIds, [&](int id) { return !present.contains(id); });
}

void Editor::commitTerrainHistoryAction() {
    paintingStroke = false;
    strokeButton = -1;
    if (currentAction.empty()) return;
    EditorAction action;
    action.terrain = std::move(currentAction);
    currentAction.clear();
    undoStack.push_back(std::move(action));
    redoStack.clear();
}

void Editor::applyHistoryAction(const EditorAction& action, bool undo) {
    if (undo) {
        for (auto it = action.terrain.rbegin(); it != action.terrain.rend(); ++it)
            if (auto* cell = getTerrainCell(it->column, it->row)) *cell = it->before;
    } else {
        for (const auto& change : action.terrain)
            if (auto* cell = getTerrainCell(change.column, change.row)) *cell = change.after;
    }
    if (action.objects.empty()) return;

    auto& entities = currentScene.entities;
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

    selectedEntityIds = undo ? action.selectionBefore : std::vector<int>{};
    entitiesNeedSorting = true;
}

void Editor::undoLastAction() {
    commitObjectHistoryAction();
    commitTerrainHistoryAction();
    if (undoStack.empty()) return;
    draggingSelection = draggingRectangle = false;
    EditorAction action = std::move(undoStack.back());
    undoStack.pop_back();
    applyHistoryAction(action, true);
    redoStack.push_back(std::move(action));
}

void Editor::redoLastAction() {
    commitObjectHistoryAction();
    commitTerrainHistoryAction();
    if (redoStack.empty()) return;
    draggingSelection = draggingRectangle = false;
    EditorAction action = std::move(redoStack.back());
    redoStack.pop_back();
    applyHistoryAction(action, false);
    undoStack.push_back(std::move(action));
}

void Editor::handleEditorShortcuts() {
    const ImGuiIO& io = ImGui::GetIO();

    // Leave keys to UI fields and other active controls.
    if (!inputActive || !sceneVisible ||
        io.WantTextInput || io.WantCaptureKeyboard ||
        ImGui::IsAnyItemActive())
        return;

    // Finish the current mouse gesture before accepting shortcuts.
    if (draggingSelection || draggingRectangle || paintingStroke || recordingObjects)
        return;

    if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_Z, false)) {
        undoLastAction();
    }
    else if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_Y, false)) {
        redoLastAction();
    }
    else if (editorMode == EditorMode::Select &&
             ImGui::IsKeyPressed(ImGuiKey_Delete, false)) {
        deleteSelectedEntities();
    }
}
