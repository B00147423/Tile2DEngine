#pragma once

#include "assets/texture_data.h"
#include "scene/sprite.h"
#include <map>
#include <glad/glad.h>
#include <unordered_map>
#include <vector>
#include <string>
#include <future>
#include <iostream>
#include <mutex>
#include <unordered_set>
#include "physics/physics_component.h"
#include "physics/physics_serialization.h"
#include "animation/animation_clip.h"
#include "animation/animation_serialization.h"
struct AutotileSet {
    std::string name;
    std::string textureName;

    int tileWidth = 0;
    int tileHeight = 0;
    int columns = 0;

    int offsetX = 0;
    int offsetY = 0;
    int spacingX = 0;
    int spacingY = 0;



    std::vector<int> spriteIndices;
    std::unordered_set<std::string> connectedGroups;

    std::unordered_map<TerrainType, std::string> transitions;

    TerrainType terrainType = TerrainType::Grass;
};

class AssetManager {
public:

    static void Init(const std::string& projectDirectory = ".");
    static std::string EnginePath(const std::string& relativePath);
    static std::string ProjectRelativePath(const std::string& path);
    static std::vector<std::string> LoadProjectAssets(std::string& message);


    static bool IsSpriteValid(const SpriteDefinition& sprite);
    static std::map<std::string, SpriteDefinition> sprites;
    static std::unordered_map<std::string, Physics::PhysicsComponent> regionPhysics;

	//animation clips
    static std::unordered_map<std::string, Animation::AnimationSet> animationSets;
    static const Animation::AnimationSet* ResolveAnimations(const std::string& spriteKey);
    static bool IsAnimationClipValid(const std::string& spriteKey, const Animation::AnimationClip& clip);

    inline static std::unordered_map<std::string, AutotileSet> autotileSets;
    static SpriteDefinition GetAutotileSprite(const AutotileSet& set, int index);
    static bool IsAutotileTexture(const std::string& texturePath);
    static bool LoadAutotileLayout(AutotileSet& set);
    static std::string PaintRegionKey(const SpriteDefinition& region);
    static const SpriteDefinition* ResolveSprite(const std::string& name);
    static void Shutdown();
    static std::future<TextureData*> LoadTextureAsync(const std::string& path);
    static void UploadAllTexturesToGPU();
    static TextureData* GetTextureData(const std::string& path);
    static GLuint GetGPUHandle(const std::string& path);
    static void FreeCPUDataForLoadedTextures();

    static bool AreAutotileGroupsConnected(const std::string& source, const std::string& neighbor);

    static SpriteDefinition ResolveTerrainSprite(const AutotileSet& set, const Scene& scene, int column, int row, int layer, int spriteIndex);



    static Physics::PhysicsComponent& GetRegionPhysics(const std::string& name);

    static const Physics::PhysicsComponent* ResolvePhysics(const Entity& entity);
private:
    inline static std::map<std::string, SpriteDefinition> m_paintRegions;
    static std::unordered_map<std::string, TextureData> m_cpuTextures;
    static std::unordered_map<std::string, GLuint> m_gpuTextures;
    static std::vector<std::future<void>> m_loadingFutures;
};
