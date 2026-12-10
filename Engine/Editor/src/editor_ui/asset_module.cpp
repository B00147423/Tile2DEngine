#include "editor_ui/asset_module.h"
#include "assets/asset_manager.h"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>

namespace {
std::string unusedSpriteName(
    const std::map<std::string, SpriteDefinition>& sprites,
    const std::string& base) {
    std::string name = base;
    for (int suffix = 2; sprites.find(name) != sprites.end(); ++suffix)
        name = base + "_" + std::to_string(suffix);
    return name;
}
}

int AssetModule::tileCount(int length, int offset, int tileSize, int spacing) {
    if (length - offset < tileSize) return 0;
    return 1 + (length - offset - tileSize) / (tileSize + spacing);
}

void AssetModule::tileRange(int start, int length, int imageLength, int offset, int tileSize, int spacing, int& first, int& count) 
{
    const int stride = tileSize + spacing;
    first = std::max(0, (start - offset + stride - 1) / stride);
    const int end = start + length;
    const int last = end - offset < tileSize ? -1 :
        std::min(tileCount(imageLength, offset, tileSize, spacing) - 1,
            (end - offset - tileSize) / stride);
    count = std::max(0, last - first + 1);
}
//Constructor for AssetModule
AssetModule::AssetModule(
    std::vector<std::string>& assets,
    std::string& selected,
    std::string& selectedAuto,
    bool& autoEnabled
)
    : assetList(assets),
    selectedType(selected),
    selectedAutotile(selectedAuto),
    autotileEnabled(autoEnabled),
    sprites(AssetManager::sprites) {
}

bool AssetModule::valid(const SpriteDefinition& s) const {
    return AssetManager::IsSpriteValid(s);
}

void AssetModule::initialise() {
    selectedType.clear();
    animationTarget.clear();
    selectedAnimation.clear();

    previewClip.reset();
    animationPreview = Animation::Animation{};

    animationDirty = false;
    if (!assetList.empty()) chooseTexture(assetList.front());
}

bool AssetModule::saveDefinitions() {
    nlohmann::json root;

    root["sprites"] = nlohmann::json::array();
    root["autotileSets"] = nlohmann::json::array();

    for (const auto& [name, set] : AssetManager::autotileSets) {

        nlohmann::json transitions = nlohmann::json::array();

        for (const auto& [target, tileset] : set.transitions) {
            transitions.push_back({
                { "target", static_cast<int>(target) },
                { "tileset", tileset }
                });
        }

        root["autotileSets"].push_back({
            { "name", name },
            { "texture", set.textureName },
            { "tileWidth", set.tileWidth },
            { "tileHeight", set.tileHeight },
            { "columns", set.columns },
            { "offsetX", set.offsetX },
            { "offsetY", set.offsetY },
            { "spacingX", set.spacingX },
            { "spacingY", set.spacingY },
            { "terrainType", static_cast<int>(set.terrainType) },
            { "connectedGroups", set.connectedGroups },
            { "transitions", transitions }
            });
    }

    for (const auto& [name, set] : sprites) {
        root["sprites"].push_back({
            { "name", name },
            { "texture", set.texturePath },
            { "x", set.x },
            { "y", set.y },
            { "width", set.width },
            { "height", set.height },
            { "pivotX", set.pivotX },
            { "pivotY", set.pivotY },
            { "pixelsPerWorldUnit", set.pixelsPerWorldUnit },
            { "terrainType", static_cast<int>(set.terrainType) },
            { "physics", Physics::Serialize(set.physics) }
            });
    }
    root["regionPhysics"] = nlohmann::json::object();

    for (const auto& [key, physics] : AssetManager::regionPhysics)
    {
        root["regionPhysics"][key] = Physics::Serialize(physics);
    }

    root["animationSets"] = nlohmann::json::object();

    for (const auto& [key, set] : AssetManager::animationSets)
    {
        root["animationSets"][key] = Animation::Serialize(set);
    }

    std::ofstream output("assets/sprites.json");

    if (!output) {
        message = "Could not open sprites.json for writing.";
        return false;
    }

    output << root.dump(2);
    output.close();

    if (!output) {
        message = "Writing sprites.json failed.";
        return false;
    }

    message = "Sprite definitions saved.";
    return true;
}

