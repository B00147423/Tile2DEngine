#include "editor.h"
#include "assets/asset_manager.h"
#include <imgui_internal.h>
#include <filesystem>
#include <iostream>
namespace fs = std::filesystem;

static void renderEntityPhysics(EditorState& state, EditorHistory& history)
{
    if (state.editorMode != EditorMode::Select) return;
    if (state.selectedEntityIds.size() != 1) return;

    const int id = state.selectedEntityIds.front();

    auto found = std::find_if(state.currentScene.entities.begin(), state.currentScene.entities.end(),
        [id](const Entity& entity) { return entity.id == id; });

    if (found == state.currentScene.entities.end()) return;

    Entity& entity = *found;

    const SpriteDefinition* sprite = AssetManager::ResolveSprite(entity.type);

    if (!sprite || !AssetManager::IsSpriteValid(*sprite)) return;
    if (!ImGui::CollapsingHeader("Object physics")) return;

    ImGui::PushID(entity.id);

    auto nextOverride = entity.physicsOverride;

    bool useOverride = nextOverride.has_value();

    if (ImGui::Checkbox("Override asset physics", &useOverride))
    {
        if (useOverride)
        {
            const auto* inherited = AssetManager::ResolvePhysics(entity);

            nextOverride = inherited ? *inherited : Physics::PhysicsComponent{};
        }
        else
        {
            nextOverride.reset();
        }
    }

    if (nextOverride.has_value())
    {
        auto& p = *nextOverride;

        if (ImGui::Checkbox("Enable physics", &p.enabled))
        {
            if (p.enabled && (p.size.x <= 0.0f || p.size.y <= 0.0f))
            {
                p.size = { sprite->width / sprite->pixelsPerWorldUnit, sprite->height / sprite->pixelsPerWorldUnit };
            }

            if (p.enabled && p.radius <= 0.0f)
                p.radius = std::min(p.size.x, p.size.y) * 0.5f;
        }

        if (p.enabled)
        {
            const char* bodyTypes[] = { "Static", "Kinematic", "Dynamic" };
            int bodyType = static_cast<int>(p.body.type);

            if (ImGui::Combo("Body type", &bodyType, bodyTypes, 3))
                p.body.type = static_cast<b2BodyType>(bodyType);

            const char* colliderTypes[] = { "Box", "Circle" };
            int colliderType = static_cast<int>(p.colliderType);

            if (ImGui::Combo("Collider type", &colliderType, colliderTypes, 2))
                p.colliderType = static_cast<Physics::ColliderType>(colliderType);

            if (p.colliderType == Physics::ColliderType::Box)
                ImGui::DragFloat2("Size", &p.size.x, 0.1f, 0.1f, 10000.0f);
            else
                ImGui::DragFloat("Radius", &p.radius, 0.1f, 0.1f, 10000.0f);

            ImGui::DragFloat2("Offset", &p.collider.offset.x, 0.1f);
            ImGui::DragFloat("Density", &p.collider.density, 0.01f, 0.0f, 100.0f);
            ImGui::DragFloat("Friction", &p.collider.friction, 0.01f, 0.0f, 1.0f);
            ImGui::DragFloat("Restitution", &p.collider.restitution, 0.01f, 0.0f, 1.0f);

            ImGui::DragFloat("Linear damping", &p.body.linearDamping, 0.01f, 0.0f, 100.0f);
            ImGui::DragFloat("Angular damping", &p.body.angularDamping, 0.01f, 0.0f, 100.0f);
            ImGui::DragFloat("Gravity scale", &p.body.gravityScale, 0.01f);

            ImGui::Checkbox("Fixed rotation", &p.body.fixedRotation);
            ImGui::Checkbox("Is sensor", &p.collider.isSensor);
        }
    }
    else
    {
        ImGui::TextUnformatted("Inheriting asset physics.");
    }

    if (entity.physicsOverride != nextOverride)
    {
        history.beginObjectHistoryAction();
        history.recordObjectBeforeChange(entity.id);

        entity.physicsOverride = nextOverride;

        history.commitObjectHistoryAction();
    }

    ImGui::PopID();
}

