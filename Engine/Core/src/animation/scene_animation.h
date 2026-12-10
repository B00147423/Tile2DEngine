#pragma once

#include "animator.h"
#include "scene/scene.h"

namespace Animation
{
    class SceneAnimation
    {
    public:
        void Build(Scene& scene);
        void Update(Scene& scene, float deltaTime);
        void Clear();

        bool Play(int entityId, const std::string& name, bool restart = false);

        Animator* GetAnimator(int entityId);

    private:
        std::unordered_map<int, Animator> animators;
    };
}