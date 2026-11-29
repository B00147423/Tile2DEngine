#include "Editor.h"
#include "AssetManager.h"

void Editor::drawInfiniteGrid() {
    // Don't update camera virtual size here - it causes zoom when editing red square
    // Camera virtual size is set when loading scenes, not during editing
    m_camera.resize(static_cast<int>(sceneSize.x), static_cast<int>(sceneSize.y));
    glm::mat4 proj = m_camera.getProjection();

    // Use shader and cached uniform
    m_gridShader.use();
    glUniformMatrix4fv(uProjectionLoc, 1, GL_FALSE, glm::value_ptr(proj));

    glm::vec2 camPos = m_camera.getPosition();
    float zoom = m_camera.getZoom();

    float halfH = m_camera.getVirtualHeight() * 0.5f / zoom;
    float halfW = halfH * sceneSize.x / sceneSize.y;

    float left = camPos.x - halfW * 2.0f;
    float right = camPos.x + halfW * 2.0f;
    float bottom = camPos.y - halfH * 2.0f;
    float top = camPos.y + halfH * 2.0f;

    float spacingX = cellWidth;
    float spacingY = cellHeight;

    // Use cached vector
    gridVertices.clear();
    gridVertices.reserve(20000);

    // Vertical lines
    float startX = std::floor(left / spacingX) * spacingX;
    for (float x = startX; x <= right; x += spacingX) {
        gridVertices.push_back(x); gridVertices.push_back(bottom);
        gridVertices.push_back(x); gridVertices.push_back(top);
    }

    // Horizontal lines
    float startY = std::floor(bottom / spacingY) * spacingY;
    for (float y = startY; y <= top; y += spacingY) {
        gridVertices.push_back(left);  gridVertices.push_back(y);
        gridVertices.push_back(right); gridVertices.push_back(y);
    }

    // Upload grid
    glBindVertexArray(gridVAO);
    glBindBuffer(GL_ARRAY_BUFFER, gridVBO);
    glBufferData(GL_ARRAY_BUFFER,gridVertices.size() * sizeof(float), gridVertices.data(), GL_DYNAMIC_DRAW);

    glUniform3f(uGridColorLoc, 0.35f, 0.35f, 0.35f);
    glDrawArrays(GL_LINES, 0, static_cast<GLsizei>(gridVertices.size() / 2));

    const auto bounds = currentScene.terrainBounds();
    drawOutlineRectangle({bounds.left * cellWidth, (bounds.right + 1.0f) * cellWidth,
        bounds.bottom * cellHeight, (bounds.top + 1.0f) * cellHeight}, {1.0f, 0.2f, 0.2f});
}

void Editor::drawEntities() {
    glm::mat4 proj = m_camera.getProjection();

    sortEntitiesIfNeeded();

    Entity preview{};
    const auto selected = assets.sprites.find(selectedType);
    const bool showObjectPreview = editorMode == EditorMode::Paint &&
        paintTool != PaintTool::Rectangle &&
        selected != assets.sprites.end() &&
        selected->second.terrainType == TerrainType::Empty &&
        getPlacementCell(preview.gridX, preview.gridY);
    preview.type = selectedType;
    preview.layer = placementLayer;
    preview.baseCentered = placeObjectAtBase;
    m_renderer.drawScene(currentScene, proj, cellWidth, cellHeight,
        showObjectPreview ? &preview : nullptr);
}

void Editor::drawSelectionHighlight() {
    if (editorMode != EditorMode::Select) return;
    for (const auto& entity : currentScene.entities) {
        if (!isEntitySelected(entity.id)) continue;
        const auto sprite = assets.sprites.find(entity.type);
        if (sprite == assets.sprites.end() || !assets.valid(sprite->second)) continue;
        drawOutlineRectangle(getSpriteWorldBounds(entity, sprite->second, cellWidth, cellHeight),
            {1.0f, 0.85f, 0.1f});
    }
}

void Editor::drawPlacementPreview() {
    if (editorMode != EditorMode::Paint) return;

    const auto selected = assets.sprites.find(selectedType);
    const bool terrainBrush = paintTool == PaintTool::Brush &&
        selected != assets.sprites.end() && selected->second.terrainType != TerrainType::Empty;
    if (paintTool == PaintTool::Rectangle || terrainBrush) {
        CellBounds bounds{};
        if (paintTool == PaintTool::Rectangle) {
            if (!draggingRectangle) return;
            bounds = getRectangleBounds();
        } else {
            int column, row;
            if (!getPlacementCell(column, row)) return;
            bounds.left = column - brushSize / 2;
            bounds.bottom = row - brushSize / 2;
            bounds.right = bounds.left + brushSize - 1;
            bounds.top = bounds.bottom + brushSize - 1;
        }
        if (selected != assets.sprites.end() && selected->second.terrainType != TerrainType::Empty) {
            const auto world = currentScene.terrainBounds();
            bounds.left = std::max(bounds.left, world.left);
            bounds.right = std::min(bounds.right, world.right);
            bounds.bottom = std::max(bounds.bottom, world.bottom);
            bounds.top = std::min(bounds.top, world.top);
            if (bounds.left > bounds.right || bounds.bottom > bounds.top) return;
        }

        drawOutlineRectangle({bounds.left * cellWidth, (bounds.right + 1.0f) * cellWidth,
            bounds.bottom * cellHeight, (bounds.top + 1.0f) * cellHeight}, {1.0f, 0.85f, 0.1f});
    }
    // Object previews are drawn with the scene so nearer objects occlude them.
}

void Editor::drawSelectionBox() {
    if (editorMode != EditorMode::Select || !draggingSelection) return;
    drawOutlineRectangle({selectionStart.x, selectionEnd.x, selectionStart.y, selectionEnd.y},
        {0.2f, 0.8f, 1.0f});
}

void Editor::drawOutlineRectangle(const WorldBounds& bounds, const glm::vec3& colour) {
    const float vertices[] = {
        bounds.left, bounds.bottom, bounds.right, bounds.bottom,
        bounds.right, bounds.top, bounds.left, bounds.top
    };
    const glm::mat4 projection = m_camera.getProjection();
    m_gridShader.use();
    glUniformMatrix4fv(uProjectionLoc, 1, GL_FALSE, glm::value_ptr(projection));
    glUniform3f(uGridColorLoc, colour.r, colour.g, colour.b);
    glBindVertexArray(boxVAO);
    glBindBuffer(GL_ARRAY_BUFFER, boxVBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_DYNAMIC_DRAW);
    glDrawArrays(GL_LINE_LOOP, 0, 4);
}
