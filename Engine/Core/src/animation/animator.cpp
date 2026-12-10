#include "animator.h"
#include <cmath>

namespace Animation
{
    void Animator::AddClip(std::shared_ptr<const AnimationClip> clip)
    {
        if (!clip || clip->name.empty() || clip->texturePath.empty() || clip->frames.empty())
            return;

        if (!std::isfinite(clip->frameDuration) || clip->frameDuration <= 0.0f)
            return;

        for (const auto& frame : clip->frames)
        {
            if (frame.x < 0 || frame.y < 0 || frame.width <= 0 || frame.height <= 0)
                return;
        }

        clips[clip->name] = clip;
    }

    bool Animator::Play(const std::string& name, bool restart)
    {
        const auto found = clips.find(name);

        if (found == clips.end())
            return false;

        if (currentAnimation == name && !restart)
            return true;

        const auto& clip = found->second;

        auto frames = std::shared_ptr<const std::vector<AnimationFrame>>(clip, &clip->frames);

        playback = Animation(frames, clip->frameDuration, clip->type);

        currentAnimation = name;

        playback.Play();

        return true;
    }

    const AnimationClip* Animator::GetCurrentClip() const
    {
        const auto found = clips.find(currentAnimation);

        if (found == clips.end())
            return nullptr;

        return found->second.get();
    }

    void Animator::Update(float deltaTime)
    {
        playback.Update(deltaTime);
    }

    void Animator::Pause()
    {
        playback.Pause();
    }

    void Animator::Resume()
    {
        if (!currentAnimation.empty() && !playback.IsFinished())
            playback.Play();
    }

    void Animator::Stop()
    {
        playback.Stop();
        currentAnimation.clear();
    }

    void Animator::Clear()
    {
        Stop();
        clips.clear();
        playback = Animation{};
    }

    bool Animator::HasClip(const std::string& name) const
    {
        return clips.contains(name);
    }

    bool Animator::IsFinished() const
    {
        return playback.IsFinished();
    }

    bool Animator::IsPlaying() const
    {
        return playback.IsPlaying();
    }

    const std::string& Animator::GetCurrentAnimation() const
    {
        return currentAnimation;
    }


    AnimationFrame Animator::GetFrame() const
    {
        if (currentAnimation.empty())
            return {};

        return playback.GetFrame();
    }
}