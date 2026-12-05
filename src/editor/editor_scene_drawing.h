#pragma once

#include "../scene/sprite.h"
#include <glm/glm.hpp>

struct EditorState;
class EditorPainting;
class EditorSelection;
class SpriteRenderer;

class EditorSceneDrawing {
public:
    explicit EditorSceneDrawing(EditorState& state, SpriteRenderer& m_renderer, EditorPainting& painting, EditorSelection& selection)
        : m_state(state), m_renderer(m_renderer), painting(painting), selection(selection) {}

    void drawInfiniteGrid();
    void drawEntities();
    void drawSelectionHighlight();
    void drawPlacementPreview();
    void drawSelectionBox();
    void drawOutlineRectangle(const WorldBounds& bounds, const glm::vec3& colour);
    void initGridBuffers();
    void render();

private:
    EditorState& m_state;
    SpriteRenderer& m_renderer;
    EditorPainting& painting;
    EditorSelection& selection;
};
