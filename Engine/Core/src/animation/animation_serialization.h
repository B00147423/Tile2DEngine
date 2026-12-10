#pragma once

#include "animation_clip.h"
#include <nlohmann/json.hpp>

namespace Animation
{
    inline nlohmann::json Serialize(const AnimationSet& set)
    {
        nlohmann::json data;

        data["defaultClip"] = set.defaultClip;
        data["clips"] = nlohmann::json::array();

        for (const auto& [name, clip] : set.clips)
        {
            if (!clip)
                continue;

            nlohmann::json frames = nlohmann::json::array();

            for (const auto& frame : clip->frames)
            {
                frames.push_back({
                    { "x", frame.x },
                    { "y", frame.y },
                    { "width", frame.width },
                    { "height", frame.height }
                    });
            }

            data["clips"].push_back({
                { "name", name },
                { "texturePath", clip->texturePath },
                { "frameDuration", clip->frameDuration },
                { "type", static_cast<int>(clip->type) },
                { "frames", frames }
                });
        }

        return data;
    }

    inline AnimationSet Deserialize(const nlohmann::json& data)
    {
        AnimationSet set;

        set.defaultClip = data.value("defaultClip", std::string{});

        for (const auto& item : data.at("clips"))
        {
            AnimationClip clip;

            clip.name = item.at("name").get<std::string>();
            clip.texturePath = item.at("texturePath").get<std::string>();
            clip.frameDuration = item.value("frameDuration", 0.1f);

            const int type = item.value("type", 0);

            if (type != 0 && type != 1)
                continue;

            clip.type = static_cast<AnimationType>(type);

            for (const auto& frame : item.at("frames"))
            {
                clip.frames.push_back({
                    frame.at("x").get<int>(),
                    frame.at("y").get<int>(),
                    frame.at("width").get<int>(),
                    frame.at("height").get<int>()
                    });
            }

            if (!clip.name.empty())
            {
                const std::string name = clip.name;
                set.clips[name] = std::make_shared<const AnimationClip>(std::move(clip));
            }
        }

        return set;
    }
}