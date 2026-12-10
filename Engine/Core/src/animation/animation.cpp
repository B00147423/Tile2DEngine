#include "animation.h"
#include <cmath>

namespace Animation
{
	//constructor for Animation class
    Animation::Animation(const std::vector<AnimationFrame>& frames, float frameDuration, AnimationType type)
        : Animation(std::make_shared<const std::vector<AnimationFrame>>(frames), frameDuration, type)
    {
    }

    Animation::Animation(std::shared_ptr<const std::vector<AnimationFrame>> frames, float frameDuration, AnimationType type)
        : frames(frames), type(type)
    {
        SetFrameDuration(frameDuration);
    }

    void Animation::Update(float deltaTime)
    {
        if (!playing || finished || !IsValid()) return;

        if (!std::isfinite(deltaTime) || deltaTime <= 0.0f)  return;

        elapsedTime += deltaTime;

        while (elapsedTime >= frameDuration)
        {
            elapsedTime -= frameDuration;

            if (currentFrame + 1 < frames->size())
            {
                ++currentFrame;
            }
            else if (type == AnimationType::REPEATING)
            {
                currentFrame = 0;
            }
            else
            {
                finished = true;
                playing = false;
                elapsedTime = 0.0f;
                break;
            }
        }
    }

    void Animation::Reset()
    {
        currentFrame = 0;
        elapsedTime = 0.0f;
        finished = false;
    }

    void Animation::Play()
    {
        if (!IsValid()) return;

        if (finished)
            Reset();

        playing = true;
    }

    void Animation::Pause()
    {
        playing = false;
    }

    void Animation::Stop()
    {
        Reset();
        playing = false;
    }

    bool Animation::IsFinished() const
    {
        return finished;
    }

    bool Animation::IsPlaying() const
    {
        return playing && !finished && IsValid();
    }

    bool Animation::IsValid() const
    {
        if (!frames || frames->empty())
            return false;

        for (const auto& frame : *frames)
        {
            if (frame.width <= 0 || frame.height <= 0)
                return false;
        }

        return true;
    }

    AnimationFrame Animation::GetFrame() const
    {
        if (!frames || frames->empty())
            return {};

        return (*frames)[currentFrame];
    }

    std::size_t Animation::GetCurrentFrame() const
    {
        return currentFrame;
    }

    void Animation::SetFrameDuration(float duration)
    {
        if (std::isfinite(duration) && duration > 0.0f)
        {
            frameDuration = duration;
        }
    }
}