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
    glDrawArrays(GL_LINES, 0, gridVertices.size() / 2);


    // Draw red camera box
    boxVertices.clear();
    boxVertices.reserve(16);


    const auto bounds = currentScene.terrainBounds();
    const float x0 = bounds.left * cellWidth;
    const float x1 = (bounds.right + 1.0f) * cellWidth;
    const float y0 = bounds.bottom * cellHeight;
    const float y1 = (bounds.top + 1.0f) * cellHeight;
    boxVertices = {x0, y0, x1, y0, x1, y0, x1, y1,
        x1, y1, x0, y1, x0, y1, x0, y0};

    glBindVertexArray(boxVAO);
    glBindBuffer(GL_ARRAY_BUFFER, boxVBO);
    glBufferData(GL_ARRAY_BUFFER, boxVertices.size() * sizeof(float), boxVertices.data(), GL_STATIC_DRAW);

    glUniform3f(uGridColorLoc, 1.0f, 0.2f, 0.2f);
    glDrawArrays(GL_LINES, 0, boxVertices.size() / 2);
}

void Editor::drawEntities() {
    glm::mat4 proj = m_camera.getProjection();

    // Sort only when needed
    if (entitiesNeedSorting) {
        std::stable_sort(currentScene.entities.begin(), currentScene.entities.end(),
            entityDrawsBefore);
        entitiesNeedSorting = false;
    }

    Entity preview{};
    const auto selected = assets.sprites.find(selectedType);
    const bool showObjectPreview = paintTool != PaintTool::Rectangle &&
        selected != assets.sprites.end() &&
        selected->second.terrainType == TerrainType::Empty &&
        getPlacementCell(preview.gridX, preview.gridY);
    preview.type = selectedType;
    preview.layer = placementLayer;
    preview.baseCentered = placeObjectAtBase;
    m_renderer.drawScene(currentScene, proj, cellWidth, cellHeight,
        showObjectPreview ? &preview : nullptr);
}

void Editor::drawPlacementPreview() {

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

        const float x0 = bounds.left * cellWidth;
        const float x1 = (bounds.right + 1.0f) * cellWidth;
        const float y0 = bounds.bottom * cellHeight;
        const float y1 = (bounds.top + 1.0f) * cellHeight;

        const float vertices[] = {
            x0, y0,
            x1, y0,
            x1, y1,
            x0, y1
        };

        const glm::mat4 projection = m_camera.getProjection();

        m_gridShader.use();

        glUniformMatrix4fv(
            uProjectionLoc, 1, GL_FALSE,
            glm::value_ptr(projection)
        );

        glUniform3f(uGridColorLoc, 1.0f, 0.85f, 0.1f);

        glBindVertexArray(boxVAO);
        glBindBuffer(GL_ARRAY_BUFFER, boxVBO);

        glBufferData(GL_ARRAY_BUFFER,  sizeof(vertices), vertices, GL_DYNAMIC_DRAW );

        glDrawArrays(GL_LINE_LOOP, 0, 4);
        return;
    }


    // Object previews are drawn with the scene so nearer objects occlude them.
}

