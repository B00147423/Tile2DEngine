#include "asset_manager.h"
#include <filesystem>
#include <fstream>
#include <cmath>
#include <nlohmann/json.hpp>

std::unordered_map<std::string, TextureData> AssetManager::m_cpuTextures;
std::unordered_map<std::string, GLuint> AssetManager::m_gpuTextures;
std::vector<std::future<void>> AssetManager::m_loadingFutures;
static std::mutex s_textureMutex;

void AssetManager::Init() {

}

void AssetManager::Shutdown() {
    // Clean up GPU textures
    for (auto& [path, textureID] : m_gpuTextures) {
        glDeleteTextures(1, &textureID);
    }
    m_gpuTextures.clear();
    m_cpuTextures.clear();
    sprites.clear();
    m_paintRegions.clear();
    autotileSets.clear();
}

std::future<TextureData*> AssetManager::LoadTextureAsync(const std::string& path) {
    // This runs on a separate thread!
    return std::async(std::launch::async, [path]() -> TextureData* {
        std::lock_guard<std::mutex> lock(s_textureMutex);

        // Check if already loaded
        auto it = m_cpuTextures.find(path);
        if (it != m_cpuTextures.end()) {
            return &it->second;
        }

        // Load new texture
        auto& texture = m_cpuTextures[path];
        if (texture.LoadFromFile(path)) {
            std::cout << "Loaded texture (CPU): " << path << "\n";
            return &texture;
        }

        // Failed to load, remove from map
        m_cpuTextures.erase(path);
        return nullptr;
        });
}

void AssetManager::UploadAllTexturesToGPU() {
    std::lock_guard<std::mutex> lock(s_textureMutex);

    std::cout << "Batch uploading " << m_cpuTextures.size() << " textures to GPU...\n";

    for (auto& [path, textureData] : m_cpuTextures) {
        // Skip if already uploaded
        if (m_gpuTextures.find(path) != m_gpuTextures.end()) {
            continue;
        }

        GLuint textureID;
        glGenTextures(1, &textureID);
        glBindTexture(GL_TEXTURE_2D, textureID);

        // Set texture parameters
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);

        // Upload to GPU (this is the only GL call per texture now)
        glTexImage2D(
            GL_TEXTURE_2D, 0, GL_RGBA8,
            textureData.width, textureData.height,
            0, GL_RGBA, GL_UNSIGNED_BYTE,
            textureData.pixels.data()
        );

        // Generate mipmaps on GPU (fast)
        glGenerateMipmap(GL_TEXTURE_2D);

        m_gpuTextures[path] = textureID;
        std::cout << "Uploaded to GPU: " << path << " [ID: " << textureID << "]\n";
    }

    std::cout << "Batch upload complete!\n";
}

TextureData* AssetManager::GetTextureData(const std::string& path) {
    std::lock_guard<std::mutex> lock(s_textureMutex);
    auto it = m_cpuTextures.find(path);
    return (it != m_cpuTextures.end()) ? &it->second : nullptr;
}

GLuint AssetManager::GetGPUHandle(const std::string& path) {
    std::lock_guard<std::mutex> lock(s_textureMutex);
    auto it = m_gpuTextures.find(path);
    return (it != m_gpuTextures.end()) ? it->second : 0;
}

void AssetManager::FreeCPUDataForLoadedTextures() {
    std::lock_guard<std::mutex> lock(s_textureMutex);
    for (auto& [path, texture] : m_cpuTextures) {
        texture.FreeCPUData();
    }
    std::cout << "Freed all CPU texture memory\n";
}


std::map<std::string, SpriteDefinition> AssetManager::sprites;

std::string AssetManager::PaintRegionKey(const SpriteDefinition& region) {
    // Embed the region in its key so saved scenes can resolve unsaved sheet selections.
    const nlohmann::json data = {region.texturePath, region.x, region.y, region.width, region.height,
        region.pivotX, region.pivotY, region.pixelsPerWorldUnit, static_cast<int>(region.terrainType)};
    return "@paint-region:" + data.dump();
}

