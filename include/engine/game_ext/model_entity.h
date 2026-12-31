#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <string_view>
#include <vector>

#include "engine/game_ext/entity.h"
#include "engine/game_ext/entity_state.h"
#include "engine/game_ext/trigger_message.h"

namespace engine::game
{
  struct Model;
}

namespace engine::game_ext
{
  class ModelEntity : public Entity
  {
  public:
    explicit ModelEntity( std::shared_ptr< const game::Model > model,
                          TransformState transform = {},
                          const std::optional< AnimationState >& animation = {},
                          PhysicsState physics = {},
                          AppearanceState appearance = {} );

    // Prepare an independent snapshot when shapes need instance attributes.
    // Pass it to the constructor with the same model.
    [[nodiscard]] static auto initialState(
        const game::Model& model,
        const std::optional< AnimationState >& animation = {} ) -> EntityState;
    ModelEntity( std::shared_ptr< const game::Model > model,
                 EntityState initial );

    [[nodiscard]] auto getBoneIdByName( std::string_view name ) const
        -> std::uint32_t;
    [[nodiscard]] auto getAnimationIdByName( std::string_view name ) const
        -> std::uint32_t;
    [[nodiscard]] auto getCollisionShapeIdByName( std::string_view name ) const
        -> CollisionShapeId;

  protected:
    // Append before update(). Resolve the carried model's local shape names
    // once, at attachment time, into IDs in the owner's collision mesh.
    [[nodiscard]] static auto getCollisionShapeIdByName(
        const AttachmentState& attachment, std::string_view name )
        -> CollisionShapeId;
    [[nodiscard]] static auto attachModel(
        UpdateState& newState, std::uint32_t bone,
        std::shared_ptr< const game::Model > model,
        CollisionShapeAttributes attributes,
        std::optional< AnimationState > animation = {} )
        -> const AttachmentState&;

    [[nodiscard]] auto animationDuration( std::uint32_t clip ) const -> float;
    // Re-selecting the same clip changes speed without restarting playback.
    auto setAnimation( UpdateState& newState, std::uint32_t animationId,
                       float speed = 1.F, float blendSeconds = 0.F ) const
        -> void;
    // A one-shot clip replaces only its keyed channels. The base loop
    // continues at its own speed and can change during playback.
    auto playOverlay( UpdateState& newState, std::uint32_t animationId,
                      float fadeSeconds ) const -> void;

    // Advances the selected clip and synchronizes its local geometry.
    // Overrides choose the clip in newState before calling this base method.
    auto update( double deltaTime, const Level& level,
                 const EntityState& oldState, UpdateState& newState )
        -> void override;

    auto draw( SceneRenderer& renderer, const RenderStates& states ) const
        -> void override;

  private:
    friend class Level;
    friend class LevelRegistry;
    const std::shared_ptr< const game::Model > m_model;
    // RenderState borrows these transforms until the next tick. Compose them
    // from the two published poses, after the solver has moved the carrier.
    struct AttachmentTransforms
    {
      TransformState m_previous, m_current;
    };
    mutable std::vector< AttachmentTransforms > m_attachmentTransforms;
  };
}  // namespace engine::game_ext
