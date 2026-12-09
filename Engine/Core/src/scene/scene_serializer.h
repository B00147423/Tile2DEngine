#pragma once
#include <string>
#include <fstream>
#include "scene/scene.h"
#include <nlohmann/json.hpp>
#include <iostream>
#include "physics/physics_serialization.h"
using json = nlohmann::json;
class SceneSerializer {
public:

    static bool saveJSON(const Scene& scene, const std::string& path);
    static bool loadJSON(Scene& scene, const std::string& path);
    static bool saveBinary(const Scene& scene, const std::string& path);
    static bool loadBinary(Scene& scene, const std::string& path);

private:
    static bool loadJSONImpl(Scene& scene, const std::string& path);
    static bool loadBinaryImpl(Scene& scene, const std::string& path);
    static void writeString(std::ofstream& out, const std::string& s);
    static void writeFloat(std::ofstream& out, float f);
    static void writeInt(std::ofstream& out, int i);
    static std::string readString(std::ifstream& in);
    static float readFloat(std::ifstream& in);
    static int readInt(std::ifstream& in);

    static void writeTerrainCell( std::ofstream& out, const TerrainCell& cell );
    static bool readTerrainCell( std::ifstream& in, TerrainCell& cell, int version);
};
