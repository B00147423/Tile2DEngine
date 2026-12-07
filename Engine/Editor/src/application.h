#pragma once
#include <string>
enum class AppMode {
    Editor,
    Game
};

class Application {
public:
    void run(const std::string& projectDirectory);

private:
    AppMode mode = AppMode::Editor;
};