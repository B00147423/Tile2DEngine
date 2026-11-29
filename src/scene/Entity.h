#pragma once
#include <string>

struct Entity {
    bool operator==(const Entity&) const = default;

    int id = 0;
    std::string type = "";
    int gridX = 0;   // Grid coordinate (column)
    int gridY = 0;   // Grid coordinate (row)
    int width = 1;   // Width in cells (default 1 cell)
    int height = 1;  // Height in cells (default 1 cell)
    int layer = 0;
    // Old maps keep their original placement; new objects can anchor by base.
    bool baseCentered = false;
};

inline bool entityDrawsBefore(const Entity& a, const Entity& b) {
    if (a.layer != b.layer) return a.layer < b.layer;
    // Higher rows are farther away: draw them before objects below them.
    if (a.gridY != b.gridY) return a.gridY > b.gridY;
    return a.gridX < b.gridX;
}

