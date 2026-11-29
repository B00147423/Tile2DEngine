#include "Editor.h"

CellBounds Editor::getRectangleBounds() const
{
    return {
        std::min(rectangleStartColumn, rectangleEndColumn),
        std::max(rectangleStartColumn, rectangleEndColumn),
        std::min(rectangleStartRow, rectangleEndRow),
        std::max(rectangleStartRow, rectangleEndRow)
    };
}

void Editor::placeTile(int column, int row){
	if (selectedType.empty()) return;

    const auto sprite = assets.sprites.find(selectedType);

	if (sprite == assets.sprites.end() ||
		!assets.valid(sprite->second)) {
		return;
	}

	const auto existing = std::find_if(
		currentScene.entities.begin(),
		currentScene.entities.end(),
		[&](const Entity& entity) {
			return
				entity.gridX == column &&
				entity.gridY == row &&
				entity.layer == placementLayer;
		}
	);

	if (existing != currentScene.entities.end()) {
        // Replace the existing entity's sprite.
        existing->type = selectedType;
        existing->baseCentered = placeObjectAtBase;
        return;
	}

	Entity entity{};
	entity.id = currentScene.nextEntityId++;
	entity.type = selectedType;
	entity.gridX = column;
	entity.gridY = row;
	entity.layer = placementLayer;
    entity.baseCentered = placeObjectAtBase;

	currentScene.entities.push_back(entity);
	entitiesNeedSorting = true;
}

/*
this function handles the placement of entities in the scene based on user input.
It checks for mouse clicks and drags to place or remove entities on the grid. It also supports
rectangle fill mode, allowing users to place multiple entities in a rectangular area
by dragging the mouse. The function ensures that entities are only placed
if they do not already exist at the specified grid coordinates and layer.
*/

void Editor::handleEntityPlacement() {
    if (paintingStroke && (strokeButton < 0 || !ImGui::IsMouseDown(strokeButton)))
        endTerrainAction();
    const auto sprite = assets.sprites.find(selectedType);
    const bool terrain = sprite != assets.sprites.end() &&
        assets.valid(sprite->second) && sprite->second.terrainType != TerrainType::Empty;
    const TerrainType type = terrain ? sprite->second.terrainType : TerrainType::Empty;
    int column = 0, row = 0;
    const bool overScene = getPlacementCell(column, row);
    if (paintTool == PaintTool::Rectangle) {
        if (overScene && (ImGui::IsMouseClicked(0) || ImGui::IsMouseClicked(1))) {
            draggingRectangle = true;
            strokeButton = ImGui::IsMouseClicked(1) ? 1 : 0;
            rectangleStartColumn = rectangleEndColumn = column;
            rectangleStartRow = rectangleEndRow = row;
        }
        if (draggingRectangle && overScene) {
            rectangleEndColumn = column;
            rectangleEndRow = row;
        }
        if (ImGui::IsKeyPressed(ImGuiKey_Escape, false)) draggingRectangle = false;
        if (draggingRectangle && ImGui::IsMouseReleased(strokeButton)) {
            draggingRectangle = false;
            if (overScene) {
                auto bounds = getRectangleBounds();
                const bool erase = strokeButton == 1;
                beginTerrainAction();
                if (terrain) {
                    const auto world = currentScene.terrainBounds();
                    bounds.left = std::max(bounds.left, world.left);
                    bounds.right = std::min(bounds.right, world.right);
                    bounds.bottom = std::max(bounds.bottom, world.bottom);
                    bounds.top = std::min(bounds.top, world.top);
                }
                for (int y = bounds.bottom; y <= bounds.top; ++y)
                    for (int x = bounds.left; x <= bounds.right; ++x) {
                        if (terrain) paintTerrain(x, y, erase ? TerrainType::Empty : type);
                        else if (erase) {
                            std::erase_if(currentScene.entities, [&](const Entity& e) {
                                return e.gridX == x && e.gridY == y && e.layer == placementLayer;
                            });
                            entitiesNeedSorting = true;
                        }
                        else placeTile(x, y);
                    }
                endTerrainAction();
            }
        }
        return;
    }
    if (!overScene) return;
    const bool erase = ImGui::IsMouseDown(1) || ImGui::IsMouseClicked(1);
    if (erase && !terrain) {
        const auto existing = std::find_if(currentScene.entities.begin(), currentScene.entities.end(),
            [&](const Entity& e) { return e.gridX == column && e.gridY == row && e.layer == placementLayer; });
        if (existing != currentScene.entities.end()) {
            currentScene.entities.erase(existing);
            entitiesNeedSorting = true;
        }
        // Consume the entire object erase gesture, including frames after the
        // object is gone, so holding right-click never reaches the ground below.
        return;
    }
    if (terrain) {
        const int button = erase ? 1 : 0;
        const TerrainType target = erase ? TerrainType::Empty : type;
        if (paintTool == PaintTool::Bucket) {
            if (ImGui::IsMouseClicked(button)) {
                beginTerrainAction();
                floodFill(column, row, target);
                endTerrainAction();
            }
        } else {
            if (ImGui::IsMouseClicked(button)) {
                endTerrainAction();
                beginTerrainAction();
                paintingStroke = true;
                strokeButton = button;
            }
            if (paintingStroke && strokeButton == button &&
                (ImGui::IsMouseDown(button) || ImGui::IsMouseClicked(button)))
                paintBrush(column, row, target);
        }
    } else if (ImGui::IsMouseDown(0) || ImGui::IsMouseClicked(0)) {
        placeTile(column, row);
    }
}

