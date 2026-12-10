#pragma once
#include "animation.h"
#include <string>
#include <unordered_map>
#include <memory>
namespace Animation
{
    struct AnimationClip
    {
        std::string name;
        std::string texturePath;

        std::vector<AnimationFrame> frames;

        float frameDuration = 0.1f;

        AnimationType type = AnimationType::REPEATING;


    };

    struct AnimationSet
    {
        std::string defaultClip;

        std::unordered_map<std::string, std::shared_ptr<const AnimationClip>> clips;
    };


}