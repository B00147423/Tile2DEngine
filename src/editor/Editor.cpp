#include "Editor.h"

Editor::Editor(Window& window, SpriteRenderer& renderer,
    const std::vector<std::string>& textureNames)
    : m_window(window), m_renderer(renderer), assetList(textureNames)
{
    // Forward UI events and handle editor input only while this mode is active.
    glfwSetWindowUserPointer(m_window.getHandle(), this);


    m_camera.setPosition(cameraX, cameraY);
    m_camera.setZoom(zoom);
    m_camera.setVirtualSize(gameViewWidth, gameViewHeight); // Initialize camera virtual size

    // ===== Load shaders =====
    m_gridShader = Shader("src/shaders/grid.vert", "src/shaders/grid.frag");

    // Initialize grid buffers AFTER shaders are loaded (needs shader IDs for uniform locations)
    initGridBuffers();

    newScene("Untitled");

    assets.initialise();

    // ===== Setup input callbacks =====
    setupCallbacks();
    std::ifstream settings("project.json");
    if (settings) {
        try {
            json config;
            settings >> config;
            mainScenePath = config.value("mainScene", std::string{});
        } catch (const json::exception&) {
            playMessage = "Could not read project.json; select a main scene again.";
        }
    }
}


Editor::~Editor() {
    auto* handle = m_window.getHandle();
    glfwSetScrollCallback(handle, ImGui_ImplGlfw_ScrollCallback);
    glfwSetMouseButtonCallback(handle, ImGui_ImplGlfw_MouseButtonCallback);
    glfwSetCursorPosCallback(handle, ImGui_ImplGlfw_CursorPosCallback);
    glfwSetWindowUserPointer(handle, nullptr);
    glDeleteFramebuffers(1, &sceneFramebuffer);
    glDeleteTextures(1, &sceneTexture);
    glDeleteBuffers(1, &gridVBO);
    glDeleteBuffers(1, &boxVBO);
    glDeleteVertexArrays(1, &gridVAO);
    glDeleteVertexArrays(1, &boxVAO);
}

void Editor::initGridBuffers() {
    if (gridBuffersInitialized) return;

    // Create VAO/VBO for grid
    glGenVertexArrays(1, &gridVAO);
    glGenBuffers(1, &gridVBO);

    glBindVertexArray(gridVAO);
    glBindBuffer(GL_ARRAY_BUFFER, gridVBO);
    // Set up vertex attributes (position: 2 floats)
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    glBindVertexArray(0); // Unbind

    // Create VAO/VBO for box
    glGenVertexArrays(1, &boxVAO);
    glGenBuffers(1, &boxVBO);

    glBindVertexArray(boxVAO);
    glBindBuffer(GL_ARRAY_BUFFER, boxVBO);
    // Set up vertex attributes (position: 2 floats)
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    glBindVertexArray(0); // Unbind

    // Cache uniform locations (must be called AFTER shaders are loaded!)
    uProjectionLoc = glGetUniformLocation(m_gridShader.id, "uProjection");
    uGridColorLoc = glGetUniformLocation(m_gridShader.id, "uColor");

    gridBuffersInitialized = true;
}

bool Editor::update() {
    glfwGetWindowSize(m_window.getHandle(), &windowWidth, &windowHeight);
    if (windowWidth <= 0 || windowHeight <= 0) return false;
    bool requestPlay = false;
    // Keep these controls visible even when the asset panel is tall.
    if (ImGui::BeginMainMenuBar()) {
        if (ImGui::BeginMenu("File")) {
            if (ImGui::MenuItem("New Scene")) newScene("Untitled");
            if (ImGui::MenuItem("Save Scene", nullptr, false,
                !currentScene.path.empty())) saveScene(currentScene.path);
            if (ImGui::MenuItem("Exit"))
                glfwSetWindowShouldClose(m_window.getHandle(), true);
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("Layout")) {
            if (ImGui::MenuItem("Reset layout")) resetLayout = true;
            ImGui::EndMenu();
        }
        if (ImGui::MenuItem("Set as Main Scene", nullptr, false,
            !currentScene.path.empty())) setMainScene();
        requestPlay = ImGui::MenuItem("Play", nullptr, false,
            !mainScenePath.empty());
        ImGui::Text("Main: %s", mainScenePath.empty() ? "Not selected" :
            fs::path(mainScenePath).filename().string().c_str());
        if (!playMessage.empty()) ImGui::Text("%s", playMessage.c_str());
        ImGui::EndMainMenuBar();
    }
    renderImGuiPanel();
    renderScenePanel();
    processViewportInput();
    handleEntityPlacement();
    handleEditorShortcuts();
    return requestPlay;
}

void Editor::render() {
    if (!sceneVisible || !sceneFramebuffer) return;
    glBindFramebuffer(GL_FRAMEBUFFER, sceneFramebuffer);
    glViewport(0, 0, scenePixelWidth, scenePixelHeight);
    glDisable(GL_SCISSOR_TEST);
    glClearColor(0.1f, 0.1f, 0.1f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    drawInfiniteGrid();
    drawEntities();
    drawPlacementPreview();
    drawSelectionHighlight();
    drawSelectionBox();
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void Editor::setActive(bool active) {
    commitObjectHistoryAction();
    commitTerrainHistoryAction();
    draggingSelection = false;
    inputActive = active;
    isPanning = false;
    draggingRectangle = false;
}

void Editor::staticScrollCallback(GLFWwindow* window, double xoffset, double yoffset) {
    ImGui_ImplGlfw_ScrollCallback(window, xoffset, yoffset);

}

void Editor::staticMouseButtonCallback(GLFWwindow* window, int button, int action, int mods) {
    ImGui_ImplGlfw_MouseButtonCallback(window, button, action, mods);

}

void Editor::staticCursorPosCallback(GLFWwindow* window, double xpos, double ypos) {
    ImGui_ImplGlfw_CursorPosCallback(window, xpos, ypos);

}

void Editor::processViewportInput() {
    if (!inputActive || !sceneVisible) { isPanning = false; return; }
    const ImGuiIO& io = ImGui::GetIO();
    if (sceneHovered && io.MouseWheel != 0.0f) {
        zoom = std::clamp(zoom * std::pow(1.1f, -io.MouseWheel), 0.1f, 100.0f);
        m_camera.setZoom(zoom);
    }
    if (sceneHovered && ImGui::IsMouseClicked(ImGuiMouseButton_Middle))
        isPanning = true;
    if (!ImGui::IsMouseDown(ImGuiMouseButton_Middle)) isPanning = false;
    if (isPanning) {
        const float unitsPerPixel = m_camera.getVirtualHeight() / (zoom * sceneSize.y);
        cameraX -= io.MouseDelta.x * unitsPerPixel;
        cameraY += io.MouseDelta.y * unitsPerPixel;
        m_camera.setPosition(cameraX, cameraY);
    }
}

void Editor::setupCallbacks() {
    auto* handle = m_window.getHandle();

    glfwSetScrollCallback(handle, staticScrollCallback);
    glfwSetMouseButtonCallback(handle, staticMouseButtonCallback);
    glfwSetCursorPosCallback(handle, staticCursorPosCallback);
}
