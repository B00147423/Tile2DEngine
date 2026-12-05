#pragma once
enum class AppMode {
    Editor,
    Game
};

class Application {
public:
    void run();

private:
    AppMode mode = AppMode::Editor;
};