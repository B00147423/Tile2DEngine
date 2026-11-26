#include "AssetModule.h"
#include "../AssetManager.h"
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

void AssetModule::tileRange(int start, int length, int imageLength,
    int offset, int tileSize, int spacing, int& first, int& count) {
    const int stride = tileSize + spacing;
    first = std::max(0, (start - offset + stride - 1) / stride);
    const int end = start + length;
    const int last = end - offset < tileSize ? -1 :
        std::min(tileCount(imageLength, offset, tileSize, spacing) - 1,
            (end - offset - tileSize) / stride);
    count = std::max(0, last - first + 1);
}

AssetModule::AssetModule(
    std::vector<std::string>& assets,
    std::string& selected
)
    : assetList(assets), selectedType(selected), sprites(AssetManager::sprites) {
}

bool AssetModule::valid(const SpriteDefinition& s) const {
    return AssetManager::IsSpriteValid(s);
}
void AssetModule::initialise() {
    selectedType.clear();
    if (!assetList.empty()) chooseTexture(assetList.front());
}

bool AssetModule::saveDefinitions() {
    nlohmann::json root;
    root["sprites"] = nlohmann::json::array();

    for (const auto& [name, s] : sprites) {
        root["sprites"].push_back({
            { "name", name },
            { "texture", s.texturePath },
            { "x", s.x },
            { "y", s.y },
            { "width", s.width },
            { "height", s.height },
            { "pivotX", s.pivotX },
            { "pivotY", s.pivotY },
            { "pixelsPerWorldUnit", s.pixelsPerWorldUnit },
            { "terrainType", static_cast<int>(s.terrainType) }
            });
    }

    std::ofstream output("src/assets/sprites.json");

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
    ImGui::BeginDisabled(sprites.find(selectedType) == sprites.end());
    if (ImGui::Button("Delete selected sprite"))
        ImGui::OpenPopup("Delete sprite?");
    ImGui::EndDisabled();

    if (ImGui::BeginPopupModal("Delete sprite?", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::Text("Delete '%s'?", selectedType.c_str());
        ImGui::TextUnformatted("Existing placements using this sprite will stop drawing.\nThe source PNG will remain available.");
        if (ImGui::Button("Delete")) {
            auto removed = sprites.extract(selectedType);
            if (!removed.empty()) {
                if (saveDefinitions()) {
                    selectedType.clear();
                    selecting = false;
                    message = "Sprite deleted.";
                } else {
                    sprites.insert(std::move(removed));
                }
            }
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel"))
            ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
}

void AssetModule::chooseTexture(const std::string& name) {
    draft = SpriteDefinition{};
    draft.texturePath = "src/assets/" + name + ".png";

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

void AssetModule::renderImpl() {
    ImGui::TextUnformatted("Sprites");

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

            if (ImGui::ImageButton(
                "sprite",
                (ImTextureID)(intptr_t)textureID,
                ImVec2(48, 48),
                uvTopLeft,
                uvBottomRight
            )) {
                selectedType = name;
            }

            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("%s", name.c_str());

            ImGui::PopID();

            if (++count % 4 != 0)
                ImGui::SameLine();
        }
    }

    // EndChild is required even when BeginChild returns false.
    ImGui::EndChild();

    ImGui::TextWrapped("Selected: %s",
        selectedType.empty() ? "None - choose a sprite" : selectedType.c_str());

    auto selected = sprites.find(selectedType);
    if (selected != sprites.end()) {
        TerrainType nextType = selected->second.terrainType;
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
            ImGui::SetNextItemWidth(140.0f);
            if (ImGui::Combo("Terrain type", &terrain, terrainNames, 3)) {
                nextType = static_cast<TerrainType>(terrain + 1);
                changed = true;
            }
        }

        if (changed) {
            selected->second.terrainType = nextType;
            // Keep an open draft from overwriting this palette change later.
            if (selectedType == spriteName)
                draft.terrainType = nextType;
            saveDefinitions();
        }

        ImGui::TextWrapped("Applies to future placements. Existing tiles stay unchanged.");
    }

    renderDeleteControl();

    if (!message.empty())
        ImGui::TextWrapped("%s", message.c_str());
}

void AssetModule::renderEditorWindow() {
    ImGui::TextWrapped("Select a tile or region, then paint in the world beside this panel.");
    ImGui::Checkbox("Use sheet selection as paint sprite", &paintSelection);
    ImGui::TextWrapped("Painting: %s",
        selectedType.empty() ? "Select a tile below" : selectedType.c_str());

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
    const char* terrainNames[] = {
    "None",
    "Grass",
    "Dirt",
    "Water"
    };

    int selectedTerrain = static_cast<int>(draft.terrainType);

    if (ImGui::Combo("Terrain Type", &selectedTerrain, terrainNames, 4)) {
        draft.terrainType = static_cast<TerrainType>(selectedTerrain);
    }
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
    if (ImGui::CollapsingHeader("Grid and slicing settings")) {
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

    const TextureData* texture =
        AssetManager::GetTextureData(draft.texturePath);

    const GLuint textureID =
        AssetManager::GetGPUHandle(draft.texturePath);

    const bool canvasVisible = ImGui::BeginChild(
        "TextureCanvas",
        ImVec2(0, 300),
        true,
        ImGuiWindowFlags_HorizontalScrollbar
    );

    if (canvasVisible && texture && textureID != 0) {
        const ImVec2 origin = ImGui::GetCursorScreenPos();

        const ImVec2 imageSize(texture->width * previewZoom,
            texture->height * previewZoom);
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
            const float right = left +
                ((gridColumns - 1) * strideX + sliceWidth) * previewZoom;
            const float bottom = top +
                ((gridRows - 1) * strideY + sliceHeight) * previewZoom;
            const float stepX = strideX * previewZoom;
            const float stepY = strideY * previewZoom;
            const int firstColumn = std::max(0, static_cast<int>(
                std::floor((clipMin.x - left) / stepX)));
            const int lastColumn = std::min(gridColumns - 1, static_cast<int>(
                std::floor((clipMax.x - left) / stepX)));
            const int firstRow = std::max(0, static_cast<int>(
                std::floor((clipMin.y - top) / stepY)));
            const int lastRow = std::min(gridRows - 1, static_cast<int>(
                std::floor((clipMax.y - top) / stepY)));
            for (int column = firstColumn; column <= lastColumn; ++column) {
                const float x = left + column * stepX;
                draw->AddLine(ImVec2(x, top), ImVec2(x, bottom),
                    IM_COL32(255, 255, 255, 180));
                draw->AddLine(ImVec2(x + sliceWidth * previewZoom, top),
                    ImVec2(x + sliceWidth * previewZoom, bottom),
                    IM_COL32(255, 255, 255, 180));
            }
            for (int row = firstRow; row <= lastRow; ++row) {
                const float y = top + row * stepY;
                draw->AddLine(ImVec2(left, y), ImVec2(right, y),
                    IM_COL32(255, 255, 255, 180));
                draw->AddLine(ImVec2(left, y + sliceHeight * previewZoom),
                    ImVec2(right, y + sliceHeight * previewZoom),
                    IM_COL32(255, 255, 255, 180));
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

        if (hovered && ImGui::IsMouseClicked(0) &&
            (!gridSelection || onGridTile)) {
            selecting = true;
            selectionStartX = mx;
            selectionStartY = my;

            draft.pivotX = 0.0f;
            draft.pivotY = 0.0f;
        }

        if (selecting) {
            draft.x = std::min(selectionStartX, mx);
            draft.y = std::min(selectionStartY, my);

            draft.width =
                std::abs(mx - selectionStartX) + 1;

            draft.height =
                std::abs(my - selectionStartY) + 1;

            if (gridSelection) {
                const int firstColumn = (selectionStartX - gridOffsetX) / strideX;
                const int firstRow = (selectionStartY - gridOffsetY) / strideY;
                const int column = std::clamp((mx - gridOffsetX) / strideX,
                    0, gridColumns - 1);
                const int row = std::clamp((my - gridOffsetY) / strideY,
                    0, gridRows - 1);
                draft.x = gridOffsetX + std::min(firstColumn, column) * strideX;
                draft.y = gridOffsetY + std::min(firstRow, row) * strideY;
                draft.width = std::abs(column - firstColumn) * strideX + sliceWidth;
                draft.height = std::abs(row - firstRow) * strideY + sliceHeight;
            }

            if (!ImGui::IsMouseDown(0)) {
                selecting = false;
                if (paintSelection && valid(draft)) {
                    // Reuse the same definition when revisiting a sheet region.
                    const auto existing = std::find_if(sprites.begin(), sprites.end(),
                        [&](const auto& entry) {
                            const auto& s = entry.second;
                            return s.texturePath == draft.texturePath &&
                                s.x == draft.x && s.y == draft.y &&
                                s.width == draft.width && s.height == draft.height &&
                                s.pivotX == draft.pivotX && s.pivotY == draft.pivotY &&
                                s.pixelsPerWorldUnit == draft.pixelsPerWorldUnit &&
                                s.terrainType == draft.terrainType;
                        });
                    if (existing != sprites.end()) {
                        selectedType = existing->first;
                    } else {
                        const std::string name = unusedSpriteName(sprites,
                            std::string(spriteName) + "_x" + std::to_string(draft.x) +
                            "_y" + std::to_string(draft.y));
                        sprites.emplace(name, draft);
                        if (saveDefinitions()) selectedType = name;
                        else sprites.erase(name);
                    }
                }
            }
        }

        if (hovered && ImGui::IsMouseClicked(1)) {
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

            draw->AddRect(
                topLeft,
                bottomRight,
                IM_COL32(255, 220, 0, 255),
                0.0f,
                0,
                2.0f
            );

            const ImVec2 pivotPosition(
                topLeft.x + draft.pivotX * previewZoom,
                bottomRight.y - draft.pivotY * previewZoom
            );

            draw->AddCircleFilled(
                pivotPosition,
                4.0f,
                IM_COL32(255, 60, 60, 255)
            );
        }
    }

    ImGui::EndChild();

    if (ImGui::Button("Create Sprite")) {
        if (spriteName[0] == '\0' || !valid(draft)) {
            message = "Enter a name and a valid rectangle/scale.";
        }
        else {
            const std::string name = unusedSpriteName(sprites, spriteName);
            sprites.emplace(name, draft);
            selectedType = name;
            saveDefinitions();
        }
    }

    ImGui::SameLine();
    ImGui::BeginDisabled(sprites.find(spriteName) == sprites.end());
    if (ImGui::Button("Update Existing Sprite")) {
        if (!valid(draft)) {
            message = "Enter a valid rectangle/scale.";
        } else {
            sprites.at(spriteName) = draft;
            selectedType = spriteName;
            saveDefinitions();
        }
    }
    ImGui::EndDisabled();

    ImGui::TextUnformatted(
        "Create keeps existing sprites. Update changes all placements using that name."
    );

    ImGui::Separator();
    ImGui::TextUnformatted(
        "Grid slicing extracts complete tiles inside the selection, skipping gaps."
    );

    ImGui::Text("Slice size: %d x %d pixels", sliceWidth, sliceHeight);

    if (ImGui::Button("Slice selected rectangle")) {
        if (!valid(draft) ||
            spriteName[0] == '\0' ||
            sliceWidth <= 0 ||
            sliceHeight <= 0) {
            message = "Enter valid slice dimensions and a name.";
        }
        else {
            int firstColumn = 0, firstRow = 0, columns = 0, rows = 0;
            const int strideX = sliceWidth + gridSpacingX;
            const int strideY = sliceHeight + gridSpacingY;
            tileRange(draft.x, draft.width, texture->width,
                gridOffsetX, sliceWidth, gridSpacingX, firstColumn, columns);
            tileRange(draft.y, draft.height, texture->height,
                gridOffsetY, sliceHeight, gridSpacingY, firstRow, rows);

            if (columns == 0 || rows == 0 ||
                static_cast<long long>(columns) * rows > 4096) {
                message = "Choose between 1 and 4096 complete tiles.";
            }
            else {
                for (int row = 0; row < rows; ++row) {
                    for (int column = 0; column < columns; ++column) {
                        SpriteDefinition s = draft;

                        s.x = gridOffsetX + (firstColumn + column) * strideX;
                        s.y = gridOffsetY + (firstRow + row) * strideY;
                        s.width = sliceWidth;
                        s.height = sliceHeight;
                        s.pivotX = 0.0f;
                        s.pivotY = 0.0f;

                        const std::string name = unusedSpriteName(sprites,
                            std::string(spriteName) + "_x" +
                            std::to_string(s.x) + "_y" +
                            std::to_string(s.y) + "_" +
                            std::to_string(s.width) + "x" +
                            std::to_string(s.height));

                        sprites.emplace(name, s);

                        if (column == 0 && row == 0)
                            selectedType = name;
                    }
                }

                saveDefinitions();
            }
        }
    }

    ImGui::TextUnformatted(
        "Incomplete edge tiles are skipped. A multi-tile sprite keeps internal gaps."
    );

    if (ImGui::Button("Save definitions"))
        saveDefinitions();

    if (!message.empty())
        ImGui::TextWrapped("%s", message.c_str());


}
