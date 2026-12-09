#include "scene/scene_serializer.h"
#include <cmath>

namespace {
bool validTerrainLayout(const Scene& scene) {
    if (scene.grid.cols <= 0 || scene.grid.rows <= 0 ||
        static_cast<size_t>(scene.grid.cols) > Scene::maxTerrainCells / scene.terrainLayerCount() / scene.grid.rows)
        return false;
    const size_t count = static_cast<size_t>(scene.grid.cols) * scene.grid.rows;
    for (int layer = 0; layer < scene.terrainLayerCount(); ++layer)
        if (scene.getTerrainLayer(layer).size() != count) return false;
    return true;
}

json terrainCellJSON(const TerrainCell& cell) {
    return {{"type", static_cast<int>(cell.type)}, {"spriteName", cell.spriteName},
        {"autotileGroup", cell.autotileGroup}, {"autotileSpriteIndex", cell.autotileSpriteIndex},
        {"rotation", cell.rotation}, {"flipX", cell.flipX}, {"flipY", cell.flipY}};
}

TerrainCell terrainCellFromJSON(const json& data) {
    TerrainCell cell;
    cell.type = static_cast<TerrainType>(data.value("type", 0));
    cell.spriteName = data.value("spriteName", std::string{});
    cell.autotileGroup = data.value("autotileGroup", std::string{});
    cell.autotileSpriteIndex = data.value("autotileSpriteIndex", -1);
    cell.rotation = data.value("rotation", 0);
    cell.flipX = data.value("flipX", false);
    cell.flipY = data.value("flipY", false);
    return cell;
}
}

// --------------------------------------------------
// Save JSON: Saves a scene to disk in human-readable JSON format.
// Writes scene name, grid settings, and all entities (type, position, layer) to a JSON file.
// Useful for debugging and manual editing. Returns false on file write errors.
// --------------------------------------------------
bool SceneSerializer::saveJSON(const Scene& scene, const std::string& path)
{
    if (!validTerrainLayout(scene)) return false;

    json j;

    j["sceneName"] = scene.name;

    j["grid"] = {
        {"cellWidth", scene.grid.cellWidth},
        {"cellHeight", scene.grid.cellHeight},
        {"rows", scene.grid.rows},
        {"cols", scene.grid.cols}
    };

    j["gameViewWidth"] = scene.gameViewWidth;
    j["gameViewHeight"] = scene.gameViewHeight;

    j["entities"] = json::array();
    for (auto& e : scene.entities)
    {
        j["entities"].push_back({
            {"type", e.type},
            {"gridX", e.gridX},
            {"gridY", e.gridY},
            {"layer", e.layer},
            { "baseCentered", e.baseCentered },
            { "rotation", e.rotation },
            { "flipX", e.flipX },
            { "flipY", e.flipY }
            });

        if (e.physicsOverride.has_value())
        {
            j["entities"].back()["physicsOverride"] = Physics::Serialize(*e.physicsOverride);
        }
    }

    std::ofstream file(path);

    j["terrain"] = json::array();

    for (const TerrainCell& cell : scene.terrain)
        j["terrain"].push_back(terrainCellJSON(cell));
    j["additionalTerrainLayers"] = json::array();
    for (const auto& layer : scene.additionalTerrainLayers) {
        json cells = json::array();
        for (const auto& cell : layer) cells.push_back(terrainCellJSON(cell));
        j["additionalTerrainLayers"].push_back(std::move(cells));
    }

    if (!file.is_open()) {
        std::cerr << "Failed to open file for writing: " << path << "\n";
        return false;
    }

    file << j.dump(4);
    
    if (file.fail() || file.bad()) {
        std::cerr << "Error occurred while writing JSON file: " << path << "\n";
        return false;
    }

    file.close();
    return true;
}

