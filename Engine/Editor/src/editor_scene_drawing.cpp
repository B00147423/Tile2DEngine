#include "editor_scene_drawing.h"
#include "editor_state.h"
#include "assets/asset_manager.h"
#include <algorithm>
#include <cmath>
#include "editor_painting.h"
#include "editor_selection.h"
#include "renderer/sprite_renderer.h"

#include "assets/asset_manager.h"

void EditorSceneDrawing::drawInfiniteGrid() {
    // Don't update camera virtual size here - it causes zoom when editing red square
    // Camera virtual size is set when loading scenes, not during editing
    m_state.m_camera.resize(static_cast<int>(m_state.sceneSize.x), static_cast<int>(m_state.sceneSize.y));
    glm::mat4 proj = m_state.m_camera.getProjection();

    // Use shader and cached uniform
    m_state.m_gridShader.use();
    glUniformMatrix4fv(m_state.uProjectionLoc, 1, GL_FALSE, glm::value_ptr(proj));

    glm::vec2 camPos = m_state.m_camera.getPosition();
    float zoom = m_state.m_camera.getZoom();

    float halfH = m_state.m_camera.getVirtualHeight() * 0.5f / zoom;
    float halfW = halfH * m_state.sceneSize.x / m_state.sceneSize.y;

    float left = camPos.x - halfW * 2.0f;
    float right = camPos.x + halfW * 2.0f;
    float bottom = camPos.y - halfH * 2.0f;
    float top = camPos.y + halfH * 2.0f;

    float spacingX = m_state.cellWidth;
    float spacingY = m_state.cellHeight;

    // Use cached vector
    m_state.gridVertices.clear();
    m_state.gridVertices.reserve(20000);

    // Vertical lines
    float startX = std::floor(left / spacingX) * spacingX;
    for (float x = startX; x <= right; x += spacingX) {
        m_state.gridVertices.push_back(x); m_state.gridVertices.push_back(bottom);
        m_state.gridVertices.push_back(x); m_state.gridVertices.push_back(top);
    }

    // Horizontal lines
    float startY = std::floor(bottom / spacingY) * spacingY;
    for (float y = startY; y <= top; y += spacingY) {
        m_state.gridVertices.push_back(left);  m_state.gridVertices.push_back(y);
        m_state.gridVertices.push_back(right); m_state.gridVertices.push_back(y);
    }

    // Upload grid
    glBindVertexArray(m_state.gridVAO);
    glBindBuffer(GL_ARRAY_BUFFER, m_state.gridVBO);
    glBufferData(GL_ARRAY_BUFFER,m_state.gridVertices.size() * sizeof(float), m_state.gridVertices.data(), GL_DYNAMIC_DRAW);

    glUniform3f(m_state.uGridColorLoc, 0.35f, 0.35f, 0.35f);
    glDrawArrays(GL_LINES, 0, static_cast<GLsizei>(m_state.gridVertices.size() / 2));

    const auto bounds = m_state.currentScene.terrainBounds();
    drawOutlineRectangle({bounds.left * m_state.cellWidth, (bounds.right + 1.0f) * m_state.cellWidth,
        bounds.bottom * m_state.cellHeight, (bounds.top + 1.0f) * m_state.cellHeight}, {1.0f, 0.2f, 0.2f});
}

void EditorSceneDrawing::drawEntities() {
    glm::mat4 proj = m_state.m_camera.getProjection();

    selection.sortEntitiesIfNeeded();

    Entity preview{};
    const auto selected = AssetManager::ResolveSprite(m_state.selectedType);

    const bool showObjectPreview =
        m_state.editorMode == EditorMode::Paint &&
        m_state.paintTool != PaintTool::Rectangle &&
        selected != nullptr &&
        selected->terrainType == TerrainType::Empty &&
        painting.getPlacementCell(preview.gridX, preview.gridY);

    preview.type = m_state.selectedType;
    preview.layer = m_state.placementLayer;
    preview.baseCentered = m_state.placeObjectAtBase;

    //preview transformations.
    preview.rotation = m_state.placementTransform().rotation;
    preview.flipX = m_state.placementTransform().flipX;
    preview.flipY = m_state.placementTransform().flipY;

    m_renderer.drawScene(
        m_state.currentScene,
        proj,
        m_state.cellWidth,
        m_state.cellHeight,
        showObjectPreview ? &preview : nullptr
    );
}