bool Editor::renderMainMenuBar() {
    bool requestPlay = false;
    // Keep these controls visible even when the asset panel is tall.
    if (ImGui::BeginMainMenuBar()) {
        if (ImGui::BeginMenu("File")) {
            if (ImGui::MenuItem("New Scene")) scene.newScene("Untitled");
            if (ImGui::MenuItem("Save Scene", nullptr, false,
                !m_state.currentScene.path.empty())) scene.saveScene(m_state.currentScene.path);
            if (ImGui::MenuItem("Exit"))
                glfwSetWindowShouldClose(m_window.getHandle(), true);
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("Layout")) {
            if (ImGui::MenuItem("Reset layout")) m_state.resetLayout = true;
            ImGui::EndMenu();
        }
        if (ImGui::MenuItem("Set as Main Scene", nullptr, false,
            !m_state.currentScene.path.empty())) scene.setMainScene();
        requestPlay = ImGui::MenuItem("Play", nullptr, false,
            !m_state.mainScenePath.empty());
        ImGui::Text("Main: %s", m_state.mainScenePath.empty() ? "Not selected" :
            fs::path(m_state.mainScenePath).filename().string().c_str());
        if (!m_state.playMessage.empty()) ImGui::Text("%s", m_state.playMessage.c_str());
        ImGui::EndMainMenuBar();
    }
    return requestPlay;
}

// Docking layout affects only panels; all world coordinates belong to the scene viewport.
void Editor::renderImGuiPanel() {
    const ImGuiID dockspace = ImGui::GetID("LevelWorkspace");
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    if (m_state.resetLayout || !ImGui::DockBuilderGetNode(dockspace)) {
        ImGui::DockBuilderRemoveNode(dockspace);
        ImGui::DockBuilderAddNode(dockspace, ImGuiDockNodeFlags_DockSpace);
        ImGui::DockBuilderSetNodeSize(dockspace, viewport->WorkSize);
        ImGuiID main = dockspace, side;
        ImGui::DockBuilderSplitNode(main, ImGuiDir_Left, 0.34f, &side, &main);
        ImGuiID tools, sprites;
        ImGui::DockBuilderSplitNode(side, ImGuiDir_Up, 0.36f, &tools, &sprites);
        ImGui::DockBuilderDockWindow("Editor", tools);
        ImGui::DockBuilderDockWindow("Sprite sheet", sprites);
        // Saved sprites panel disabled. Uncomment this and its render block below to restore it.
        // ImGui::DockBuilderDockWindow("Saved sprites", sprites);
        ImGui::DockBuilderDockWindow("Autotile", sprites);
        ImGui::DockBuilderDockWindow("World", main);
        ImGui::DockBuilderFinish(dockspace);
        m_state.resetLayout = false;
    }
    ImGui::DockSpaceOverViewport(dockspace, viewport);
    if (ImGui::Begin("Editor")) {
    ImGui::Text("Topher Editor");
    ImGui::Separator();

    // Scene title
    std::string title = "Scene: " + (m_state.currentScene.path.empty() ? "(Unsaved)" : m_state.currentScene.name);
    ImGui::Text("%s", title.c_str());
    ImGui::Separator();

    // New Scene button
    if (ImGui::Button("New Scene")) {
        scene.newScene("Untitled");
        m_state.currentScene.path.clear();
        std::cout << "Created new scene: Untitled\n";
    }
    ImGui::Separator();

    // Modular UI blocks
    if (ImGui::CollapsingHeader("World settings")) {
        grid.render();
        camera.render();
    }
    scene.syncTerrainSize();
    ImGui::TextUnformatted("Editor mode");
    int selectedMode = static_cast<int>(m_state.editorMode);
    ImGui::RadioButton("Paint", &selectedMode, static_cast<int>(EditorMode::Paint));
    ImGui::SameLine();
    ImGui::RadioButton("Select", &selectedMode, static_cast<int>(EditorMode::Select));
    if (selectedMode != static_cast<int>(m_state.editorMode)) {
        history.commitObjectHistoryAction();
        history.commitTerrainHistoryAction();
        m_state.draggingSelection = false;
        m_state.draggingRectangle = false;
        m_state.editorMode = static_cast<EditorMode>(selectedMode);
    }

    ImGui::Checkbox("Show colliders", &m_state.showColliders);

    ImGui::BeginDisabled(
        m_state.paintingStroke || m_state.draggingRectangle
    );
    layers.render();

    ImGui::EndDisabled();

    ImGui::BeginDisabled(m_state.editorMode != EditorMode::Paint);
    ImGui::Checkbox("Place objects by bottom centre", &m_state.placeObjectAtBase);
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Place the object's base in the hovered tile.\nTurn off to use its saved sprite pivot. Terrain is unchanged.");


    ImGui::Separator();
    ImGui::Spacing();
    ImGui::SeparatorText("Terrain Tools");

    const char* toolNames[] = {
        "Brush",
        "Rectangle",
        "Bucket"
    };

    int selectedTool = static_cast<int>(m_state.paintTool);

    if (ImGui::Combo("Paint Tool", &selectedTool, toolNames, 3)) {
        history.commitObjectHistoryAction();
        history.commitTerrainHistoryAction();
        m_state.paintTool = static_cast<PaintTool>(selectedTool);
        m_state.draggingRectangle = false;
    }

    if (m_state.paintTool == PaintTool::Brush) {
        ImGui::SliderInt("Brush Size", &m_state.brushSize, 1, 9);
    }

    ImGui::EndDisabled();

    if (ImGui::Button("Undo")) {
        history.undoLastAction();
    }

    ImGui::SameLine();

    if (ImGui::Button("Redo")) {
        history.redoLastAction();
    }
    renderEntityPhysics(m_state, history);
    // Save/Open dialogs
    openSceneDialog();
    saveSceneDialog();

    }
    ImGui::End();
    if (ImGui::Begin("Sprite sheet")) assets.renderEditorWindow();
    ImGui::End();
    // Saved sprites panel disabled; its implementation and saved definitions are retained.
    // if (ImGui::Begin("Saved sprites")) assets.render();
    // ImGui::End();
    if (ImGui::Begin("Autotile")) assets.renderAutotilePanel();
    ImGui::End();
}

