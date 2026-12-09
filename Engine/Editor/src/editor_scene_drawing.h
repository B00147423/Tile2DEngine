#pragma once

#include "scene/sprite.h"
#include <glm/glm.hpp>
#include "physics/scene_physics.h"
#include "physics/physics_debug_renderer.h"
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
    void drawPhysicsColliders();
private:
    EditorState& m_state;
    SpriteRenderer& m_renderer;
    EditorPainting& painting;
    EditorSelection& selection;

    Physics::ScenePhysics m_previewPhysics;
    Physics::PhysicsDebugRenderer m_physicsDebugRenderer;

    bool m_physicsDebugInitialized = false;

    std::vector<Entity> m_previousPhysicsEntities;

    std::unordered_map<int, Physics::PhysicsComponent> m_previousPhysicsSettings;

    float m_previousCellWidth = 0.0f;
    float m_previousCellHeight = 0.0f;
};