void AssetModule::renderDeleteControl() {
    std::erase_if(selectedSprites, [&](const std::string& name) { return !sprites.contains(name); });
    ImGui::BeginDisabled(selectedSprites.empty());
    if (ImGui::Button("Delete selected sprites")) {
        pendingSpriteDeletes.assign(selectedSprites.begin(), selectedSprites.end());
        ImGui::OpenPopup("Delete sprites?");
    }
    ImGui::EndDisabled();

    if (ImGui::BeginPopupModal("Delete sprites?", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::Text("Delete %d selected sprites?", static_cast<int>(pendingSpriteDeletes.size()));
        ImGui::TextUnformatted("Existing placements using these sprites will stop drawing.\nThe source PNGs will remain available.");

        if (ImGui::Button("Delete")) {
            std::vector<std::map<std::string, SpriteDefinition>::node_type> removed;
            for (const auto& name : pendingSpriteDeletes) {
                auto node = sprites.extract(name);
                if (!node.empty()) removed.push_back(std::move(node));
            }

            if (!removed.empty()) {
                if (saveDefinitions()) {
                    if (!sprites.contains(selectedType)) selectedType.clear();
                    selectedSprites.clear();
                    selecting = false;
                    message = std::to_string(removed.size()) + " sprites deleted.";
                } else {
                    for (auto& node : removed) sprites.insert(std::move(node));
                }
            }
            pendingSpriteDeletes.clear();
            ImGui::CloseCurrentPopup();
        }

        ImGui::SameLine();
        if (ImGui::Button("Cancel"))
            ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
}

void AssetModule::chooseTexture(const std::string& name) 
{
    draft = SpriteDefinition{};
    draft.texturePath = "assets/" + name + ".png";

    const TextureData* texture =
        AssetManager::GetTextureData(draft.texturePath);

    if (texture) {
        draft.width = texture->width;
        draft.height = texture->height;
    }

    std::snprintf(
        spriteName,
        sizeof(spriteName),
        "%s_sprite",
        name.c_str()
    );

    selecting = false;
}

void AssetModule::renderImpl() 
{
    ImGui::TextUnformatted("Sprites");
    ImGui::TextWrapped("Ctrl+click to select multiple sprites.");
    if (ImGui::Button("Select all")) {
        selectedSprites.clear();
        for (const auto& [name, sprite] : sprites)
            selectedSprites.insert(name);
    }
    ImGui::SameLine();

    if (ImGui::Button("Clear selection")) selectedSprites.clear();
    ImGui::Text("%d selected", static_cast<int>(selectedSprites.size()));

    const bool visible = ImGui::BeginChild(
        "AssetsScroll", ImVec2(0, 250), true
    );

    if (visible) {
        int count = 0;

        for (const auto& [name, s] : sprites) {
            if (!valid(s))
                continue;

            const TextureData* texture =
                AssetManager::GetTextureData(s.texturePath);

            const GLuint textureID =
                AssetManager::GetGPUHandle(s.texturePath);

            if (textureID == 0)
                continue;

            const float tw = static_cast<float>(texture->width);
            const float th = static_cast<float>(texture->height);

            // ImGui image corners are top-left and bottom-right.
            const ImVec2 uvTopLeft(
                s.x / tw,
                1.0f - s.y / th
            );

            const ImVec2 uvBottomRight(
                (s.x + s.width) / tw,
                1.0f - (s.y + s.height) / th
            );

            ImGui::PushID(name.c_str());
            const bool highlighted = selectedSprites.contains(name);
            if (highlighted) ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive));

            if (ImGui::ImageButton(
                "sprite",
                (ImTextureID)(intptr_t)textureID,
                ImVec2(48, 48),
                uvTopLeft,
                uvBottomRight
            )) {
                if (ImGui::GetIO().KeyCtrl) {
                    if (highlighted) selectedSprites.erase(name);
                    else selectedSprites.insert(name);
                } else {
                    selectSprite(name);
                }
            }
            if (highlighted) ImGui::PopStyleColor();

            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("%s", name.c_str());

            ImGui::PopID();

            if (++count % 4 != 0)
                ImGui::SameLine();
        }
    }

    // EndChild is required even when BeginChild returns false.
    ImGui::EndChild();
    ImGui::TextWrapped("Selected sprite: %s", selectedType.starts_with("@paint-region:") ? "Grid region" : (selectedType.empty() ? "None" : selectedType.c_str()));
    renderPlacementTypeEditor();

    renderDeleteControl();

    if (!message.empty())
        ImGui::TextWrapped("%s", message.c_str());
}

