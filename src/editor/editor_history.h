#pragma once
#include "../scene/scene.h"
#include <optional>

struct TerrainChange {
    int column;
    int row;
    TerrainCell before;
    TerrainCell after;
};

using TerrainAction = std::vector<TerrainChange>;

// Missing before = creation; missing after = deletion; both = replacement.
struct ObjectChange {
    int id;
    std::optional<Entity> before;
    std::optional<Entity> after;
    size_t beforeIndex = 0;
    size_t afterIndex = 0;
};

struct EditorAction {
    TerrainAction terrain;
    std::vector<ObjectChange> objects;
    std::vector<int> selectionBefore;
};


struct EditorState;
class EditorSelection;

class EditorHistory {
public:
    explicit EditorHistory(EditorState& state)
        : m_state(state) {}

    void clearEditHistory();
    void beginTerrainHistoryAction();
    void beginObjectHistoryAction();
    void recordObjectBeforeChange(int id);
    void commitObjectHistoryAction();
    void commitTerrainHistoryAction();
    void applyHistoryAction(const EditorAction& action, bool undo);
    void undoLastAction();
    void redoLastAction();
    void handleEditorShortcuts(EditorSelection& selection);

private:
    EditorState& m_state;
};
