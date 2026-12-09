#pragma once

#include "camera/camera.h"
#include "scene/scene.h"
#include "editor_history.h"
#include "editor_tools.h"
#include "renderer/shader.h"
#include "autotile.h"
#include <imgui.h>
#include <string>
#include <unordered_map>
#include <vector>

// Shared scene, viewport and gesture state. Editor owns one instance;
// the editor components and UI refer to that same instance.
struct EditorState {
    // Camera
    Camera m_camera;
    // Window and rendering
    Shader m_gridShader;

    //Accessed by ImGui via member functions
    int windowWidth = 1280;
    int windowHeight = 720;
    float cameraX = 0.0f;
    float cameraY = 0.0f;
    float zoom = 1.0f;
    float cellWidth = 16.0f;
    float cellHeight = 16.0f;

	// Placement settings 
    int placementLayer = 0;

    bool placeObjectAtBase = true;
    struct PlacementTransform {
        int rotation = 0;
        bool flipX = false;
        bool flipY = false;
    };

    // Remember each palette sprite (including direct atlas regions) independently.
    // Autotile names have a separate namespace from ordinary sprite names.
    std::unordered_map<std::string, PlacementTransform> placementTransforms;

    PlacementTransform& placementTransform() { 
        const std::string key = autotileEnabled
            ? "autotile:" + selectedAutotile
            : "sprite:" + selectedType;
        return placementTransforms[key];
    }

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
    std::vector<std::string> assetList;
    std::string selectedType = "";
    std::string selectedAutotile;

    // Input state
    bool isPanning = false;
    double lastMouseX = 0.0;
    double lastMouseY = 0.0;

	//autotile
    Autotile autotile;
    bool autotileEnabled = false;


    bool showColliders = true;
};
