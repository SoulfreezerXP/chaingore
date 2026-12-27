#pragma once

#include <cstdint>
#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <optional>

#include "chaingore/debris.h"
#include "chaingore/destructible.h"
#include "engine/game/collidable_model_entity.h"
#include "engine/game/level.h"
#include "engine/game/model.h"

namespace chaingore
{
  class Player;

  class Shambler final : public engine::game::CollidableModelEntity,
                         public Destructible
  {
  public:
    Shambler( std::shared_ptr< const engine::game::Model > model,
              std::shared_ptr< const engine::game::Model > canvas,
              const Player& player, glm::vec3 home, glm::vec3 destination,
              float pace );
    auto update( double deltaTime ) -> void override;
    [[nodiscard]] auto trace( glm::vec3 base, glm::vec3 tip,
                              float radius ) const
        -> std::optional< Contact > override;
    auto cut( Contact hit, glm::vec3 attacker, std::uint64_t swingId,
              Debris& debris ) -> void override;
    auto advanceBreaks( engine::game::Level& level, Destruction& destruction,
                        float dt ) -> bool override;

  private:
    std::shared_ptr< const engine::game::Model > m_canvas;
    const Player& m_player;
    glm::vec3 m_home;
    glm::vec3 m_destination;
    float m_pace;
    float m_detourTime{};
    float m_detourYaw{};
    float m_fallTime{};
    bool m_approaching{};
  };
}  // namespace chaingore
