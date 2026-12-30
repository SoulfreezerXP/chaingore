#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <string_view>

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
    // Re-selecting the same clip changes speed without restarting playback.
    auto setAnimation( EntityState& next, std::uint32_t animationId,
                       float speed = 1.F ) const -> void;

    // Advances the selected clip and synchronizes its local geometry.
    // Overrides choose the clip in next before calling this base method.
    auto update( double deltaTime, const Level& level, const EntityState& old,
                 EntityState& next ) -> void override;

    auto draw( SceneRenderer& renderer, const RenderStates& states ) const
        -> void override;

  private:
    const std::shared_ptr< const game::Model > m_model;
  };
}  // namespace engine::game_ext