void AssetModule::renderEditorWindow()
{
    ImGui::TextWrapped("Select a tile or region, then paint in the world beside this panel.");
    ImGui::Checkbox("Paint selected grid region", &paintSelection);
    ImGui::TextWrapped("Painting: %s",
        selectedType.starts_with("@paint-region:") ? "Selected grid region" : (selectedType.empty() ? "Select a tile below" : selectedType.c_str()));
    ImGui::TextWrapped("Grid picks can paint without Create Sprite. Bucket needs Placement type = Terrain.");
    renderPlacementTypeEditor();

    if (ImGui::BeginCombo(
        "Texture",
        draft.texturePath.c_str()
    )) {
        for (const std::string& name : assetList) {
            if (ImGui::Selectable(name.c_str()))
                chooseTexture(name);
        }

        ImGui::EndCombo();
    }

    renderDeleteControl();
    auto selected = sprites.find(selectedType);

    if (selected != sprites.end() &&
        ImGui::Button("Edit selected sprite")) {
        draft = selected->second;

        std::snprintf(
            spriteName,
            sizeof(spriteName),
            "%s",
            selected->first.c_str()
        );

        selecting = false;
    }

    if (ImGui::CollapsingHeader("Sprite properties")) {
        ImGui::InputText(
            "Sprite name",
            spriteName,
            sizeof(spriteName)
        );

        int rectangle[4] = {
            draft.x, draft.y, draft.width, draft.height
        };

        if (ImGui::InputInt4("X / Y / Width / Height", rectangle)) {
            draft.x = rectangle[0];
            draft.y = rectangle[1];
            draft.width = rectangle[2];
            draft.height = rectangle[3];
        }

        float pivot[2] = { draft.pivotX, draft.pivotY };

        if (ImGui::InputFloat2("Pivot X / Y", pivot)) {
            draft.pivotX = pivot[0];
            draft.pivotY = pivot[1];
        }

        if (ImGui::Button("Bottom-left pivot")) {
            draft.pivotX = 0.0f;
            draft.pivotY = 0.0f;
        }

        ImGui::SameLine();

        if (ImGui::Button("Bottom-centre pivot")) {
            draft.pivotX = draft.width * 0.5f;
            draft.pivotY = 0.0f;
        }

        ImGui::SameLine();

        if (ImGui::Button("Centre pivot")) {
            draft.pivotX = draft.width * 0.5f;
            draft.pivotY = draft.height * 0.5f;
        }

        ImGui::InputFloat(
            "Pixels per world unit",
            &draft.pixelsPerWorldUnit
        );

    }

    ImGui::SliderFloat("Preview zoom", &previewZoom, 0.25f, 8.0f);

    if (ImGui::Checkbox("Grid selection", &gridSelection))
        selecting = false;
    if (ImGui::CollapsingHeader("Grid settings")) {
        bool gridChanged = ImGui::InputInt("Tile width (pixels)", &sliceWidth);
        gridChanged |= ImGui::InputInt("Tile height (pixels)", &sliceHeight);
        gridChanged |= ImGui::InputInt("Offset X (pixels)", &gridOffsetX);
        gridChanged |= ImGui::InputInt("Offset Y (pixels)", &gridOffsetY);
        gridChanged |= ImGui::InputInt("Spacing X (pixels)", &gridSpacingX);
        gridChanged |= ImGui::InputInt("Spacing Y (pixels)", &gridSpacingY);
        sliceWidth = std::clamp(sliceWidth, 1, 65536);
        sliceHeight = std::clamp(sliceHeight, 1, 65536);
        gridOffsetX = std::clamp(gridOffsetX, 0, 65536);
        gridOffsetY = std::clamp(gridOffsetY, 0, 65536);
        gridSpacingX = std::clamp(gridSpacingX, 0, 65536);
        gridSpacingY = std::clamp(gridSpacingY, 0, 65536);
        if (gridChanged) selecting = false;
    }

    ImGui::TextUnformatted(
        gridSelection
        ? "Click a tile or drag across tiles. Right-click: set pivot."
        : "Left-drag: select pixels. Right-click: set pivot."
    );

    const TextureData* texture = AssetManager::GetTextureData(draft.texturePath);

    const GLuint textureID = AssetManager::GetGPUHandle(draft.texturePath);


    auto* selectedPhysics = getSelectedPhysics();

    if (selectedPhysics && selectedPhysics->enabled)
    {
        if (ImGui::Checkbox("Edit collider", &editingCollider))
        {
            selecting = false;
            draggingCollider = false;
            movingCollider = false;
        }

        if (editingCollider)
            ImGui::TextUnformatted("Left drag: resize. Right drag: move.");
    }
    else
    {
        editingCollider = false;
        draggingCollider = false;
        movingCollider = false;
    }


    const bool canvasVisible = ImGui::BeginChild(
        "TextureCanvas",
        ImVec2(0, 300),
        true,
        ImGuiWindowFlags_HorizontalScrollbar
    );

    if (canvasVisible && texture && textureID != 0) {
        const ImVec2 origin = ImGui::GetCursorScreenPos();

        const ImVec2 imageSize(texture->width * previewZoom, texture->height * previewZoom);
        // Own the mouse drag: a plain Image is passive, so ImGui moves the window.

        ImGui::InvisibleButton("SpriteSelectionCanvas", imageSize,
            ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight);

        ImGui::GetWindowDrawList()->AddImage(
            (ImTextureID)(intptr_t)textureID, origin,
            ImVec2(origin.x + imageSize.x, origin.y + imageSize.y),
            ImVec2(0, 1), ImVec2(1, 0));

        const bool hovered = ImGui::IsItemHovered();
        const ImVec2 mouse = ImGui::GetMousePos();

        const int strideX = sliceWidth + gridSpacingX;
        const int strideY = sliceHeight + gridSpacingY;
        const int gridColumns = tileCount(texture->width, gridOffsetX,
            sliceWidth, gridSpacingX);
        const int gridRows = tileCount(texture->height, gridOffsetY,
            sliceHeight, gridSpacingY);

        if (gridSelection && gridColumns > 0 && gridRows > 0) {
            ImDrawList* draw = ImGui::GetWindowDrawList();
            const ImVec2 clipMin = draw->GetClipRectMin();
            const ImVec2 clipMax = draw->GetClipRectMax();
            const float left = origin.x + gridOffsetX * previewZoom;
            const float top = origin.y + gridOffsetY * previewZoom;
            const float right = left + ((gridColumns - 1) * strideX + sliceWidth) * previewZoom;
            const float bottom = top + ((gridRows - 1) * strideY + sliceHeight) * previewZoom;
            const float stepX = strideX * previewZoom;
            const float stepY = strideY * previewZoom;

            const int firstColumn = std::max(0, static_cast<int>(std::floor((clipMin.x - left) / stepX)));
            const int lastColumn = std::min(gridColumns - 1, static_cast<int>(std::floor((clipMax.x - left) / stepX)));
            const int firstRow = std::max(0, static_cast<int>(std::floor((clipMin.y - top) / stepY)));
            const int lastRow = std::min(gridRows - 1, static_cast<int>(std::floor((clipMax.y - top) / stepY)));

            for (int column = firstColumn; column <= lastColumn; ++column) {
                const float x = left + column * stepX;
                draw->AddLine(ImVec2(x, top), ImVec2(x, bottom), IM_COL32(255, 255, 255, 180));
                draw->AddLine(ImVec2(x + sliceWidth * previewZoom, top),
                    ImVec2(x + sliceWidth * previewZoom, bottom),
                    IM_COL32(255, 255, 255, 180)
                );
            }

            for (int row = firstRow; row <= lastRow; ++row) {
                const float y = top + row * stepY;
                draw->AddLine(ImVec2(left, y), ImVec2(right, y), IM_COL32(255, 255, 255, 180));
                draw->AddLine(ImVec2(left, y + sliceHeight * previewZoom),
                    ImVec2(right, y + sliceHeight * previewZoom),
                    IM_COL32(255, 255, 255, 180)
                );
            }
        }

        const float pixelX = (mouse.x - origin.x) / previewZoom;
        const float pixelY = (mouse.y - origin.y) / previewZoom;

        const int mx = std::clamp(
            static_cast<int>(std::floor(pixelX)),
            0,
            texture->width - 1
        );

        const int my = std::clamp(
            static_cast<int>(std::floor(pixelY)),
            0,
            texture->height - 1
        );

        const bool onGridTile = gridColumns > 0 && gridRows > 0 &&
            mx >= gridOffsetX && my >= gridOffsetY &&
            (mx - gridOffsetX) / strideX < gridColumns &&
            (my - gridOffsetY) / strideY < gridRows &&
            (mx - gridOffsetX) % strideX < sliceWidth &&
            (my - gridOffsetY) % strideY < sliceHeight;

        if (!editingCollider && hovered && ImGui::IsMouseClicked(0) && (!gridSelection || onGridTile))
        {
            selecting = true;
            selectionStartX = mx;
            selectionStartY = my;

            draft.pivotX = 0.0f;
            draft.pivotY = 0.0f;
        }

        if (selecting && !editingCollider) 
        {
                draft.x = std::min(selectionStartX, mx);
                draft.y = std::min(selectionStartY, my);

                draft.width = std::abs(mx - selectionStartX) + 1;

                draft.height = std::abs(my - selectionStartY) + 1;

                if (gridSelection) {
                    const int firstColumn = (selectionStartX - gridOffsetX) / strideX;
                    const int firstRow = (selectionStartY - gridOffsetY) / strideY;
                    const int column = std::clamp((mx - gridOffsetX) / strideX, 0, gridColumns - 1);
                    const int row = std::clamp((my - gridOffsetY) / strideY, 0, gridRows - 1);

                    draft.x = gridOffsetX + std::min(firstColumn, column) * strideX;
                    draft.y = gridOffsetY + std::min(firstRow, row) * strideY;
                    draft.width = std::abs(column - firstColumn) * strideX + sliceWidth;
                    draft.height = std::abs(row - firstRow) * strideY + sliceHeight;
                }

                if (!ImGui::IsMouseDown(0)) {
                    selecting = false;
                    if (paintSelection && valid(draft)) {
                        selectedType = AssetManager::PaintRegionKey(draft);
                        selectedSprites.clear();
                        selectedAutotile.clear();
                        autotileEnabled = false;
                        message.clear();
                    }
                }
            }

            if (!editingCollider && hovered && ImGui::IsMouseClicked(1)) {
                draft.pivotX = std::clamp(
                    pixelX - draft.x,
                    0.0f,
                    static_cast<float>(draft.width)
                );

                draft.pivotY = std::clamp(
                    draft.y + draft.height - pixelY,
                    0.0f,
                    static_cast<float>(draft.height)
                );
            }

            if (valid(draft)) {
                ImDrawList* draw = ImGui::GetWindowDrawList();

                const ImVec2 topLeft(
                    origin.x + draft.x * previewZoom,
                    origin.y + draft.y * previewZoom
                );

                const ImVec2 bottomRight(
                    topLeft.x + draft.width * previewZoom,
                    topLeft.y + draft.height * previewZoom
                );

                draw->AddRect(topLeft, bottomRight, IM_COL32(255, 220, 0, 255), 0.0f, 0, 2.0f);

                const ImVec2 pivotPosition(
                    topLeft.x + draft.pivotX * previewZoom,
                    bottomRight.y - draft.pivotY * previewZoom
                );

                draw->AddCircleFilled(pivotPosition, 4.0f, IM_COL32(255, 60, 60, 255));
            }
            handleColliderEditing(origin, hovered);
            drawColliderPreview(origin);
        }

        ImGui::EndChild();

        //if (ImGui::Button("Create Sprite")) {
        //    if (spriteName[0] == '\0' || !valid(draft)) {
        //        message = "Enter a name and a valid rectangle/scale.";
        //    }
        //    else {
        //        const std::string name = unusedSpriteName(sprites, spriteName);
        //        sprites.emplace(name, draft);
        //        selectSprite(name);
        //        saveDefinitions();
        //    }
        //}

        //ImGui::SameLine();
        //ImGui::BeginDisabled(sprites.find(spriteName) == sprites.end());
        //if (ImGui::Button("Update Existing Sprite")) {
        //    if (!valid(draft)) {
        //        message = "Enter a valid rectangle/scale.";
        //    }
        //    else {
        //        sprites.at(spriteName) = draft;
        //        selectSprite(spriteName);
        //        saveDefinitions();
        //    }
        //}
        //ImGui::EndDisabled();

        //ImGui::TextUnformatted(
        //    "Create keeps existing sprites. Update changes all placements using that name."
        //);

        renderPhysicsEditor();
        renderAnimationEditor();

        if ((physicsDirty || animationDirty) && !draggingCollider && !movingCollider && !ImGui::IsAnyItemActive())
        {
            if (saveDefinitions())
            {
                physicsDirty = false;
                animationDirty = false;
            }
        }

        //if (ImGui::Button("Save definitions")) {
        //    saveDefinitions();
        //}
            
        //if (!message.empty()) ImGui::TextWrapped("%s", message.c_str());
    
}