const SpriteDefinition* AssetManager::ResolveSprite(const std::string& name) {
    if (const auto found = sprites.find(name); found != sprites.end()) return &found->second;
    if (!name.starts_with("@paint-region:")) return nullptr;
    if (const auto found = m_paintRegions.find(name); found != m_paintRegions.end()) return &found->second;
    try {
        const auto data = nlohmann::json::parse(name.substr(14));
        if (!data.is_array() || data.size() != 9) return nullptr;
        SpriteDefinition region;
        region.texturePath = data.at(0).get<std::string>();
        region.x = data.at(1).get<int>();
        region.y = data.at(2).get<int>();
        region.width = data.at(3).get<int>();
        region.height = data.at(4).get<int>();
        region.pivotX = data.at(5).get<float>();
        region.pivotY = data.at(6).get<float>();
        region.pixelsPerWorldUnit = data.at(7).get<float>();
        region.terrainType = static_cast<TerrainType>(data.at(8).get<int>());
        return &m_paintRegions.emplace(name, std::move(region)).first->second;
    } catch (const nlohmann::json::exception&) {
        return nullptr;
    }
}

SpriteDefinition AssetManager::GetAutotileSprite(const AutotileSet& set, int index) {
    SpriteDefinition sprite{};
    if (index < 0 || index >= 47 || set.columns <= 0 || set.tileWidth <= 0 || set.tileHeight <= 0) return sprite;
    if (!set.spriteIndices.empty()) {
        if (set.spriteIndices.size() != 47) return sprite;
        index = set.spriteIndices[index];
        if (index < 0) return sprite;
    }
    sprite.texturePath = set.textureName;
    sprite.x = set.offsetX + (index % set.columns) * (set.tileWidth + set.spacingX);
    sprite.y = set.offsetY + (index / set.columns) * (set.tileHeight + set.spacingY);
    sprite.width = set.tileWidth;
    sprite.height = set.tileHeight;
    sprite.terrainType = set.terrainType;
    return sprite;
}

bool AssetManager::IsAutotileTexture(const std::string& texturePath) {
    for (const auto& [name, set] : autotileSets)
        if (set.textureName == texturePath) return true;
    return false;
}

bool AssetManager::LoadAutotileLayout(AutotileSet& set) {
    auto path = std::filesystem::path(set.textureName);
    path.replace_extension(".autotile.json");
    if (!std::filesystem::exists(path)) return true;
    try {
        std::ifstream input(path);
        nlohmann::json layout;
        input >> layout;
        // Validate the entire sidecar before replacing the active atlas layout.
        AutotileSet candidate = set;
        candidate.tileWidth = layout.at("tileWidth").get<int>();
        candidate.tileHeight = layout.at("tileHeight").get<int>();
        candidate.offsetX = layout.value("offsetX", 0);
        candidate.offsetY = layout.value("offsetY", 0);
        candidate.spacingX = layout.value("spacingX", 0);
        candidate.spacingY = layout.value("spacingY", 0);
        candidate.spriteIndices = layout.at("spriteIndices").get<std::vector<int>>();
        const auto* texture = GetTextureData(set.textureName);
        if (!texture || candidate.tileWidth <= 0 || candidate.tileWidth > 65536 ||
            candidate.tileHeight <= 0 || candidate.tileHeight > 65536 ||
            candidate.offsetX < 0 || candidate.offsetX > texture->width ||
            candidate.offsetY < 0 || candidate.offsetY > texture->height ||
            candidate.spacingX < 0 || candidate.spacingX > 65536 ||
            candidate.spacingY < 0 || candidate.spacingY > 65536 || candidate.spriteIndices.size() != 47) return false;
        candidate.columns = (texture->width - candidate.offsetX + candidate.spacingX) / (candidate.tileWidth + candidate.spacingX);
        const int rows = (texture->height - candidate.offsetY + candidate.spacingY) / (candidate.tileHeight + candidate.spacingY);
        if (candidate.columns <= 0 || rows <= 0) return false;
        for (int i = 0; i < 47; ++i) {
            if (candidate.spriteIndices[i] < 0 || candidate.spriteIndices[i] >= static_cast<long long>(candidate.columns) * rows ||
                !IsSpriteValid(GetAutotileSprite(candidate, i))) return false;
        }
        set = std::move(candidate);
        return true;
    } catch (const nlohmann::json::exception&) {
        return false;
    }
}

bool AssetManager::IsSpriteValid(const SpriteDefinition& s) {
    const TextureData* texture =
        AssetManager::GetTextureData(s.texturePath);

    if (!texture)
        return false;

    return
        s.x >= 0 &&
        s.y >= 0 &&
        s.width > 0 &&
        s.height > 0 &&
        s.width <= texture->width &&
        s.height <= texture->height &&
        s.x <= texture->width - s.width &&
        s.y <= texture->height - s.height &&
        std::isfinite(s.pivotX) &&
        std::isfinite(s.pivotY) &&
        std::isfinite(s.pixelsPerWorldUnit) &&
        s.pixelsPerWorldUnit > 0.0f;
}


