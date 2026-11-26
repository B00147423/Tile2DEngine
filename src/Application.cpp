#include "Application.h"
#include "window.h"
#include "SpriteRenderer.h"
#include "editor/Editor.h"
#include "game/Game.h"
#include <algorithm>

namespace {
// These guards are destroyed before Window, while OpenGL is still available.
struct AssetLifetime {
    AssetLifetime() { AssetManager::Init(); }
    ~AssetLifetime() { AssetManager::Shutdown(); }
};
struct UiLifetime {
    explicit UiLifetime(GLFWwindow* window) {
        IMGUI_CHECKVERSION();
        ImGui::CreateContext();
        ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_DockingEnable;
        ImGui::GetIO().ConfigWindowsMoveFromTitleBarOnly = true;
        ImGui::StyleColorsDark();
        ImGui_ImplGlfw_InitForOpenGL(window, true);
        ImGui_ImplOpenGL3_Init("#version 330");
    }
    ~UiLifetime() {
        ImGui_ImplOpenGL3_Shutdown();
        ImGui_ImplGlfw_Shutdown();
        ImGui::DestroyContext();
    }
};
}

void Application::run() {
    Window window(1280, 720, "Tile2D");
    AssetLifetime assetLifetime;
    std::string assetMessage;
    const auto textureNames = AssetManager::LoadProjectAssets(assetMessage);
    UiLifetime uiLifetime(window.getHandle());
    SpriteRenderer renderer;
    Editor editor(window, renderer, textureNames);
    editor.assets.message = assetMessage;
    Game game(renderer);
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
            if (ImGui::BeginMainMenuBar()) {
                requestStop = ImGui::MenuItem("Stop (Esc)");
                ImGui::Text("Playing: %s", game.sceneName().c_str());
                ImGui::EndMainMenuBar();
            }
            requestStop |= ImGui::IsKeyPressed(ImGuiKey_Escape, false);
            game.update(deltaSeconds);
            const int menuHeight = static_cast<int>(
                ImGui::GetFrameHeight() * height / logicalHeight);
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
