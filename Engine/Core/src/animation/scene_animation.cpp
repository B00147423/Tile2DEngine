#include "scene_animation.h"
#include "assets/asset_manager.h"

namespace Animation
{
    void SceneAnimation::Build(Scene& scene)
    {
        Clear();

        for (auto& entity : scene.entities)
        {
            entity.runtimeAnimationFrame.reset();

            const auto* set = AssetManager::ResolveAnimations(entity.type);

            if (!set || set->clips.empty())
                continue;

            Animator animator;

            for (const auto& [name, clip] : set->clips)
            {
                if (clip && AssetManager::IsAnimationClipValid(entity.type, *clip))
                    animator.AddClip(clip);
            }

            if (!set->defaultClip.empty())
                animator.Play(set->defaultClip);

            animators.emplace(entity.id, std::move(animator));
        }

        Update(scene, 0.0f);
    }

    void SceneAnimation::Update(Scene& scene, float deltaTime)
    {
        for (auto& entity : scene.entities)
        {
            auto* animator = GetAnimator(entity.id);

            if (!animator)
            {
                entity.runtimeAnimationFrame.reset();
                continue;
            }

            animator->Update(deltaTime);

            const auto* clip = animator->GetCurrentClip();

            if (!clip)
            {
                entity.runtimeAnimationFrame.reset();
                continue;
            }

            entity.runtimeAnimationFrame = RuntimeAnimationFrame{
                clip->texturePath,
                animator->GetFrame()
            };
        }
    }

    void SceneAnimation::Clear()
    {
        animators.clear();
    }

    bool SceneAnimation::Play(int entityId, const std::string& name, bool restart)
    {
        auto* animator = GetAnimator(entityId);

        if (!animator)
            return false;

        return animator->Play(name, restart);
    }

    Animator* SceneAnimation::GetAnimator(int entityId)
    {
        const auto found = animators.find(entityId);

        if (found == animators.end())
            return nullptr;

        return &found->second;
    }
}