#pragma once

#include "EditorImguiModules.h"
#include "../../scene/SpriteDefinition.h"

#include <map>
#include <string>
#include <vector>

struct AssetModule : public EditorImguiModules<AssetModule> {
    std::vector<std::string>& assetList;
    std::string& selectedType;

    // Sprite name -> drawing information.
    std::map<std::string, SpriteDefinition>& sprites;

    bool paintSelection = true;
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
    static void tileRange(int start, int length, int imageLength,
        int offset, int tileSize, int spacing, int& first, int& count);

    bool selecting = false;
    int selectionStartX = 0;
    int selectionStartY = 0;

    AssetModule(
        std::vector<std::string>& assets,
        std::string& selected
    );

    bool valid(const SpriteDefinition& s) const;

    // Call once after the existing textures have loaded.
    void initialise();

    bool saveDefinitions();
    void renderDeleteControl();

    void chooseTexture(const std::string& name);

    void renderImpl();

    void renderEditorWindow();
};