void AssetModule::renderPlacementTypeEditor() {
    const SpriteDefinition* current = nullptr;
    if (const auto selected = sprites.find(selectedType); selected != sprites.end())
        current = &selected->second;
    else if (selectedType.starts_with("@paint-region:"))
        current = AssetManager::ResolveSprite(selectedType);

    TerrainType nextType = current ? current->terrainType : draft.terrainType;
    int placement = nextType == TerrainType::Empty ? 0 : 1;
    const char* placementNames[] = { "Object", "Terrain" };
    bool changed = false;

    ImGui::SetNextItemWidth(140.0f);
    if (ImGui::Combo("Placement type", &placement, placementNames, 2)) {
        nextType = placement == 0 ? TerrainType::Empty : TerrainType::Grass;
        changed = true;
    }

    if (placement == 1) {
        const char* terrainNames[] = { "Grass", "Dirt", "Water" };
        int terrain = static_cast<int>(nextType) - 1;
        if (terrain < 0) terrain = 0;
        ImGui::SetNextItemWidth(140.0f);
        if (ImGui::Combo("Terrain type", &terrain, terrainNames, 3)) {
            nextType = static_cast<TerrainType>(terrain + 1);
            changed = true;
        }
    }

    if (changed)
        applyPlacementType(nextType);

    ImGui::TextWrapped("Applies to future placements. Existing tiles stay unchanged.");
}

