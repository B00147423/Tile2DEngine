#pragma once
#include "animation_clip.h"
#include <unordered_map>

namespace Animation
{
    class Animator
    {
    public:
        void AddClip(std::shared_ptr<const AnimationClip> clip);
        bool Play(const std::string& name, bool restart = false);

        void Update(float deltaTime);
        void Pause();
        void Resume();
        void Stop();
        void Clear();

        bool HasClip(const std::string& name) const;
        bool IsFinished() const;
        bool IsPlaying() const;

        const std::string& GetCurrentAnimation() const;
        const AnimationClip* GetCurrentClip() const;
        AnimationFrame GetFrame() const;

    private:
        std::unordered_map<std::string, std::shared_ptr<const AnimationClip>> clips;

        Animation playback;
        std::string currentAnimation;
    };
}