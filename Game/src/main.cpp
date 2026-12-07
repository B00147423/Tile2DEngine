#include "game.h"
#include "assets/asset_manager.h"
#include "renderer/sprite_renderer.h"
#include "window/window.h"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>

int main(int argc, char** argv) {
    try {
        Window window(1280, 720, "Tile2D Game");
        // Handle the press event even when a short key tap ends between rendered frames.
        glfwSetKeyCallback(window.getHandle(), [](GLFWwindow* handle, int key, int, int action, int) {
            if (key == GLFW_KEY_ESCAPE && action == GLFW_PRESS)
                glfwSetWindowShouldClose(handle, true);
        });
        AssetManager::Init(argc > 1 ? argv[1] : ".");
        // Release textures before the window destroys the OpenGL context.
        struct AssetLifetime {
            ~AssetLifetime() { AssetManager::Shutdown(); }
        } assets;
        std::string message;
        AssetManager::LoadProjectAssets(message);
        if (!message.empty()) std::cerr << message << '\n';

        std::ifstream settings("project.json");
        nlohmann::json config;
        settings >> config;
        SpriteRenderer renderer;
        Game game(renderer);
        if (!game.loadMainScene(config.value("mainScene", std::string{}), message)) {
            std::cerr << message << '\n';
            return 1;
        }

        double lastTime = glfwGetTime();
        while (!window.shouldClose()) {
            window.pollEvents();
            const double now = glfwGetTime();
            const float deltaSeconds = static_cast<float>(std::min(now - lastTime, 0.1));
            lastTime = now;
            int width, height;
            glfwGetFramebufferSize(window.getHandle(), &width, &height);
            if (width <= 0 || height <= 0) {
                glfwWaitEventsTimeout(0.05);
                continue;
            }
            glViewport(0, 0, width, height);
            glClearColor(0.1f, 0.1f, 0.1f, 1.0f);
            glClear(GL_COLOR_BUFFER_BIT);
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            game.update(deltaSeconds);
            game.render(width, height);
            window.swapBuffers();
        }
        game.stop();
    } catch (const std::exception& error) {
        std::cerr << "Could not start game: " << error.what() << '\n';
        return 1;
    }
    return 0;
}