void EditorSceneDrawing::drawSelectionHighlight() {
    if (m_state.editorMode != EditorMode::Select) return;
    for (const auto& entity : m_state.currentScene.entities) {
        if (!selection.isEntitySelected(entity.id)) continue;
        const auto sprite = AssetManager::ResolveSprite(entity.type);
        if (!sprite || !AssetManager::IsSpriteValid(*sprite)) continue;
        drawOutlineRectangle(getSpriteWorldBounds(entity, *sprite, m_state.cellWidth, m_state.cellHeight), {1.0f, 0.85f, 0.1f});
    }
}

void EditorSceneDrawing::drawPlacementPreview() {
    if (m_state.editorMode != EditorMode::Paint) return;

    const auto selected = AssetManager::ResolveSprite(m_state.selectedType);
    if (!m_state.autotileEnabled && selected != nullptr && selected->terrainType != TerrainType::Empty && m_state.paintTool == PaintTool::Brush) {

        Entity preview{};

        if (painting.getPlacementCell(preview.gridX, preview.gridY) &&
            m_state.currentScene.terrainCell(preview.gridX, preview.gridY, m_state.placementLayer)) {

            preview.type = m_state.selectedType;
            preview.rotation = m_state.placementTransform().rotation;
            preview.flipX = m_state.placementTransform().flipX;
            preview.flipY = m_state.placementTransform().flipY;

            m_renderer.drawSprite(
                preview,
                m_state.m_camera.getProjection(),
                m_state.cellWidth,
                m_state.cellHeight,
                0.45f
            );
        }
    }

    const bool terrainSelection = (m_state.autotileEnabled && AssetManager::autotileSets.contains(m_state.selectedAutotile)) ||
        (selected != nullptr && selected->terrainType != TerrainType::Empty);
    const bool terrainBrush = m_state.paintTool == PaintTool::Brush &&
        terrainSelection;
    if (m_state.paintTool == PaintTool::Rectangle || terrainBrush) {
        CellBounds bounds{};
        if (m_state.paintTool == PaintTool::Rectangle) {
            if (!m_state.draggingRectangle) return;
            bounds = painting.getRectangleBounds();
        } else {
            int column, row;
            if (!painting.getPlacementCell(column, row)) return;
            bounds.left = column - m_state.brushSize / 2;
            bounds.bottom = row - m_state.brushSize / 2;
            bounds.right = bounds.left + m_state.brushSize - 1;
            bounds.top = bounds.bottom + m_state.brushSize - 1;
        }
        if (terrainSelection) {
            const auto world = m_state.currentScene.terrainBounds();
            bounds.left = std::max(bounds.left, world.left);
            bounds.right = std::min(bounds.right, world.right);
            bounds.bottom = std::max(bounds.bottom, world.bottom);
            bounds.top = std::min(bounds.top, world.top);
            if (bounds.left > bounds.right || bounds.bottom > bounds.top) return;
        }

        drawOutlineRectangle({bounds.left * m_state.cellWidth, (bounds.right + 1.0f) * m_state.cellWidth,
            bounds.bottom * m_state.cellHeight, (bounds.top + 1.0f) * m_state.cellHeight}, {1.0f, 0.85f, 0.1f});
    }
    // Object previews are drawn with the scene so nearer objects occlude them.
}

void EditorSceneDrawing::drawSelectionBox() {
    if (m_state.editorMode != EditorMode::Select || !m_state.draggingSelection) return;
    drawOutlineRectangle({m_state.selectionStart.x, m_state.selectionEnd.x, m_state.selectionStart.y, m_state.selectionEnd.y},
        {0.2f, 0.8f, 1.0f});
}

