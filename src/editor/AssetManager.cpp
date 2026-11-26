#include "AssetManager.h"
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
