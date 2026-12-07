#include "application.h"
#include "window/window.h"
#include "renderer/sprite_renderer.h"
#include "editor.h"
#include "editor_ui/play_bar.h"
#include "scene/scene_player.h"
#include <algorithm>
#include <backends/imgui_impl_glfw.h>
#include <backends/imgui_impl_opengl3.h>

namespace {
// These guards are destroyed before Window, while OpenGL is still available.
struct AssetLifetime {
    explicit AssetLifetime(const std::string& projectDirectory) { AssetManager::Init(projectDirectory); }
    ~AssetLifetime() { AssetManager::Shutdown(); }
};
struct UiLifetime {
    explicit UiLifetime(GLFWwindow* window) {
        IMGUI_CHECKVERSION();
        ImGui::CreateContext();
        ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_DockingEnable;
        ImGui::GetIO().ConfigWindowsMoveFromTitleBarOnly = true;
        ImGui::StyleColorsDark();

        ImGuiIO& io = ImGui::GetIO();

        io.Fonts->AddFontFromFileTTF(
            "C:/Windows/Fonts/segoeui.ttf",
            17.0f
        );

        ImGui_ImplGlfw_InitForOpenGL(window, true);
        ImGui_ImplOpenGL3_Init("#version 330");


        ImGuiStyle& style = ImGui::GetStyle();

        // Spacing
        style.WindowPadding = ImVec2(12, 12);
        style.FramePadding = ImVec2(8, 6);
        style.ItemSpacing = ImVec2(8, 8);
        style.ItemInnerSpacing = ImVec2(6, 6);
        style.IndentSpacing = 20.0f;

        // Rounded corners
        style.WindowRounding = 4.0f;
        style.ChildRounding = 4.0f;
        style.FrameRounding = 4.0f;
        style.PopupRounding = 4.0f;
        style.ScrollbarRounding = 4.0f;
        style.GrabRounding = 4.0f;
        style.TabRounding = 4.0f;

        // Borders
        style.WindowBorderSize = 1.0f;
        style.ChildBorderSize = 1.0f;
        style.FrameBorderSize = 1.0f;
        style.PopupBorderSize = 1.0f;

        style.ScrollbarSize = 12.0f;
        style.GrabMinSize = 10.0f;

        // Colours
        ImVec4* colors = style.Colors;
        colors[ImGuiCol_Text] = ImVec4(0.94f, 0.94f, 0.94f, 1.0f);
        colors[ImGuiCol_TextDisabled] = ImVec4(0.55f, 0.55f, 0.55f, 1.0f);
        colors[ImGuiCol_WindowBg] = ImVec4(0.10f, 0.11f, 0.12f, 1.0f);
        colors[ImGuiCol_ChildBg] = ImVec4(0.12f, 0.13f, 0.14f, 1.0f);
        colors[ImGuiCol_PopupBg] = ImVec4(0.14f, 0.15f, 0.16f, 1.0f);
        colors[ImGuiCol_Border] = ImVec4(0.25f, 0.27f, 0.30f, 1.0f);
        colors[ImGuiCol_FrameBg] = ImVec4(0.16f, 0.17f, 0.19f, 1.0f);
        colors[ImGuiCol_FrameBgHovered] = ImVec4(0.23f, 0.25f, 0.27f, 1.0f);
        colors[ImGuiCol_FrameBgActive] = ImVec4(0.28f, 0.30f, 0.32f, 1.0f);
        colors[ImGuiCol_Button] = ImVec4(0.20f, 0.22f, 0.24f, 1.0f);
        colors[ImGuiCol_ButtonHovered] = ImVec4(0.30f, 0.35f, 0.31f, 1.0f);
        colors[ImGuiCol_ButtonActive] = ImVec4(0.35f, 0.48f, 0.37f, 1.0f);
        colors[ImGuiCol_Header] = ImVec4(0.20f, 0.22f, 0.24f, 1.0f);
        colors[ImGuiCol_HeaderHovered] =ImVec4(0.30f, 0.35f, 0.31f, 1.0f);
        colors[ImGuiCol_HeaderActive] = ImVec4(0.35f, 0.48f, 0.37f, 1.0f);
        colors[ImGuiCol_CheckMark] = ImVec4(0.55f, 0.75f, 0.57f, 1.0f);
        colors[ImGuiCol_SliderGrab] = ImVec4(0.45f, 0.60f, 0.47f, 1.0f);
        colors[ImGuiCol_SliderGrabActive] =ImVec4(0.55f, 0.75f, 0.57f, 1.0f);
        colors[ImGuiCol_TitleBg] =ImVec4(0.12f, 0.13f, 0.14f, 1.0f);
        colors[ImGuiCol_TitleBgActive] = ImVec4(0.18f, 0.20f, 0.22f, 1.0f);
        colors[ImGuiCol_Tab] = ImVec4(0.15f, 0.16f, 0.18f, 1.0f);
        colors[ImGuiCol_TabHovered] = ImVec4(0.30f, 0.35f, 0.31f, 1.0f);
        colors[ImGuiCol_TabActive] = ImVec4(0.25f, 0.29f, 0.26f, 1.0f);
        colors[ImGuiCol_DockingPreview] = ImVec4(0.45f, 0.60f, 0.47f, 0.7f);

    }
    ~UiLifetime() {
        ImGui_ImplOpenGL3_Shutdown();
        ImGui_ImplGlfw_Shutdown();
        ImGui::DestroyContext();
    }
};
}

