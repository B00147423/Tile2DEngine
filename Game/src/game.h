#pragma once
#include "scene/scene_player.h"

// Game rules extend shared scene playback without entering Core or the editor.
class Game : public ScenePlayer {
public:
    using ScenePlayer::ScenePlayer;
    void update(float deltaSeconds);
};
