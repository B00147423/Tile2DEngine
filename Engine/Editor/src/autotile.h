#pragma once
#include <cstdint>
#include <array>
#include <string>
#include "scene/scene.h"
#include "../../Core/src/assets/asset_manager.h"
class Autotile {
private:

public:
    Autotile();

    int getSpriteIndex(uint8_t mask) const;

    uint8_t calculateMask(const std::array<bool, 8>& neighbors) const;

    std::array<bool, 8> getNeighbors(int gridX, int gridY, const Scene& scene, const std::string& autotileGroup, int layer = 0) const;

    void updateTile(int gridX, int gridY, Scene& scene, int layer = 0) const;

    void updateNeighbors(int gridX, int gridY, Scene& scene, int layer = 0) const;

private:
    std::array<int, 256> maskToSprite;

    bool hasNeighbor(
        int gridX, int gridY,
        const Scene& scene,
        const std::string& autotileGroup, int layer = 0) const;
};