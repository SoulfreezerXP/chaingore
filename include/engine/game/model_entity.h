#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <string_view>
#include <vector>

#include "engine/game/entity.h"
#include "engine/game/entity_state.h"
#include "engine/game/trigger_message.h"

namespace engine::game
{
  struct TransformStep;
  struct Model;
  class ModelEntity : public Entity
  {
  public:
    explicit ModelEntity( std::shared_ptr< const Model > model,
                          TransformState transform = {},
                          const std::optional< AnimationState >& animation = {},
                          PhysicsState physics = {},
                          AppearanceState appearance = {} );

    // Prepare an independent snapshot when shapes need instance attributes.
    // Pass it to the constructor with the same model.
    [[nodiscard]] static auto initialState(
        const Model& model,
        const std::optional< AnimationState >& animation = {} ) -> EntityState;
    ModelEntity( std::shared_ptr< const Model > model, EntityState initial );

    [[nodiscard]] auto getBoneIdByName( std::string_view name ) const
        -> std::uint32_t;
    [[nodiscard]] auto getAnimationIdByName( std::string_view name ) const
        -> std::uint32_t;
    [[nodiscard]] auto getCollisionShapeIdByName( std::string_view name ) const
        -> CollisionShapeId;

  protected:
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

    auto draw( DrawInterface& renderer, const RenderStates& states ) const
        -> void override;

  private:
    friend class Level;
    friend class LevelRegistry;
    auto appendBonePath( std::vector< TransformStep >& path, std::uint32_t bone,
                         const EntityState& from, const EntityState& to ) const
        -> void;
    const std::shared_ptr< const Model > m_model;
  };
}  // namespace engine::game
