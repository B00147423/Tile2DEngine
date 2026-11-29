#include "../Editor.h"
#include "../AssetManager.h"
#include <imgui_internal.h>

// Docking layout affects only panels; all world coordinates belong to the scene viewport.
void Editor::renderImGuiPanel() {
    const ImGuiID dockspace = ImGui::GetID("LevelWorkspace");
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    if (resetLayout || !ImGui::DockBuilderGetNode(dockspace)) {
        ImGui::DockBuilderRemoveNode(dockspace);
        ImGui::DockBuilderAddNode(dockspace, ImGuiDockNodeFlags_DockSpace);
        ImGui::DockBuilderSetNodeSize(dockspace, viewport->WorkSize);
        ImGuiID main = dockspace, side;
        ImGui::DockBuilderSplitNode(main, ImGuiDir_Left, 0.34f, &side, &main);
        ImGuiID tools, sprites;
        ImGui::DockBuilderSplitNode(side, ImGuiDir_Up, 0.36f, &tools, &sprites);
        ImGui::DockBuilderDockWindow("Editor", tools);
        ImGui::DockBuilderDockWindow("Sprite sheet", sprites);
        ImGui::DockBuilderDockWindow("Saved sprites", sprites);
        ImGui::DockBuilderDockWindow("World", main);
        ImGui::DockBuilderFinish(dockspace);
        resetLayout = false;
    }
    ImGui::DockSpaceOverViewport(dockspace, viewport);
    if (ImGui::Begin("Editor")) {
    ImGui::Text("Topher Editor");
    ImGui::Separator();

    // Scene title
    std::string title = "Scene: " + (currentScene.path.empty() ? "(Unsaved)" : currentScene.name);
    ImGui::Text("%s", title.c_str());
    ImGui::Separator();

    // New Scene button
    if (ImGui::Button("New Scene")) {
        newScene("Untitled");
        currentScene.path.clear();
        std::cout << "Created new scene: Untitled\n";
    }
    ImGui::Separator();

    // Modular UI blocks
    if (ImGui::CollapsingHeader("World settings")) {
        grid.render();
        camera.render();
    }
    syncTerrainSize();
    ImGui::TextUnformatted("Editor mode");
    int selectedMode = static_cast<int>(editorMode);
    ImGui::RadioButton("Paint", &selectedMode, static_cast<int>(EditorMode::Paint));
    ImGui::SameLine();
    ImGui::RadioButton("Select", &selectedMode, static_cast<int>(EditorMode::Select));
    if (selectedMode != static_cast<int>(editorMode)) {
        commitObjectHistoryAction();
        commitTerrainHistoryAction();
        draggingSelection = false;
        draggingRectangle = false;
        editorMode = static_cast<EditorMode>(selectedMode);
    }
    layers.render();
    ImGui::BeginDisabled(editorMode != EditorMode::Paint);
    ImGui::Checkbox("Place objects by bottom centre", &placeObjectAtBase);
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Place the object's base in the hovered tile.\nTurn off to use its saved sprite pivot. Terrain is unchanged.");


    ImGui::Separator();
    ImGui::Text("Terrain Tools");

    const char* toolNames[] = {
        "Brush",
        "Rectangle",
        "Bucket"
    };

    int selectedTool = static_cast<int>(paintTool);

    if (ImGui::Combo("Paint Tool", &selectedTool, toolNames, 3)) {
        commitObjectHistoryAction();
        commitTerrainHistoryAction();
        paintTool = static_cast<PaintTool>(selectedTool);
        draggingRectangle = false;
    }

    if (paintTool == PaintTool::Brush) {
        ImGui::SliderInt("Brush Size", &brushSize, 1, 9);
    }

    ImGui::EndDisabled();

    if (ImGui::Button("Undo")) {
        undoLastAction();
    }

    ImGui::SameLine();

    if (ImGui::Button("Redo")) {
        redoLastAction();
    }
    // Save/Open dialogs
    openSceneDialog();
    saveSceneDialog();

    }
    ImGui::End();
    if (ImGui::Begin("Sprite sheet")) assets.renderEditorWindow();
    ImGui::End();
    if (ImGui::Begin("Saved sprites")) assets.render();
    ImGui::End();
}

