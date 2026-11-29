#pragma once

// Core
#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <unordered_map>
#include <filesystem>

// OpenGL + GLM
#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <glm/common.hpp>

// ImGui
#include <imgui.h>
#include <backends/imgui_impl_glfw.h>
#include <backends/imgui_impl_opengl3.h>

// JSON
#include <nlohmann/json.hpp>
using json = nlohmann::json;
namespace fs = std::filesystem;

// Engine Includes
#include "../Window.h"
#include "../Camera.h"

#include "../scene/Scene.h"
#include "../scene/SpriteGeometry.h"
#include "EditorHistory.h"
#include "EditorTools.h"
#include "Shader.h"
#include "SceneSerializer.h"
#include "AssetManager.h"
#include "./Editor_Imgui/GridModule.h"
#include "./Editor_Imgui/CameraModule.h"
#include "./Editor_Imgui/AssetModule.h"
#include "./Editor_Imgui/LayerModule.h"
#include "../SpriteRenderer.h"
#include <queue>
#include <utility>
class Editor {
public:

    GridModule grid{ cellWidth, cellHeight };
    CameraModule camera{gameViewWidth, gameViewHeight, cellWidth, cellHeight };
    AssetModule assets{ assetList, selectedType };
    LayerModule layers{ placementLayer };

    Editor(Window& window, SpriteRenderer& renderer,
        const std::vector<std::string>& textureNames);

    ~Editor();
    bool update();
    void render();
    void setActive(bool active);
    const std::string& getMainScenePath() const { return mainScenePath; }
    void setPlayMessage(const std::string& message) { playMessage = message; }
private:
    // Camera
    Camera m_camera;
    // Window and rendering
    Window& m_window;
    Shader m_gridShader;
    SpriteRenderer& m_renderer;

    //Accessed by ImGui via member functions
    int windowWidth = 1280;
    int windowHeight = 720;
    float cameraX = 0.0f;
    float cameraY = 0.0f;
    float zoom = 1.0f;
    float cellWidth = 16.0f;
    float cellHeight = 16.0f;
    int placementLayer = 0;
    bool placeObjectAtBase = true;
    float gameViewWidth = 2000.0f;
    float gameViewHeight = 720.0f;
    ImVec2 sceneOrigin{};
    ImVec2 sceneSize{};
    bool sceneHovered = false;
    bool sceneVisible = false;
    bool resetLayout = false;
    GLuint sceneFramebuffer = 0;
    GLuint sceneTexture = 0;
    int scenePixelWidth = 0;
    int scenePixelHeight = 0;
    void renderScenePanel();
    void processViewportInput();

    // Editor tools and history
    PaintTool paintTool = PaintTool::Brush;
    EditorMode editorMode = EditorMode::Paint;
    std::vector<int> selectedEntityIds;

    bool draggingSelection = false;
    glm::vec2 selectionStart{};
    glm::vec2 selectionEnd{};

    int brushSize = 1;
    std::vector<EditorAction> undoStack;
    std::vector<EditorAction> redoStack;
    TerrainAction currentAction;
    bool recordingObjects = false;
    std::vector<ObjectChange> pendingObjectChanges;
    std::unordered_map<int, size_t> pendingObjectIndices;
    bool paintingStroke = false;

    int strokeButton = -1;
    bool draggingRectangle = false;

    int rectangleStartColumn = 0;
    int rectangleStartRow = 0;

    int rectangleEndColumn = 0;
    int rectangleEndRow = 0;

    std::vector<float> gridVertices;
    // Grid rendering
    GLuint gridVAO = 0;
    GLuint gridVBO = 0;
    GLuint boxVAO = 0;
    GLuint boxVBO = 0;

    // Cached uniform locations
    GLint uProjectionLoc = -1;
    GLint uGridColorLoc = -1;

    // Flags
    bool gridBuffersInitialized = false;
    bool entitiesNeedSorting = true;
    // Scene state
    Scene currentScene;
    bool inputActive = true;
    std::string mainScenePath;
    std::string playMessage;
    void setMainScene();
    std::vector<std::string> assetList;
    std::string selectedType = "";

    // Input state
    bool isPanning = false;
    double lastMouseX = 0.0;
    double lastMouseY = 0.0;

    static void staticScrollCallback(GLFWwindow* window, double xoffset, double yoffset);
    static void staticMouseButtonCallback(GLFWwindow* window, int button, int action, int mods);
    static void staticCursorPosCallback(GLFWwindow* window, double xpos, double ypos);

    void setupCallbacks();
    void renderImGuiPanel();
    void initGridBuffers();
    void handleEntityPlacement();
    void sortEntitiesIfNeeded();
    int findObjectAtWorldPoint(const glm::vec2& point);
    bool isEntitySelected(int id) const;
    void eraseObjectsByIds(const std::vector<int>& ids);
    void handleSelection();
    void handleSelectionDrag();
    void handleRectangleTool(int column, int row, bool overScene,
        bool terrain, TerrainType type);
    void handleObjectTool(int column, int row, bool erase);
    void handleTerrainTool(int column, int row, bool erase, TerrainType type);

    glm::vec2 getMouseWorldPosition();

    void drawInfiniteGrid();
    void drawEntities();
    bool getPlacementCell(int& column, int& row);

    void drawPlacementPreview();
    void drawSelectionHighlight();
    void drawSelectionBox();
    void drawOutlineRectangle(const WorldBounds& bounds, const glm::vec3& colour);
    void placeTile(int column, int row);
    void newScene(const std::string& name);
    void saveScene(const std::string& path);
    void loadScene(const std::string& path);
    void openSceneDialog();
    void saveSceneDialog();
    void paintTerrain(int column, int row, TerrainType type);
    void paintBrush(int column, int row, TerrainType type);
    void floodFill(int column, int row, TerrainType type);

    bool syncTerrainSize();
    // Shared undo/redo history for terrain and object edits.
    void clearEditHistory();
    // Begin recording an edit; commit saves the completed edit as one undo step.
    void beginTerrainHistoryAction();
    void commitTerrainHistoryAction();
    void beginObjectHistoryAction();
    void commitObjectHistoryAction();
    void recordObjectBeforeChange(int id);
    void applyHistoryAction(const EditorAction& action, bool undo);

    void undoLastAction();
    void redoLastAction();
    TerrainCell* getTerrainCell(int column, int row);
    CellBounds getRectangleBounds() const;

    void deleteSelectedEntities();
    void handleEditorShortcuts();
};
