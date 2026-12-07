#pragma once

#include <glm/glm.hpp>
#include <vector>

struct EditorState;
class EditorPainting;
class EditorHistory;

class EditorSelection {
public:
    explicit EditorSelection(EditorState& state, EditorHistory& history)
        : m_state(state), history(history) {}

    void sortEntitiesIfNeeded();
    int findObjectAtWorldPoint(const glm::vec2& point);
    bool isEntitySelected(int id) const;
    void handleSelection(EditorPainting& painting);
    void handleSelectionDrag(EditorPainting& painting);
    void eraseObjectsByIds(const std::vector<int>& ids);
    void deleteSelectedEntities();

private:
    EditorState& m_state;
    EditorHistory& history;
};