void Editor::renderScenePanel() {
    sceneVisible = false;
    sceneHovered = false;
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    if (ImGui::Begin("World", nullptr,
        ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse)) {
        sceneOrigin = ImGui::GetCursorScreenPos();
        const ImVec2 available = ImGui::GetContentRegionAvail();
        sceneSize = ImVec2(std::floor(available.x), std::floor(available.y));
        if (sceneSize.x >= 1 && sceneSize.y >= 1) {
            const ImVec2 scale = ImGui::GetIO().DisplayFramebufferScale;
            const int width = std::max(1, static_cast<int>(sceneSize.x * scale.x));
            const int height = std::max(1, static_cast<int>(sceneSize.y * scale.y));
            if (!sceneFramebuffer) {
                glGenFramebuffers(1, &sceneFramebuffer);
                glGenTextures(1, &sceneTexture);
                glBindTexture(GL_TEXTURE_2D, sceneTexture);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            }
            if (width != scenePixelWidth || height != scenePixelHeight) {
                glBindTexture(GL_TEXTURE_2D, sceneTexture);
                glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0,
                    GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
                scenePixelWidth = width;
                scenePixelHeight = height;
            }
            glBindFramebuffer(GL_FRAMEBUFFER, sceneFramebuffer);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
                GL_TEXTURE_2D, sceneTexture, 0);
            sceneVisible = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            if (sceneVisible) {
                ImGui::Image((ImTextureID)(intptr_t)sceneTexture, sceneSize,
                    ImVec2(0, 1), ImVec2(1, 0));
                sceneHovered = ImGui::IsItemHovered();
            } else {
                ImGui::TextUnformatted("Could not create the world viewport.");
            }
        }
    }
    ImGui::End();
    ImGui::PopStyleVar();
}

/**
 * Save scene dialog: Shows ImGui UI for saving scenes.
 * If currentScene.path is set, "Save" button saves immediately. Otherwise, shows
 * an input field for scene name and saves as "./src/maps/[name].map". Handles
 * both quick save and "Save As" scenarios. Updates currentScene.path after saving.
 */
void Editor::saveSceneDialog() {
    static bool showSaveAs = false;
    static char input[128] = "";

    if (ImGui::Button("Save")) {
        if (!currentScene.path.empty()) {
            saveScene(currentScene.path);
            std::cout << "Saved scene: " << currentScene.path << "\n";
        }
        else {
            showSaveAs = true;
        }
    }

    if (showSaveAs) {
        ImGui::Separator();
        ImGui::InputText("Scene name", input, IM_ARRAYSIZE(input));
        if (ImGui::Button("Save###SaveAsButton")) {
            /*std::string path = "./src/maps/" + std::string(input) + ".json";*/
            std::string path = "./src/maps/" + std::string(input) + ".map";
            saveScene(path);
            showSaveAs = currentScene.path.empty();
            std::cout << "Saved new scene: " << currentScene.path << "\n";
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel")) showSaveAs = false;
    }
}

/**
 * Open scene dialog: Shows an ImGui modal window listing all available .map and .json files.
 * Scans the ./src/maps directory, displays each scene file as a clickable item.
 * When clicked, calls loadScene() with that file path and closes the dialog.
 * Triggered by "Open Scene" button or File menu.
 */
void Editor::openSceneDialog() {
    static bool openScene = false;
    if (ImGui::Button("Open Scene")) openScene = true;

    if (!openScene) return;

    ImGui::SetNextWindowSize(ImVec2(400, 450), ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("Open Scene", &openScene)) {
        ImGui::End();
        return;
    }

    ImGui::Text("Available scenes:");
    ImGui::Separator();

    std::string folder = "./src/maps";
    if (!fs::exists(folder)) {
        ImGui::TextUnformatted("No saved scenes yet.");
        ImGui::End();
        return;
    }

    // Scan folder dynamically every frame
    for (auto& entry : fs::directory_iterator(folder)) {
        if (entry.path().extension() != ".map")
            continue;

        std::string filename = entry.path().filename().string();
        ImGui::PushID(filename.c_str());

        ImGui::Text("%s", filename.c_str());
        ImGui::SameLine(250);

        if (ImGui::Button("Open")) {
            std::string path = folder + "/" + filename;
            loadScene(path);
            openScene = false;
        }

        ImGui::SameLine(320);
        if (ImGui::Button("Delete")) {
            std::string path = folder + "/" + filename;
            try {
                fs::remove(path);
                if (currentScene.path == path) currentScene.path.clear();
                std::cout << "Deleted scene: " << path << "\n";
            }
            catch (const fs::filesystem_error& e) {
                std::cerr << "Failed to delete scene: " << e.what() << "\n";
            }
        }

        ImGui::PopID();
    }

    ImGui::Separator();
    if (ImGui::Button("Close")) openScene = false;

    ImGui::End();
}