// --------------------------------------------------
// Load JSON: Loads a scene from a JSON file.
// Reads scene name, grid settings, and entities from JSON. Returns false if file
// doesn't exist or is invalid. Used for debugging and human-readable scene files.
// --------------------------------------------------
bool SceneSerializer::loadJSONImpl(Scene& scene, const std::string& path)
{
    std::ifstream file(path);
    if (!file.is_open()) return false;

    json j;
    file >> j;

    scene.name = j.value("sceneName", "Untitled");

    scene.grid.cellWidth = j["grid"].value("cellWidth", 16.0f);
    scene.grid.cellHeight = j["grid"].value("cellHeight", 16.0f);
    scene.grid.rows = j["grid"].value("rows", 30);
    scene.grid.cols = j["grid"].value("cols", 30);

    // Load camera view size - use saved values if they exist, otherwise keep scene's current values
    if (j.contains("gameViewWidth")) {
        scene.gameViewWidth = j["gameViewWidth"];
    }
    if (j.contains("gameViewHeight")) {
        scene.gameViewHeight = j["gameViewHeight"];
    }

    scene.entities.clear();
    for (auto& e : j["entities"])
    {
        Entity ent;
		ent.id = scene.nextEntityId++;
        ent.type = e["type"];
        
        // Backward compatibility: check for old format (x, y) or new format (gridX, gridY)
        if (e.contains("gridX") && e.contains("gridY")) {
            // New format: grid coordinates
            ent.gridX = e["gridX"];
            ent.gridY = e["gridY"];
        } else if (e.contains("x") && e.contains("y")) {
            // Old format: world coordinates - convert to grid coordinates
            float oldX = e["x"];
            float oldY = e["y"];
            ent.gridX = static_cast<int>(std::floor(oldX / scene.grid.cellWidth));
            ent.gridY = static_cast<int>(std::floor(oldY / scene.grid.cellHeight));
        } else {
            // Default to (0, 0) if neither format is found
            ent.gridX = 0;
            ent.gridY = 0;
        }
        
        ent.layer = e["layer"];
        ent.baseCentered = e.value("baseCentered", false);
        ent.rotation = e.value("rotation", 0);
        ent.flipX = e.value("flipX", false);
        ent.flipY = e.value("flipY", false);

        if (e.contains("physicsOverride"))
        {
            ent.physicsOverride = Physics::Deserialize(e.at("physicsOverride"));
        }

        scene.entities.push_back(ent);

    }
    if (scene.grid.cols <= 0 || scene.grid.rows <= 0 ||
        static_cast<size_t>(scene.grid.cols) > 4'000'000u / scene.grid.rows) return false;
    const int count = scene.grid.cols * scene.grid.rows;

    if (scene.grid.cols <= 0 ||
        scene.grid.rows <= 0 ||
        count <= 0) {
        return false;
    }

    scene.terrain.assign(count, TerrainCell{});

    if (j.contains("terrain")) {
        if (!j["terrain"].is_array() ||
            j["terrain"].size() != static_cast<size_t>(count)) {
            return false;
        }

        for (int i = 0; i < count; ++i)
            scene.terrain[i] = terrainCellFromJSON(j["terrain"][i]);
    }
    scene.additionalTerrainLayers.clear();
    if (j.contains("additionalTerrainLayers")) {
        const auto& layers = j["additionalTerrainLayers"];
        if (!layers.is_array() || static_cast<size_t>(count) > Scene::maxTerrainCells / (layers.size() + 1)) return false;
        for (const auto& cells : layers) {
            if (!cells.is_array() || cells.size() != static_cast<size_t>(count)) return false;
            std::vector<TerrainCell> layer;
            layer.reserve(count);
            for (const auto& cell : cells) layer.push_back(terrainCellFromJSON(cell));
            scene.additionalTerrainLayers.push_back(std::move(layer));
        }
    }
    return true;
}


/**
 * Write string: Helper function for binary serialization.
 * Writes a string length (uint32_t) followed by the string data itself.
 * Used internally by saveBinary() to write entity types and scene names.
 */
void SceneSerializer::writeString(std::ofstream& out, const std::string& s)
{
    uint32_t len = (uint32_t)s.size();
    out.write((char*)&len, sizeof(len));
    out.write(s.data(), len);
}

/**
 * Write float: Helper function for binary serialization.
 * Writes a single float value directly to the binary stream.
 * Used for writing entity positions and grid cell dimensions.
 */
void SceneSerializer::writeFloat(std::ofstream& out, float f)
{
    out.write((char*)&f, sizeof(float));
}

/**
 * Write int: Helper function for binary serialization.
 * Writes a single integer value directly to the binary stream.
 * Used for writing entity counts, layers, grid dimensions, and version numbers.
 */
void SceneSerializer::writeInt(std::ofstream& out, int i)
{
    out.write((char*)&i, sizeof(int));
}

// --------------------------------------------------
// Read string: Helper function for binary deserialization.
// Reads a string length (uint32_t) then reads that many characters.
// Used internally by loadBinary() to read entity types and scene names.
// --------------------------------------------------
std::string SceneSerializer::readString(std::ifstream& in)
{
    uint32_t len = 0;
    in.read((char*)&len, sizeof(len));

    if (!in || len > 1'000'000) {
        in.setstate(std::ios::failbit);
        return {};
    }
    std::string s(len, '\0');
    if (len) in.read(s.data(), len);
    return s;
}

/**
 * Read float: Helper function for binary deserialization.
 * Reads a single float value directly from the binary stream.
 * Used for reading entity positions and grid cell dimensions.
 */