void Editor::renderScenePanel() {
    m_state.sceneVisible = false;
    m_state.sceneHovered = false;
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    if (ImGui::Begin("World", nullptr,
        ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse)) {
        m_state.sceneOrigin = ImGui::GetCursorScreenPos();
        const ImVec2 available = ImGui::GetContentRegionAvail();
        m_state.sceneSize = ImVec2(std::floor(available.x), std::floor(available.y));
        if (m_state.sceneSize.x >= 1 && m_state.sceneSize.y >= 1) {
            const ImVec2 scale = ImGui::GetIO().DisplayFramebufferScale;
            const int width = std::max(1, static_cast<int>(m_state.sceneSize.x * scale.x));
            const int height = std::max(1, static_cast<int>(m_state.sceneSize.y * scale.y));
            if (!m_state.sceneFramebuffer) {
                glGenFramebuffers(1, &m_state.sceneFramebuffer);
                glGenTextures(1, &m_state.sceneTexture);
                glBindTexture(GL_TEXTURE_2D, m_state.sceneTexture);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            }
            if (width != m_state.scenePixelWidth || height != m_state.scenePixelHeight) {
                glBindTexture(GL_TEXTURE_2D, m_state.sceneTexture);
                glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0,
                    GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
                m_state.scenePixelWidth = width;
                m_state.scenePixelHeight = height;
            }
            glBindFramebuffer(GL_FRAMEBUFFER, m_state.sceneFramebuffer);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
                GL_TEXTURE_2D, m_state.sceneTexture, 0);
            m_state.sceneVisible = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            if (m_state.sceneVisible) {
                ImGui::Image((ImTextureID)(intptr_t)m_state.sceneTexture, m_state.sceneSize,
                    ImVec2(0, 1), ImVec2(1, 0));
                m_state.sceneHovered = ImGui::IsItemHovered();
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
 * an input field for scene name and saves as "maps/[name].map". Handles
 * both quick save and "Save As" scenarios. Updates currentScene.path after saving.
 */
void Editor::saveSceneDialog() {
    static bool showSaveAs = false;
    static char input[128] = "";

    if (ImGui::Button("Save")) {
        if (!m_state.currentScene.path.empty()) {
            scene.saveScene(m_state.currentScene.path);
            std::cout << "Saved scene: " << m_state.currentScene.path << "\n";
        }
        else {
            showSaveAs = true;
        }
    }

    if (showSaveAs) {
        ImGui::Separator();
        ImGui::InputText("Scene name", input, IM_ARRAYSIZE(input));
        if (ImGui::Button("Save###SaveAsButton")) {
            /*std::string path = "maps/" + std::string(input) + ".json";*/
            std::string path = "maps/" + std::string(input) + ".map";
            scene.saveScene(path);
            showSaveAs = m_state.currentScene.path.empty();
            std::cout << "Saved new scene: " << m_state.currentScene.path << "\n";
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel")) showSaveAs = false;
    }
}

/**
 * Open scene dialog: Shows an ImGui modal window listing all available .map and .json files.
 * Scans the maps directory, displays each scene file as a clickable item.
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

    std::string folder = "maps";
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
            scene.loadScene(path);
            openScene = false;
        }

        ImGui::SameLine(320);
        if (ImGui::Button("Delete")) {
            std::string path = folder + "/" + filename;
            try {
                fs::remove(path);
                if (m_state.currentScene.path == path) m_state.currentScene.path.clear();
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
