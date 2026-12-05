#pragma once

#include <string>

struct EditorState;
class EditorHistory;

class EditorScene {
public:
    explicit EditorScene(EditorState& state, EditorHistory& history)
        : m_state(state), history(history) {}

    void newScene(const std::string& name);
    void saveScene(const std::string& path);
    void setMainScene();
    void loadScene(const std::string& path);
    bool syncTerrainSize();

private:
    EditorState& m_state;
    EditorHistory& history;
};