std::vector<std::string> AssetManager::LoadProjectAssets(std::string& message) {
    std::vector<std::string> assetList;
    sprites.clear();
    m_paintRegions.clear();
    autotileSets.clear();
    message.clear();
    const std::filesystem::path folder("src/assets");
    if (!std::filesystem::exists(folder)) {
        message = "Assets folder not found.";
        return assetList;
    }
    std::vector<std::future<TextureData*>> loads;
    for (const auto& entry : std::filesystem::directory_iterator(folder)) {
        if (entry.is_regular_file() && entry.path().extension() == ".png") {
            const std::string name = entry.path().stem().string();
            assetList.push_back(name);
            loads.push_back(LoadTextureAsync("src/assets/" + name + ".png"));
        }
    }
    for (auto& load : loads) load.get();
    UploadAllTexturesToGPU();
    FreeCPUDataForLoadedTextures();
    // Preserve existing whole-PNG assets and old scene names.
    for (const std::string& name : assetList) {
        SpriteDefinition spriteDefinition;
        spriteDefinition.texturePath = "src/assets/" + name + ".png";

        const TextureData* texture = AssetManager::GetTextureData(spriteDefinition.texturePath);

        if (!texture)  continue;

        spriteDefinition.width = texture->width;
        spriteDefinition.height = texture->height;

        sprites[name] = spriteDefinition;
    }

    std::ifstream input("src/assets/sprites.json");

    if (input) {
        try {
            nlohmann::json root;
            input >> root;

            if (root.contains("autotileSets") && root["autotileSets"].is_array()) {
                for (const auto& item : root["autotileSets"]) {
                    AutotileSet set;
                    set.name = item.at("name").get<std::string>();
                    set.textureName = item.at("texture").get<std::string>();
                    set.tileWidth = item.at("tileWidth").get<int>();
                    set.tileHeight = item.at("tileHeight").get<int>();
                    set.columns = item.at("columns").get<int>();
                    set.offsetX = item.value("offsetX", 0);
                    set.offsetY = item.value("offsetY", 0);
                    set.spacingX = item.value("spacingX", 0);
                    set.spacingY = item.value("spacingY", 0);
                    set.terrainType = static_cast<TerrainType>(item.value("terrainType", 1));
                    if (!LoadAutotileLayout(set)) {
                        message = "Invalid autotile layout for " + set.name;
                        continue;
                    }
                    if (!set.name.empty() && set.tileWidth > 0 && set.tileWidth <= 65536 &&
                        set.tileHeight > 0 && set.tileHeight <= 65536 && set.columns > 0 &&
                        set.offsetX >= 0 && set.offsetX <= 65536 && set.offsetY >= 0 && set.offsetY <= 65536 &&
                        set.spacingX >= 0 && set.spacingX <= 65536 && set.spacingY >= 0 && set.spacingY <= 65536 &&
                        set.terrainType != TerrainType::Empty && IsSpriteValid(GetAutotileSprite(set, 46)))
                        autotileSets[set.name] = set;
                }
            }

            // A saved catalog is complete: do not resurrect deleted PNG sprites.
            if (!root.at("sprites").is_array()) {
                message = "Could not read sprites.json: sprites must be an array.";
                return assetList;
            }
            sprites.clear();
            for (const auto& item : root.at("sprites")) {
                const std::string name = item.at("name").get<std::string>();

                SpriteDefinition spriteDefinition;
                spriteDefinition.texturePath = item.at("texture").get<std::string>();

                spriteDefinition.x = item.at("x").get<int>();
                spriteDefinition.y = item.at("y").get<int>();
                spriteDefinition.width = item.at("width").get<int>();
                spriteDefinition.height = item.at("height").get<int>();

                spriteDefinition.pivotX = item.value("pivotX", 0.0f);
                spriteDefinition.pivotY = item.value("pivotY", 0.0f);
                spriteDefinition.pixelsPerWorldUnit = item.value("pixelsPerWorldUnit", 1.0f);
                spriteDefinition.terrainType = static_cast<TerrainType>(item.value("terrainType", 0) );

                if (!name.empty() && IsSpriteValid(spriteDefinition)) {
                    sprites[name] = spriteDefinition;
                }
                else {
                    message = "Skipped an invalid sprite definition.";
                }
            }
        }

        catch (const nlohmann::json::exception& error) {
            message =
                std::string("Could not read sprites.json: ") +
                error.what();
        }
    }

    return assetList;
}
