#pragma once
#include "Terrain.h"

struct SpriteDefinition {
    std::string texturePath;

    // Source rectangle in pixels, measured from the image's top-left.
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;

    // Pivot in pixels, measured from the source rectangle's bottom-left.
    float pivotX = 0.0f;
    float pivotY = 0.0f;
    float pixelsPerWorldUnit = 1.0f;

    TerrainType terrainType = TerrainType::Empty;
};

