#pragma once

#include <vector>
#include <cstddef>
#include <memory>
#include <string>

namespace Animation
{
    enum class AnimationType
    {
        REPEATING,
        ONESHOT
    };

    struct AnimationFrame
    {
        int x = 0;
        int y = 0;
        int width = 0;
        int height = 0;


        bool operator==(const AnimationFrame&) const = default;
    };


    struct RuntimeAnimationFrame
    {
        std::string texturePath;

        AnimationFrame frame;

        bool operator==(const RuntimeAnimationFrame&) const = default;
    };

    class Animation
    {
    public:
        Animation() = default;
        Animation(const std::vector<AnimationFrame>& frames, float frameDuration, AnimationType type);
        Animation(std::shared_ptr<const std::vector<AnimationFrame>> frames, float frameDuration, AnimationType type);
        void Update(float deltaTime);
        void Reset();
        void Play();
        void Pause();
        void Stop();

        bool IsFinished() const;
        bool IsPlaying() const;
        bool IsValid() const;

        AnimationFrame GetFrame() const;
        std::size_t GetCurrentFrame() const;

        void SetFrameDuration(float duration);

    private:
        std::shared_ptr<const std::vector<AnimationFrame>> frames;

        std::size_t currentFrame = 0;

        float frameDuration = 0.1f;
        float elapsedTime = 0.0f;

        bool playing = true;
        bool finished = false;

        AnimationType type = AnimationType::REPEATING;
    };
}