void Editor::processInput() {
    GLFWwindow* handle = m_window.getHandle();
    const float moveSpeed = 10.0f * zoom;

    if (glfwGetKey(handle, GLFW_KEY_W) == GLFW_PRESS) cameraY += moveSpeed;
    if (glfwGetKey(handle, GLFW_KEY_S) == GLFW_PRESS) cameraY -= moveSpeed;
    if (glfwGetKey(handle, GLFW_KEY_A) == GLFW_PRESS) cameraX -= moveSpeed;
    if (glfwGetKey(handle, GLFW_KEY_D) == GLFW_PRESS) cameraX += moveSpeed;

    m_camera.setPosition(cameraX, cameraY);
}

glm::vec2 Editor::getMouseWorldPosition() {
    const ImVec2 mouse = ImGui::GetMousePos();
    const float viewportWidth = sceneSize.x;
    const float viewportHeight = sceneSize.y;
    const float viewX = mouse.x - sceneOrigin.x;
    const float viewY = viewportHeight - (mouse.y - sceneOrigin.y);
    const float normalizedX = (viewX / viewportWidth) * 2.0f - 1.0f;
    const float normalizedY = (viewY / viewportHeight) * 2.0f - 1.0f;

    // Get camera properties
    glm::vec2 camPos = m_camera.getPosition();
    float zoom = m_camera.getZoom();

    // Match camera projection calculation exactly
    // Use camera's actual virtual size (gameViewWidth/gameViewHeight)
    float virtualWidth = m_camera.getVirtualWidth();   // Use camera's virtual width
    float virtualHeight = m_camera.getVirtualHeight(); // Use camera's virtual height
    float aspect = static_cast<float>(viewportWidth) / static_cast<float>(viewportHeight);

    float halfHeight = (virtualHeight * 0.5f) / zoom;
    float halfWidth = halfHeight * aspect;

    // Convert normalized coordinates to world space
    float worldX = camPos.x + normalizedX * halfWidth;
    float worldY = camPos.y + normalizedY * halfHeight;

    return { worldX, worldY };
}