void AssetModule::applyPlacementType(TerrainType nextType) 
{
    draft.terrainType = nextType;
    if (const auto selected = sprites.find(selectedType); selected != sprites.end()) {
        selected->second.terrainType = nextType;
        saveDefinitions();
        return;
    }
    if (!selectedType.starts_with("@paint-region:")) return;

    SpriteDefinition updated = draft;
    if (const auto* region = AssetManager::ResolveSprite(selectedType)) {
        updated = *region;
    }

    updated.terrainType = nextType;
    draft = updated;
    selectedType = AssetManager::PaintRegionKey(updated);
}

void AssetModule::selectSprite(const std::string& name) 
{
    selectedSprites.clear();
    selectedSprites.insert(name);
    selectedType = name;
    selectedAutotile.clear();
    autotileEnabled = false;
    if (const auto selected = sprites.find(name); selected != sprites.end())
        draft.terrainType = selected->second.terrainType;
}

void AssetModule::selectAutotile(const std::string& name) 
{
    selectedSprites.clear();
    selectedAutotile = name;
    selectedType.clear();
    autotileEnabled = true;
}


void AssetModule::useAutotileTexture(const std::string& name) 
{
    const std::string path = "assets/" + name + ".png";
    for (auto& [setName, set] : AssetManager::autotileSets) {
        if (set.textureName == path) {
            if (!AssetManager::LoadAutotileLayout(set)) {
                message = "Invalid autotile layout for " + setName;
                return;
            }
            selectAutotile(setName);
            selecting = false;
            return;
        }
    }

    const TextureData* texture = AssetManager::GetTextureData(path);

    if (!texture || sliceWidth <= 0 || sliceHeight <= 0) {
        message = "Choose a loaded tileset and positive tile dimensions.";
        return;
    }
    const int columns = texture->width / sliceWidth;
    const int rows = texture->height / sliceHeight;

    if (columns <= 0 || static_cast<long long>(columns) * rows < 47 ||
        texture->width % sliceWidth != 0 || texture->height % sliceHeight != 0) {
        message = "This sheet needs at least 47 complete tiles. Check the tile dimensions.";
        return;
    }

    AutotileSet set;
    set.name = name;
    for (int suffix = 2; AssetManager::autotileSets.contains(set.name); ++suffix)
        set.name = name + "_" + std::to_string(suffix);
    set.textureName = path;
    set.tileWidth = sliceWidth;
    set.tileHeight = sliceHeight;
    set.columns = columns;

    if (!AssetManager::LoadAutotileLayout(set)) 
    {
        message = "Invalid autotile layout for " + name;
        return;
    }
    AssetManager::autotileSets.emplace(set.name, set);

    if (!saveDefinitions()) 
    {
        AssetManager::autotileSets.erase(set.name);
        return;
    }
    selectAutotile(set.name);
    selecting = false;
    message = "Autotile selected. Paint in the world with the mouse.";
}

void AssetModule::renderAutotilePanel() {

    ImGui::TextWrapped(
        "Choose a tileset, then paint in the world. "
        "Edges and corners update automatically."
    );

    ImGui::SetNextItemWidth(-1.0f);

    if (ImGui::BeginCombo(
        "##AutotileTexture",
        autotileEnabled
        ? selectedAutotile.c_str()
        : "Choose tileset"))
    {
        for (const auto& name : assetList) {

            const std::string path =
                "assets/" + name + ".png";

            const auto selected =
                AssetManager::autotileSets.find(selectedAutotile);

            const bool active =
                autotileEnabled &&
                selected != AssetManager::autotileSets.end() &&
                selected->second.textureName == path;

            if (ImGui::Selectable(name.c_str(), active))
                useAutotileTexture(name);
        }

        ImGui::EndCombo();
    }

    if (ImGui::CollapsingHeader("Tile size for new sheets")) {

        ImGui::InputInt("Tile width", &sliceWidth);
        ImGui::InputInt("Tile height", &sliceHeight);

        sliceWidth = std::clamp(sliceWidth, 1, 65536);
        sliceHeight = std::clamp(sliceHeight, 1, 65536);
    }

    if (autotileEnabled) {

        ImGui::TextWrapped(
            "Painting: %s",
            selectedAutotile.c_str()
        );

        ImGui::TextWrapped(
            "Left mouse: paint. Right mouse: erase."
        );

        auto selected =
            AssetManager::autotileSets.find(selectedAutotile);

        if (selected != AssetManager::autotileSets.end()) {

            const char* terrainNames[] = {
                "Grass",
                "Dirt",
                "Water"
            };

            int terrain =
                static_cast<int>(selected->second.terrainType) - 1;

            terrain = std::clamp(terrain, 0, 2);

            if (ImGui::Combo(
                "Terrain type",
                &terrain,
                terrainNames,
                3))
            {
                selected->second.terrainType = static_cast<TerrainType>(terrain + 1);

                saveDefinitions();
            }
        }

        renderTerrainTransitions();
    }

    if (!message.empty())
        ImGui::TextWrapped("%s", message.c_str());
}


