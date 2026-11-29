#pragma once
#include <string>

enum class TerrainType {
    Empty,
    Grass,
    Dirt,
    Water
};

struct TerrainCell {
    TerrainType type = TerrainType::Empty;
    std::string spriteName;
};
