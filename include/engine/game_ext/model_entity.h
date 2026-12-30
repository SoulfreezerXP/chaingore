#pragma once

#include <memory>
#include <optional>

#include "engine/game_ext/entity.h"
#include "engine/game_ext/entity_state.h"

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

  protected:
    // Advances the selected clip and synchronizes its local geometry.
    // Overrides choose the clip in next before calling this base method.
    auto update( double deltaTime, const Level& level, EntityState& next )
        -> void override;

    auto draw( SceneRenderer& renderer, const RenderStates& states ) const
        -> void override;

  private:
    const std::shared_ptr< const game::Model > m_model;
  };
}  // namespace engine::game_ext
