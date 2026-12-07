#include "editor.h"
#include <backends/imgui_impl_glfw.h>
#include <fstream>
#include <nlohmann/json.hpp>
using json = nlohmann::json;

Editor::Editor(Window& window, SpriteRenderer& renderer,
    const std::vector<std::string>& textureNames)
    : m_window(window), drawing(m_state, renderer, painting, selection)
{
    m_state.assetList = textureNames;
    // Forward UI events and handle editor input only while this mode is active.
    glfwSetWindowUserPointer(m_window.getHandle(), this);


    m_state.m_camera.setPosition(m_state.cameraX, m_state.cameraY);
    m_state.m_camera.setZoom(m_state.zoom);
    m_state.m_camera.setVirtualSize(m_state.gameViewWidth, m_state.gameViewHeight); // Initialize camera virtual size

    // ===== Load shaders =====
    m_state.m_gridShader = Shader(AssetManager::EnginePath("Editor/src/shaders/grid.vert"), AssetManager::EnginePath("Editor/src/shaders/grid.frag"));

    // Initialize grid buffers AFTER shaders are loaded (needs shader IDs for uniform locations)
    drawing.initGridBuffers();

    scene.newScene("Untitled");

    assets.initialise();

    // ===== Setup input callbacks =====
    setupCallbacks();
    std::ifstream settings("project.json");
    if (settings) {
        try {
            json config;
            settings >> config;
            m_state.mainScenePath = AssetManager::ProjectRelativePath(config.value("mainScene", std::string{}));
        } catch (const json::exception&) {
            m_state.playMessage = "Could not read project.json; select a main scene again.";
        }
    }
}


Editor::~Editor() {
    auto* handle = m_window.getHandle();
    glfwSetScrollCallback(handle, ImGui_ImplGlfw_ScrollCallback);
    glfwSetMouseButtonCallback(handle, ImGui_ImplGlfw_MouseButtonCallback);
    glfwSetCursorPosCallback(handle, ImGui_ImplGlfw_CursorPosCallback);
    glfwSetWindowUserPointer(handle, nullptr);
    glDeleteFramebuffers(1, &m_state.sceneFramebuffer);
    glDeleteTextures(1, &m_state.sceneTexture);
    glDeleteBuffers(1, &m_state.gridVBO);
    glDeleteBuffers(1, &m_state.boxVBO);
    glDeleteVertexArrays(1, &m_state.gridVAO);
    glDeleteVertexArrays(1, &m_state.boxVAO);
}

bool Editor::update() {
    glfwGetWindowSize(m_window.getHandle(), &m_state.windowWidth, &m_state.windowHeight);
    if (m_state.windowWidth <= 0 || m_state.windowHeight <= 0) return false;
    const bool requestPlay = renderMainMenuBar();
    renderImGuiPanel();
    renderScenePanel();
    processViewportInput();
    painting.handleEntityPlacement();
    history.handleEditorShortcuts(selection);
    return requestPlay;
}

void Editor::render() {
    drawing.render();
}

void Editor::setActive(bool active) {
    history.commitObjectHistoryAction();
    history.commitTerrainHistoryAction();
    m_state.draggingSelection = false;
    m_state.inputActive = active;
    m_state.isPanning = false;
    m_state.draggingRectangle = false;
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
    if (!m_state.inputActive || !m_state.sceneVisible) { m_state.isPanning = false; return; }
    const ImGuiIO& io = ImGui::GetIO();
    if (m_state.sceneHovered && io.MouseWheel != 0.0f) {
        m_state.zoom = std::clamp(m_state.zoom * std::pow(1.1f, -io.MouseWheel), 0.1f, 100.0f);
        m_state.m_camera.setZoom(m_state.zoom);
    }
    if (m_state.sceneHovered && ImGui::IsMouseClicked(ImGuiMouseButton_Middle))
        m_state.isPanning = true;
    if (!ImGui::IsMouseDown(ImGuiMouseButton_Middle)) m_state.isPanning = false;
    if (m_state.isPanning) {
        const float unitsPerPixel = m_state.m_camera.getVirtualHeight() / (m_state.zoom * m_state.sceneSize.y);
        m_state.cameraX -= io.MouseDelta.x * unitsPerPixel;
        m_state.cameraY += io.MouseDelta.y * unitsPerPixel;
        m_state.m_camera.setPosition(m_state.cameraX, m_state.cameraY);
    }
}

void Editor::setupCallbacks() {
    auto* handle = m_window.getHandle();

    glfwSetScrollCallback(handle, staticScrollCallback);
    glfwSetMouseButtonCallback(handle, staticMouseButtonCallback);
    glfwSetCursorPosCallback(handle, staticCursorPosCallback);
}
