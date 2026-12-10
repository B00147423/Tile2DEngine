#pragma once

#include "editor_ui/editor_imgui_modules.h"
#include "scene/sprite.h"
#include "animation/animation_serialization.h"
#include <map>
#include <string>
#include <vector>
#include <set>
#include "assets/asset_manager.h"
#include "scene/scene.h"
#include "physics/physics_serialization.h"
#include "animation/animator.h"

struct AssetModule : public EditorImguiModules<AssetModule> {
    std::vector<std::string>& assetList;
    std::string& selectedType;
    std::string& selectedAutotile;
    bool& autotileEnabled;
    // Sprite name -> drawing information.
    std::map<std::string, SpriteDefinition>& sprites;

    bool paintSelection = true;
    std::set<std::string> selectedSprites;
    std::vector<std::string> pendingSpriteDeletes;
    SpriteDefinition draft;
    char spriteName[128] = "new_sprite";
    std::string message;

    float previewZoom = 2.0f;
    int sliceWidth = 16;
    int sliceHeight = 16;
    bool gridSelection = true;
    int gridOffsetX = 0;
    int gridOffsetY = 0;
    int gridSpacingX = 0;
    int gridSpacingY = 0;

    // Number of complete tiles after the sheet's outer margin.
    static int tileCount(int length, int offset, int tileSize, int spacing);

    // Locate complete grid tiles wholly contained in a selected interval.
    static void tileRange(int start, int length, int imageLength, int offset, int tileSize, int spacing, int& first, int& count);

    bool selecting = false;
    int selectionStartX = 0;
    int selectionStartY = 0;

    bool editingCollider = false;
    bool draggingCollider = false;

    bool physicsDirty = false;

    bool movingCollider = false;
    glm::vec2 colliderMoveOffset{};

    ImVec2 colliderDragStart{};
    Physics::PhysicsComponent* getSelectedPhysics();

    void handleColliderEditing(const ImVec2& origin, bool hovered);
    void drawColliderPreview(const ImVec2& origin);

    //animation

    bool animationDirty = false;
    std::string animationTarget;
    std::string selectedAnimation;

    char animationName[128] = "idle";

    Animation::Animation animationPreview;

    std::shared_ptr<const Animation::AnimationClip> previewClip;

    void renderAnimationEditor();
	//end animation 
    // 
    // 
	//CONSTRUCTOR
    AssetModule(
 std::vector<std::string>& assets,
        std::string& selected,
        std::string& selectedAuto,
        bool& autoEnabled
    );

    bool valid(const SpriteDefinition& s) const;

    // Call once after the existing textures have loaded.
    void initialise();

    bool saveDefinitions();
    void renderDeleteControl();
    void renderPlacementTypeEditor();
    void applyPlacementType(TerrainType nextType);
    void chooseTexture(const std::string& name);
    void renderImpl();
    void renderEditorWindow();
    void selectSprite(const std::string& name);
    void selectAutotile(const std::string& name);
    void renderAutotilePanel();
    void useAutotileTexture(const std::string& name);
    void renderTerrainTransitions();
    void renderPhysicsEditor();

};