bool Editor::getPlacementCell(int& column, int& row) {
    if (!inputActive || isPanning)
        return false;

    if (!sceneVisible || !sceneHovered)
        return false;

    if (!std::isfinite(cellWidth) ||
        !std::isfinite(cellHeight) ||
        cellWidth <= 0.0f ||
        cellHeight <= 0.0f) {
        return false;
    }

    const ImVec2 mouse = ImGui::GetMousePos();
    if (sceneSize.x <= 0 || sceneSize.y <= 0 ||
        mouse.x < sceneOrigin.x || mouse.x >= sceneOrigin.x + sceneSize.x ||
        mouse.y < sceneOrigin.y || mouse.y >= sceneOrigin.y + sceneSize.y)
        return false;

    const glm::vec2 position = getMouseWorldPosition();

    column = static_cast<int>(
        std::floor(position.x / cellWidth)
    );

    row = static_cast<int>(
        std::floor(position.y / cellHeight)
    );

    return true;
}


TerrainCell* Editor::getTerrainCell(int column, int row) {
    return currentScene.terrainCell(column, row);
}

void Editor::paintTerrain(int column, int row, TerrainType type)
{
    TerrainCell* cell = getTerrainCell(column, row);

    if (!cell)
        return;

    TerrainCell next = *cell;

    next.type = type;

    if (type == TerrainType::Empty) {
        next.spriteName.clear();
    }
    else {
        next.spriteName = selectedType;
    }

    if (cell->type == next.type &&
        cell->spriteName == next.spriteName) {
        return;
    }

    currentAction.push_back({column, row,  *cell, next  });

    *cell = next;
}

void Editor::paintBrush(int column, int row, TerrainType type)
{
    int start = -(brushSize / 2);

    for (int y = 0; y < brushSize; ++y) {
        for (int x = 0; x < brushSize; ++x) {

            paintTerrain(
                column + start + x,
                row + start + y,
                type
            );
        }
    }
}


void Editor::floodFill(int column, int row, TerrainType type)
{
    TerrainCell* start = getTerrainCell(column, row);

    if (!start)
        return;

    TerrainType original = start->type;

    if (original == type &&
        start->spriteName == (type == TerrainType::Empty ? std::string{} : selectedType))
        return;

    const int cols = currentScene.grid.cols;
    const int rows = currentScene.grid.rows;
    const auto bounds = currentScene.terrainBounds();

    std::vector<bool> visited(cols * rows, false);

    std::queue<std::pair<int, int>> cells;

    cells.push({ column, row });

    while (!cells.empty()) {

        auto [x, y] = cells.front();
        cells.pop();

        if (x < bounds.left || y < bounds.bottom ||
            x > bounds.right || y > bounds.top) {
            continue;
        }

        int index = (y - bounds.bottom) * cols + x - bounds.left;

        if (visited[index])continue;

        visited[index] = true;

        TerrainCell* cell = getTerrainCell(x, y);

        if (!cell || cell->type != original)  continue;

        paintTerrain(x, y, type);

        cells.push({ x + 1, y });
        cells.push({ x - 1, y });
        cells.push({ x, y + 1 });
        cells.push({ x, y - 1 });
    }
}

void Editor::beginTerrainAction()
{
    currentAction.clear();
}

void Editor::endTerrainAction()
{
    paintingStroke = false;
    strokeButton = -1;
    if (currentAction.empty())
        return;

    undoStack.push_back(std::move(currentAction));
    currentAction.clear();
    redoStack.clear();
}


void Editor::undoTerrain()
{
    endTerrainAction();
    if (undoStack.empty())
        return;

    TerrainAction action = std::move(undoStack.back());
    undoStack.pop_back();

    for (auto it = action.rbegin();
        it != action.rend(); ++it) {

        TerrainCell* cell =
            getTerrainCell(it->column, it->row);

        if (cell)
            *cell = it->before;
    }

    redoStack.push_back(std::move(action));
}

void Editor::redoTerrain()
{
    endTerrainAction();
    if (redoStack.empty())
        return;

    TerrainAction action = std::move(redoStack.back());
    redoStack.pop_back();

    for (const auto& change : action) {

        TerrainCell* cell =
            getTerrainCell(change.column, change.row);

        if (cell)
            *cell = change.after;
    }

    undoStack.push_back(std::move(action));
}