void Application::run(const std::string& projectDirectory) {
    Window window(1280, 720, "Tile2D");
    AssetLifetime assetLifetime(projectDirectory);
    std::string assetMessage;
    const auto textureNames = AssetManager::LoadProjectAssets(assetMessage);
    UiLifetime uiLifetime(window.getHandle());
    SpriteRenderer renderer;
    Editor editor(window, renderer, textureNames);
    editor.assets.message = assetMessage;
    ScenePlayer game(renderer);
    mode = AppMode::Editor;
    double lastTime = glfwGetTime();

    while (!window.shouldClose()) {
        window.pollEvents();
        const double now = glfwGetTime();
        const float deltaSeconds = static_cast<float>(std::min(now - lastTime, 0.1));
        lastTime = now;

        int width, height, logicalWidth, logicalHeight;
        glfwGetFramebufferSize(window.getHandle(), &width, &height);
        glfwGetWindowSize(window.getHandle(), &logicalWidth, &logicalHeight);
        if (width <= 0 || height <= 0 || logicalWidth <= 0 || logicalHeight <= 0) {
            glfwWaitEventsTimeout(0.05);
            continue;
        }

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();
        glDisable(GL_SCISSOR_TEST);
        glViewport(0, 0, width, height);
        glClearColor(0.1f, 0.1f, 0.1f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

        bool requestPlay = false;
        bool requestStop = false;
        if (mode == AppMode::Editor) {
            requestPlay = editor.update();
            editor.render();
        } else {
            const auto playBar = EditorUi::renderPlayBar(game.sceneName());
            requestStop = playBar.stopRequested;
            game.update(deltaSeconds);
            const int menuHeight = static_cast<int>(
                playBar.height * height / logicalHeight);
            game.render(width, std::max(1, height - menuHeight));
        }

        glViewport(0, 0, width, height);
        ImGui::Render();
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        window.swapBuffers();

        // Change modes between frames; a failed load leaves the editor active.
        if (requestPlay) {
            std::string error;
            if (game.loadMainScene(editor.getMainScenePath(), error)) {
                editor.setActive(false);
                editor.setPlayMessage("");
                mode = AppMode::Game;
            } else {
                editor.setPlayMessage(error);
            }
        }
        if (requestStop) {
            game.stop();
            editor.setActive(true);
            mode = AppMode::Editor;
        }
    }
}