float SceneSerializer::readFloat(std::ifstream& in)
{
    float f = 0;
    in.read((char*)&f, sizeof(float));
    return f;
}

/**
 * Read int: Helper function for binary deserialization.
 * Reads a single integer value directly from the binary stream.
 * Used for reading entity counts, layers, grid dimensions, and version numbers.
 */
int SceneSerializer::readInt(std::ifstream& in)
{
    int v = 0;
    in.read((char*)&v, sizeof(int));
    return v;
}

void SceneSerializer::writeTerrainCell(
    std::ofstream& out,
    const TerrainCell& cell)
{
    writeInt(out, static_cast<int>(cell.type));
    writeString(out, cell.spriteName);
    writeString(out, cell.autotileGroup);
    writeInt(out, cell.autotileSpriteIndex);
    writeInt(out, cell.rotation);
    writeInt(out, cell.flipX ? 1 : 0);
    writeInt(out, cell.flipY ? 1 : 0);
}

bool SceneSerializer::readTerrainCell(std::ifstream& in, TerrainCell& cell, int version)
{
    cell = TerrainCell{};

    cell.type = static_cast<TerrainType>(readInt(in));
    cell.spriteName = readString(in);

    if (version >= 8) {
        cell.autotileGroup = readString(in);
        cell.autotileSpriteIndex = readInt(in);
    }

    if (version >= 9) {
        cell.rotation = readInt(in);
        cell.flipX = readInt(in) != 0;
        cell.flipY = readInt(in) != 0;
    }

    // Preserve compatibility with version 6.
    if (version == 6 && !readString(in).empty())
        return false;

    return static_cast<bool>(in);
}
// --------------------------------------------------
// Save binary: Saves a scene to disk in fast binary format.
// Writes a version number, scene name, grid settings, and all entities in binary format.
// Much faster than JSON for loading. Used for runtime scene files (.map extension).
// Returns false on file write errors.
// --------------------------------------------------
bool SceneSerializer::saveBinary(const Scene& scene, const std::string& path)
{
    if (!validTerrainLayout(scene)) return false;

    std::ofstream out(path, std::ios::binary);
    if (!out.is_open()) {
        std::cerr << "Failed to open file for writing: " << path << "\n";
        return false;
    }

    // Version number - allows future changes
    // Version 2: Added gameViewWidth and gameViewHeight
    // Version 3: Changed entity positions from world coordinates (float) to grid coordinates (int)
    // Version 5: Per-object base-centred placement.
    // Version 7 returns to ordinary sprite-backed terrain cells.
    // Version 8 adds autotile group and variant to terrain cells.
    // Version 9: rotation/flips. Version 10: additional terrain layers.
    int version = 11;
    writeInt(out, version);

    writeString(out, scene.name);

    writeFloat(out, scene.grid.cellWidth);
    writeFloat(out, scene.grid.cellHeight);
    writeInt(out, scene.grid.rows);
    writeInt(out, scene.grid.cols);

    // Version 2: Save camera view size
    writeFloat(out, scene.gameViewWidth);
    writeFloat(out, scene.gameViewHeight);

    writeInt(out, (int)scene.entities.size());
    for (auto& e : scene.entities) {
        writeString(out, e.type);
        writeInt(out, e.gridX);
        writeInt(out, e.gridY);
        writeInt(out, e.layer);
        writeInt(out, e.baseCentered ? 1 : 0);
        writeInt(out, e.rotation);
        writeInt(out, e.flipX ? 1 : 0);
        writeInt(out, e.flipY ? 1 : 0);
        writeInt(out, e.physicsOverride.has_value() ? 1 : 0);

        if (e.physicsOverride.has_value())
        {
            writeString(out, Physics::Serialize(*e.physicsOverride).dump());
        }
    }
    writeInt(out, static_cast<int>(scene.terrain.size()));

    for (const TerrainCell& cell : scene.terrain) {
        writeTerrainCell(out, cell);
    }

    writeInt( out,static_cast<int>(scene.additionalTerrainLayers.size()));

    for (const auto& layer : scene.additionalTerrainLayers) {

        writeInt(out, static_cast<int>(layer.size()));

        for (const auto& cell : layer) {
            writeTerrainCell(out, cell);
        }
    }
    // Check if write operations succeeded
    if (out.fail() || out.bad()) {
        std::cerr << "Error occurred while writing binary file: " << path << "\n";
        return false;
    }

    out.close();
    return true;
}