void AssetModule::renderTerrainTransitions() {

    auto source = AssetManager::autotileSets.find(
        selectedAutotile
    );

    if (source == AssetManager::autotileSets.end())
        return;

    auto& set = source->second;

    ImGui::Separator();

    if (!ImGui::CollapsingHeader("Terrain Transitions"))
        return;

    ImGui::Text("Source: %s", set.name.c_str());

    const char* materials[] = {
        "Empty",
        "Grass",
        "Dirt",
        "Water"
    };

    for (int i = 0; i < 4; ++i) {

        const auto target = static_cast<TerrainType>(i);

        if (target == set.terrainType) continue;

        ImGui::PushID(i);

        auto existing = set.transitions.find(target);

        const char* preview =
            existing != set.transitions.end()
            ? existing->second.c_str()
            : "None";

        if (ImGui::BeginCombo(materials[i], preview)) {

            if (ImGui::Selectable("None")) {
                set.transitions.erase(target);
            }

            for (const auto& [name, candidate] :
                AssetManager::autotileSets) {

                if (name == set.name) continue;

                if (candidate.terrainType != set.terrainType) continue;

                if (candidate.tileWidth != set.tileWidth ||candidate.tileHeight != set.tileHeight)  continue;

                if (ImGui::Selectable(name.c_str())) {
                    set.transitions[target] = name;
                }
            }

            ImGui::EndCombo();
        }

        ImGui::PopID();
    }

    if (ImGui::Button("Save Terrain Transitions")) {
        saveDefinitions();
    }
}

void AssetModule::renderPhysicsEditor()
{
    const SpriteDefinition* sprite = AssetManager::ResolveSprite(selectedType);

    if (!sprite || !valid(*sprite)) return;
    if (sprite->terrainType != TerrainType::Empty) return;
    if (!ImGui::CollapsingHeader("Physics")) return;

    Physics::PhysicsComponent* physics = nullptr;


    if (selectedType.starts_with("@paint-region:"))
    {
        physics = &AssetManager::GetRegionPhysics(selectedType);
    }
    else
    {
        auto selected = sprites.find(selectedType);

        if (selected == sprites.end()) return;

        physics = &selected->second.physics;
    }
    const Physics::PhysicsComponent previousPhysics = *physics;


    if (ImGui::Checkbox("Enable physics", &physics->enabled))
    {
        if (physics->enabled)
        {
            if (physics->size.x <= 0.0f || physics->size.y <= 0.0f)
            {
                physics->size.x = sprite->width / sprite->pixelsPerWorldUnit;
                physics->size.y = sprite->height / sprite->pixelsPerWorldUnit;
            }

            if (physics->radius <= 0.0f)
                physics->radius = std::min(physics->size.x, physics->size.y) * 0.5f;
        }
    }

    if (!physics->enabled)
    {
        if (previousPhysics != *physics)
            physicsDirty = true;

        return;
    }

    const char* bodyTypes[] = { "Static", "Kinematic", "Dynamic" };

    int bodyType = static_cast<int>(physics->body.type);

    if (ImGui::Combo("Body type", &bodyType, bodyTypes, 3))
        physics->body.type = static_cast<b2BodyType>(bodyType);

    const char* colliderTypes[] = { "Box", "Circle" };

    int colliderType = static_cast<int>(physics->colliderType);

    if (ImGui::Combo("Collider type", &colliderType, colliderTypes, 2))
        physics->colliderType = static_cast<Physics::ColliderType>(colliderType);

    if (physics->colliderType == Physics::ColliderType::Box)
    {
        ImGui::DragFloat2("Size", &physics->size.x, 0.1f, 0.1f, 10000.0f);
    }
    else
    {
        ImGui::DragFloat("Radius", &physics->radius, 0.1f, 0.1f, 10000.0f);
    }

    ImGui::DragFloat2("Offset", &physics->collider.offset.x, 0.1f);

    ImGui::DragFloat("Density", &physics->collider.density, 0.01f, 0.0f, 100.0f);
    ImGui::DragFloat("Friction", &physics->collider.friction, 0.01f, 0.0f, 1.0f);
    ImGui::DragFloat("Restitution", &physics->collider.restitution, 0.01f, 0.0f, 1.0f);

    ImGui::DragFloat("Linear damping", &physics->body.linearDamping, 0.01f, 0.0f, 100.0f);
    ImGui::DragFloat("Angular damping", &physics->body.angularDamping, 0.01f, 0.0f, 100.0f);
    ImGui::DragFloat("Gravity scale", &physics->body.gravityScale, 0.01f);

    ImGui::Checkbox("Fixed rotation", &physics->body.fixedRotation);
    ImGui::Checkbox("Is sensor", &physics->collider.isSensor);

    if (previousPhysics != *physics)  physicsDirty = true;
}

Physics::PhysicsComponent* AssetModule::getSelectedPhysics()
{
    if (selectedType.starts_with("@paint-region:"))
        return &AssetManager::GetRegionPhysics(selectedType);

    auto selected = sprites.find(selectedType);

    if (selected == sprites.end()) return nullptr;

    return &selected->second.physics;
}