void EditorSceneDrawing::drawOutlineRectangle(const WorldBounds& bounds, const glm::vec3& colour) {
    const float vertices[] = {
        bounds.left, bounds.bottom, bounds.right, bounds.bottom,
        bounds.right, bounds.top, bounds.left, bounds.top
    };
    const glm::mat4 projection = m_state.m_camera.getProjection();
    m_state.m_gridShader.use();
    glUniformMatrix4fv(m_state.uProjectionLoc, 1, GL_FALSE, glm::value_ptr(projection));
    glUniform3f(m_state.uGridColorLoc, colour.r, colour.g, colour.b);
    glBindVertexArray(m_state.boxVAO);
    glBindBuffer(GL_ARRAY_BUFFER, m_state.boxVBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_DYNAMIC_DRAW);
    glDrawArrays(GL_LINE_LOOP, 0, 4);
}

void EditorSceneDrawing::initGridBuffers() {
    if (m_state.gridBuffersInitialized) return;

    // Create VAO/VBO for grid
    glGenVertexArrays(1, &m_state.gridVAO);
    glGenBuffers(1, &m_state.gridVBO);

    glBindVertexArray(m_state.gridVAO);
    glBindBuffer(GL_ARRAY_BUFFER, m_state.gridVBO);
    // Set up vertex attributes (position: 2 floats)
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    glBindVertexArray(0); // Unbind

    // Create VAO/VBO for box
    glGenVertexArrays(1, &m_state.boxVAO);
    glGenBuffers(1, &m_state.boxVBO);

    glBindVertexArray(m_state.boxVAO);
    glBindBuffer(GL_ARRAY_BUFFER, m_state.boxVBO);
    // Set up vertex attributes (position: 2 floats)
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    glBindVertexArray(0); // Unbind

    // Cache uniform locations (must be called AFTER shaders are loaded!)
    m_state.uProjectionLoc = glGetUniformLocation(m_state.m_gridShader.id, "uProjection");
    m_state.uGridColorLoc = glGetUniformLocation(m_state.m_gridShader.id, "uColor");

    m_state.gridBuffersInitialized = true;
}

void EditorSceneDrawing::render() {
    if (!m_state.sceneVisible || !m_state.sceneFramebuffer) return;
    glBindFramebuffer(GL_FRAMEBUFFER, m_state.sceneFramebuffer);
    glViewport(0, 0, m_state.scenePixelWidth, m_state.scenePixelHeight);
    glDisable(GL_SCISSOR_TEST);
    glClearColor(0.1f, 0.1f, 0.1f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);


    drawInfiniteGrid();
    drawEntities();
    drawPlacementPreview();

    drawPhysicsColliders();

    drawSelectionHighlight();
    drawSelectionBox();

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void EditorSceneDrawing::drawPhysicsColliders()
{
    if (!m_state.showColliders) return;

    if (!m_physicsDebugInitialized)
    {
        m_physicsDebugRenderer.Init();

        m_physicsDebugInitialized = true;
    }

    std::unordered_map<int, Physics::PhysicsComponent> currentSettings;

    for (const Entity& entity : m_state.currentScene.entities)
    {
        const auto* physics = AssetManager::ResolvePhysics(entity);

        if (physics && physics->enabled)
        {
            currentSettings.emplace(entity.id, *physics);
        }
    }

    const bool changed =
        m_previousPhysicsEntities != m_state.currentScene.entities ||
        m_previousPhysicsSettings != currentSettings ||
        m_previousCellWidth != m_state.cellWidth ||
        m_previousCellHeight != m_state.cellHeight;

    if (changed || !m_previewPhysics.GetWorld())
    {
        m_previewPhysics.Build(m_state.currentScene);

        m_previousPhysicsEntities = m_state.currentScene.entities;

        m_previousPhysicsSettings = std::move(currentSettings);

        m_previousCellWidth = m_state.cellWidth;
        m_previousCellHeight = m_state.cellHeight;
    }

    const auto* world = m_previewPhysics.GetWorld();

    if (world)
    {
        m_physicsDebugRenderer.Draw(*world, m_state.m_camera.getProjection());
    }
}
