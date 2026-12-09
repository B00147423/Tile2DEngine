#include "autotile.h"



Autotile::Autotile() {
    maskToSprite.fill(-1);

    // Canonical blob masks follow the atlas order; the isolated tile is last.

    const std::array<int, 47> validMasks = {
        2, 8, 10, 11, 16, 18, 22, 24,
        26, 27, 30, 31, 64, 66, 72, 74,
        75, 80, 82, 86, 88, 90, 91, 94,
        95, 104, 106, 107, 120, 122, 123,
        126, 127, 208, 210, 214, 216, 218,
        219, 222, 223, 248, 250, 251,
        254, 255, 0
    };

    for (std::size_t i = 0; i < validMasks.size(); ++i) {
        maskToSprite[validMasks[i]] = static_cast<int>(i);
    }

}
int Autotile::getSpriteIndex(uint8_t mask) const {
	return maskToSprite[mask];
}

uint8_t Autotile::calculateMask(const std::array<bool, 8>& neighbors) const {
	uint8_t mask = 0;

    const bool n = neighbors[1];
    const bool w = neighbors[3];
    const bool e = neighbors[4];
    const bool s = neighbors[6];

	for (std::size_t i = 0; i < neighbors.size(); ++i) {

        if (!neighbors[i]) continue;

		// A diagonal connects only when both adjoining cardinal neighbors connect.

        switch (i) {
            case 0: // NW
                if (!n || !w) continue;
                break;

            case 2: // NE
                if (!n || !e) continue;
                break;

            case 5: // SW
                if (!s || !w) continue;
                break;

            case 7: // SE
                if (!s || !e) continue;
                break;
        }
		mask |= (1 << i);
	}
	return mask;

}

bool Autotile::hasNeighbor( int gridX,  int gridY, const Scene& scene, const std::string& autotileGroup, int layer) const
{
    const auto* cell = scene.terrainCell(
        gridX, gridY, layer
    );

    return cell &&
        AssetManager::AreAutotileGroupsConnected(
            autotileGroup,
            cell->autotileGroup
        );
}


std::array<bool, 8> Autotile::getNeighbors( int gridX, int gridY, const Scene& scene, const std::string& autotileGroup, int layer) const {

    std::array<bool, 8> neighbors{};

    const std::array<std::pair<int, int>, 8> offsets = { {
        { -1,  1 }, // NW
        { 0,  1 }, // N
        { 1,  1 }, // NE
        { -1,  0 }, // W
        { 1,  0 }, // E
        { -1, -1 }, // SW
        { 0, -1 }, // S
        { 1, -1 }  // SE
    } };

    for (std::size_t i = 0; i < offsets.size(); ++i) {
        const auto& [offsetX, offsetY] = offsets[i];

        neighbors[i] = hasNeighbor(
            gridX + offsetX,
            gridY + offsetY,
            scene,
            autotileGroup, layer
        );
    }

    return neighbors;
}
void Autotile::updateTile(int gridX, int gridY, Scene& scene, int layer) const {

    TerrainCell* cell = scene.terrainCell(gridX, gridY, layer);

    if (!cell) return;
    if (cell->autotileGroup.empty()) return;

    const auto neighbors = getNeighbors(
        gridX,
        gridY,
        scene,
        cell->autotileGroup, layer
    );

    const uint8_t mask = calculateMask(neighbors);

    cell->autotileSpriteIndex = getSpriteIndex(mask);
}

void Autotile::updateNeighbors(int gridX, int gridY, Scene& scene, int layer) const {

    for (int y = -1; y <= 1; ++y) {
        for (int x = -1; x <= 1; ++x) {

            updateTile(
                gridX + x,
                gridY + y,
                scene, layer
            );
        }
    }
}