void AssetModule::handleColliderEditing(const ImVec2& origin, bool hovered)
{
    if (!editingCollider)
    {
        draggingCollider = false;
        movingCollider = false;
        return;
    }

    const SpriteDefinition* sprite = AssetManager::ResolveSprite(selectedType);

    auto* physics = getSelectedPhysics();

    const Physics::PhysicsComponent previousPhysics = *physics;

    if (!sprite || !physics || !physics->enabled || sprite->texturePath != draft.texturePath) return;

    const float scale = previewZoom * sprite->pixelsPerWorldUnit;

    if (scale <= 0.0f) return;

    const ImVec2 centre(
        origin.x + (sprite->x + sprite->width * 0.5f) * previewZoom,
        origin.y + (sprite->y + sprite->height * 0.5f) * previewZoom
    );

    const ImVec2 mouse = ImGui::GetMousePos();

    // Start drawing or resizing the collider.
    if (hovered && ImGui::IsMouseClicked(0))
    {
        draggingCollider = true;
        colliderDragStart = mouse;
    }

    if (draggingCollider)
    {
        const float dx = mouse.x - colliderDragStart.x;
        const float dy = mouse.y - colliderDragStart.y;

        if (std::abs(dx) > 2.0f || std::abs(dy) > 2.0f)
        {
            if (physics->colliderType == Physics::ColliderType::Box)
            {
                const float cx = (colliderDragStart.x + mouse.x) * 0.5f;
                const float cy = (colliderDragStart.y + mouse.y) * 0.5f;

                physics->size.x = std::max(0.1f, std::abs(dx) / scale);
                physics->size.y = std::max(0.1f, std::abs(dy) / scale);

                physics->collider.offset = { (cx - centre.x) / scale, (centre.y - cy) / scale };
            }
            else
            {
                physics->radius = std::sqrt(dx * dx + dy * dy) / scale;

                physics->collider.offset = { (colliderDragStart.x - centre.x) / scale, (centre.y - colliderDragStart.y) / scale };
            }
        }

        if (!ImGui::IsMouseDown(0)) draggingCollider = false;
    }

    // Right-click and drag to move the existing collider.
    if (hovered && ImGui::IsMouseClicked(1))
    {
        movingCollider = true;
        colliderDragStart = mouse;
        colliderMoveOffset = physics->collider.offset;
    }

    if (movingCollider)
    {
        physics->collider.offset.x = colliderMoveOffset.x + (mouse.x - colliderDragStart.x) / scale;
        physics->collider.offset.y = colliderMoveOffset.y - (mouse.y - colliderDragStart.y) / scale;

        if (!ImGui::IsMouseDown(1)) movingCollider = false;
    }

    if (previousPhysics != *physics)  physicsDirty = true;
}

void AssetModule::drawColliderPreview(const ImVec2& origin)
{
    const SpriteDefinition* sprite = AssetManager::ResolveSprite(selectedType);
    auto* physics = getSelectedPhysics();

    if (!sprite || !physics || !physics->enabled || sprite->texturePath != draft.texturePath) return;

    const float scale = previewZoom * sprite->pixelsPerWorldUnit;

    const float centreX = origin.x + (sprite->x + sprite->width * 0.5f) * previewZoom;
    const float centreY = origin.y + (sprite->y + sprite->height * 0.5f) * previewZoom;

    const float x = centreX + physics->collider.offset.x * scale;
    const float y = centreY - physics->collider.offset.y * scale;

    ImDrawList* draw = ImGui::GetWindowDrawList();

    const ImU32 outline = IM_COL32(40, 255, 100, 255);
    const ImU32 fill = IM_COL32(40, 255, 100, 45);

    if (physics->colliderType == Physics::ColliderType::Box)
    {
        const float halfWidth = physics->size.x * scale * 0.5f;
        const float halfHeight = physics->size.y * scale * 0.5f;

        const ImVec2 topLeft(x - halfWidth, y - halfHeight);
        const ImVec2 bottomRight(x + halfWidth, y + halfHeight);

        draw->AddRectFilled(topLeft, bottomRight, fill);
        draw->AddRect(topLeft, bottomRight, outline, 0.0f, 0, 2.0f);
    }
    else
    {
        const float radius = physics->radius * scale;

        if (radius > 0.0f)
        {
            draw->AddCircleFilled(ImVec2(x, y), radius, fill, 48);
            draw->AddCircle(ImVec2(x, y), radius, outline, 48, 2.0f);
        }
    }

    draw->AddCircleFilled(ImVec2(x, y), 3.0f, outline);
}