// --------------------------------------------------
// Load binary: Loads a scene from a binary file.
// Reads version number (for future compatibility), scene name, grid settings, and entities.
// Much faster than JSON. Returns false if file doesn't exist, version mismatch, or read errors.
// This is the primary loading method for runtime.
// --------------------------------------------------
bool SceneSerializer::loadBinaryImpl(Scene& scene, const std::string& path)
{
    std::ifstream in(path, std::ios::binary);
    if (!in.is_open()) return false;

    int version = readInt(in);
    if (version < 1 || version > 11) {
        return false; // future proofing - only support versions 1, 2, and 3
    }

    scene.name = readString(in);

    scene.grid.cellWidth = readFloat(in);
    scene.grid.cellHeight = readFloat(in);
    scene.grid.rows = readInt(in);
    scene.grid.cols = readInt(in);

    // Version 2: Load camera view size from saved file
    if (version >= 2) {
        scene.gameViewWidth = readFloat(in);
        scene.gameViewHeight = readFloat(in);
    } else {
        // Version 1 files don't have these fields - use defaults
        // (preserving would keep potentially wrong values from previous scene)
        scene.gameViewWidth = 2000.0f;
        scene.gameViewHeight = 720.0f;
    }

    int entityCount = readInt(in);
    if (!in || entityCount < 0 || entityCount > 4'000'000) return false;
    scene.entities.clear();
    scene.entities.reserve(entityCount);

    for (int i = 0; i < entityCount; i++) {
        Entity e;
        e.type = readString(in);
		e.id = scene.nextEntityId++;
        // Version 3: Grid coordinates (int gridX, int gridY)
        // Version 1-2: World coordinates (float x, float y)
        if (version >= 3) {
            // New format: grid coordinates
            e.gridX = readInt(in);
            e.gridY = readInt(in);
        } else {
            // Old format: world coordinates - convert to grid coordinates
            float oldX = readFloat(in);
            float oldY = readFloat(in);
            // Convert world coordinates to grid coordinates using the loaded cell size
            e.gridX = static_cast<int>(std::floor(oldX / scene.grid.cellWidth));
            e.gridY = static_cast<int>(std::floor(oldY / scene.grid.cellHeight));
        }
        
        e.layer = readInt(in);
        e.baseCentered = version >= 5 ? readInt(in) != 0 : false;

        if (version >= 9) {
            e.rotation = readInt(in);
            e.flipX = readInt(in) != 0;
            e.flipY = readInt(in) != 0;
        }
        if (version >= 11)
        {
            const bool hasOverride = readInt(in) != 0;

            if (hasOverride)
            {
                const std::string data = readString(in);
                e.physicsOverride = Physics::Deserialize(json::parse(data));
            }
        }

        scene.entities.push_back(e);
    }
    if (scene.grid.cols <= 0 || scene.grid.rows <= 0 ||
        static_cast<size_t>(scene.grid.cols) > 4'000'000u / scene.grid.rows) return false;
    const int expectedCount = scene.grid.cols * scene.grid.rows;

    if (scene.grid.cols <= 0 ||
        scene.grid.rows <= 0 ||
        expectedCount <= 0) {
        return false;
    }

    scene.terrain.clear();
    scene.terrain.resize(expectedCount);

    if (version >= 4) {

        const int terrainCount = readInt(in);

        if (!in || terrainCount != expectedCount)
            return false;

        for (TerrainCell& cell : scene.terrain) {

            if (!readTerrainCell(in, cell, version))
                return false;
        }
    }

    // Preserve compatibility with version 6.
    if (version == 6) {
        readString(in);

        if (!in)
            return false;
    }

    scene.additionalTerrainLayers.clear();

    if (version >= 10) {

        const int extraCount = readInt(in);

        if (!in || extraCount < 0 ||
            static_cast<size_t>(expectedCount) >
            Scene::maxTerrainCells /
            (static_cast<size_t>(extraCount) + 1))
            return false;

        for (int layerIndex = 0;layerIndex < extraCount; ++layerIndex) {

            const int count = readInt(in);

            if (!in || count != expectedCount) return false;

            std::vector<TerrainCell> layer(count);

            for (auto& cell : layer) {
                if (!readTerrainCell(in, cell, version))
                    return false;
            }

            scene.additionalTerrainLayers.push_back(
                std::move(layer)
            );
        }
    }

    if (!in)return false;

    return true;
}

bool SceneSerializer::loadJSON(Scene& scene, const std::string& path) {
    try {
        Scene loaded;
        if (!loadJSONImpl(loaded, path)) return false;
        scene = std::move(loaded);
        return true;
    } catch (const std::exception&) { return false; }
}

bool SceneSerializer::loadBinary(Scene& scene, const std::string& path) {
    try {
        Scene loaded;
        if (!loadBinaryImpl(loaded, path)) return false;
        scene = std::move(loaded);
        return true;
    } catch (const std::exception&) { return false; }
}