void AssetModule::renderAnimationEditor()
{
    if (!ImGui::CollapsingHeader("Animations"))
        return;

    const auto* selectedSprite = AssetManager::ResolveSprite(selectedType);

    if (ImGui::Button("Use selected sprite as animation target"))
    {
        if (selectedSprite && valid(*selectedSprite) && selectedSprite->terrainType == TerrainType::Empty)
        {
            animationTarget = selectedType;
            selectedAnimation.clear();
            previewClip.reset();
            animationPreview.Stop();
        }
        else
        {
            message = "Select a valid object sprite first.";
        }
    }

    if (animationTarget.empty())
    {
        ImGui::TextWrapped("Select the base sprite and set it as the animation target.");
        return;
    }

    const auto* baseSprite = AssetManager::ResolveSprite(animationTarget);

    if (!baseSprite || !valid(*baseSprite))
    {
        ImGui::TextUnformatted("Invalid animation target.");
        return;
    }

    ImGui::Text("Target: %s", baseSprite->texturePath.c_str());
    ImGui::Text("Frame size: %d x %d", baseSprite->width, baseSprite->height);

    auto& set = AssetManager::animationSets[animationTarget];

    ImGui::InputText("Animation name", animationName, sizeof(animationName));

    if (ImGui::Button("Create animation"))
    {
        const std::string name = animationName;

        if (name.empty())
        {
            message = "Enter an animation name.";
        }
        else if (set.clips.contains(name))
        {
            message = "Animation already exists.";
        }
        else if (!valid(draft))
        {
            message = "Select a valid frame matching the target sprite dimensions.";
        }
        else
        {
            Animation::AnimationClip clip;

            clip.name = name;
            clip.texturePath = draft.texturePath;
            clip.frameDuration = 0.1f;
            clip.type = Animation::AnimationType::REPEATING;

            clip.frames.push_back({
                draft.x,
                draft.y,
                draft.width,
                draft.height
                });

            if (AssetManager::IsAnimationClipValid(animationTarget, clip))
            {
                set.clips[name] = std::make_shared<const Animation::AnimationClip>(clip);

                selectedAnimation = name;

                if (set.clips.size() == 1)
                    set.defaultClip = name;

                animationDirty = true;
            }
        }
    }

    if (!set.clips.contains(selectedAnimation))
    {
        selectedAnimation.clear();

        if (!set.clips.empty())
            selectedAnimation = set.clips.begin()->first;
    }

    if (ImGui::BeginCombo("Animations##ClipSelector", selectedAnimation.empty() ? "None" : selectedAnimation.c_str()))
    {
        for (const auto& [name, clip] : set.clips)
        {
            if (ImGui::Selectable(name.c_str(), selectedAnimation == name))
            {
                selectedAnimation = name;
                previewClip.reset();
            }
        }

        ImGui::EndCombo();
    }

    if (selectedAnimation.empty()) return;

    auto found = set.clips.find(selectedAnimation);

    if (found == set.clips.end() || !found->second) return;

    Animation::AnimationClip edited = *found->second;
    ImGui::Text("Animation texture: %s", edited.texturePath.c_str());

    bool changed = false;

    if (ImGui::DragFloat("Frame duration", &edited.frameDuration, 0.005f, 0.01f, 10.0f, "%.3f seconds", ImGuiSliderFlags_AlwaysClamp))
    {
        changed = true;
    }

    bool looping = edited.type == Animation::AnimationType::REPEATING;

    if (ImGui::Checkbox("Loop animation", &looping))
    {
        edited.type = looping ? Animation::AnimationType::REPEATING : Animation::AnimationType::ONESHOT;

        changed = true;
    }

    bool isDefault = set.defaultClip == selectedAnimation;

    if (ImGui::Checkbox("Default animation", &isDefault))
    {
        set.defaultClip = isDefault ? selectedAnimation : "";

        animationDirty = true;
    }

    ImGui::Separator();

    ImGui::TextWrapped("Select a frame on the sprite sheet, then add it to this animation.");

    if (ImGui::Button("Add selected frame"))
    {
        if (valid(draft) && draft.texturePath == edited.texturePath)
        {
            edited.frames.push_back({
                draft.x,
                draft.y,
                draft.width,
                draft.height
                });

            changed = true;
        }
        else
        {
            message = "Select a valid frame from the animation texture.";
        }
    }

    ImGui::Text("Frames: %d", static_cast<int>(edited.frames.size()));

    for (std::size_t i = 0; i < edited.frames.size(); ++i)
    {
        ImGui::PushID(static_cast<int>(i));

        const auto& frame = edited.frames[i];

        ImGui::Text("%d: X %d Y %d", static_cast<int>(i + 1), frame.x, frame.y);

        ImGui::SameLine();

        if (ImGui::SmallButton("Up") && i > 0)
        {
            std::swap(edited.frames[i], edited.frames[i - 1]);
            changed = true;

            ImGui::PopID();
            break;
        }

        ImGui::SameLine();

        if (ImGui::SmallButton("Down") && i + 1 < edited.frames.size())
        {
            std::swap(edited.frames[i], edited.frames[i + 1]);
            changed = true;

            ImGui::PopID();
            break;
        }

        ImGui::SameLine();

        if (ImGui::SmallButton("Remove") && edited.frames.size() > 1)
        {
            edited.frames.erase(edited.frames.begin() + i);
            changed = true;

            ImGui::PopID();
            break;
        }

        ImGui::PopID();
    }

    if (changed)
    {
        if (AssetManager::IsAnimationClipValid(animationTarget, edited))
        {
            found->second = std::make_shared<const Animation::AnimationClip>(edited);

            animationDirty = true;
        }
        else
        {
            message = "Invalid animation settings.";
        }
    }

    ImGui::Separator();

    if (ImGui::Button("Delete animation"))
    {
        if (set.defaultClip == selectedAnimation)
            set.defaultClip.clear();

        set.clips.erase(selectedAnimation);

        selectedAnimation.clear();
        previewClip.reset();
        animationPreview.Stop();

        animationDirty = true;

        return;
    }

    ImGui::Separator();
    ImGui::TextUnformatted("Animation preview");

    const auto& currentClip = found->second;

    if (previewClip != currentClip)
    {
        previewClip = currentClip;

        auto frames = std::shared_ptr<const std::vector<Animation::AnimationFrame>>(previewClip, &previewClip->frames);

        animationPreview = Animation::Animation(frames, previewClip->frameDuration, previewClip->type);
    }

    if (ImGui::Button("Play"))
        animationPreview.Play();

    ImGui::SameLine();

    if (ImGui::Button("Pause"))
        animationPreview.Pause();

    ImGui::SameLine();

    if (ImGui::Button("Stop"))
        animationPreview.Stop();

    animationPreview.Update(ImGui::GetIO().DeltaTime);

    const auto frame = animationPreview.GetFrame();

    const auto* texture = AssetManager::GetTextureData(currentClip->texturePath);
    const auto textureID = AssetManager::GetGPUHandle(currentClip->texturePath);

    if (texture && textureID != 0 && frame.width > 0 && frame.height > 0)
    {
        const float tw = static_cast<float>(texture->width);
        const float th = static_cast<float>(texture->height);

        const float u0 = frame.x / tw;
        const float u1 = (frame.x + frame.width) / tw;

        const float v0 = 1.0f - frame.y / th;
        const float v1 = 1.0f - (frame.y + frame.height) / th;

        const float scale = std::min(200.0f / frame.width, 200.0f / frame.height);

        ImGui::Image((ImTextureID)(intptr_t)textureID, ImVec2(frame.width * scale, frame.height * scale), ImVec2(u0, v0), ImVec2(u1, v1));
    }

    ImGui::Text("Current frame: %d / %d", static_cast<int>(animationPreview.GetCurrentFrame() + 1), static_cast<int>(currentClip->frames.size()));

    if (!message.empty())
        ImGui::TextWrapped("%s", message.c_str());
}