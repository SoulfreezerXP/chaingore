#pragma once

#include <cstdint>
#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <optional>

#include "chaingore/debris.h"
#include "chaingore/destructible.h"
#include "engine/game/collidable_model_entity.h"
#include "engine/game/level.h"

namespace chaingore
{
  // Use solid shapes when present. Loose objects can be cut without ever
  // obstructing the player. Camera cutaways never change either behaviour.
  class Breakable : public engine::game::CollidableModelEntity,
                    public Destructible
  {
  public:
    Breakable( std::shared_ptr< const engine::game::Model > model,
               FragmentKind kind );

    [[nodiscard]] auto trace( glm::vec3 base, glm::vec3 tip,
                              float radius ) const
        -> std::optional< Contact > override;
    auto cut( Contact hit, glm::vec3 attacker, std::uint64_t swingId,
              Debris& debris ) -> void override;

    auto advanceBreaks( engine::game::Level&, Destruction&, float )
        -> bool override
    {
      return false;
    }

  protected:
    auto sever() -> void;

  private:
    FragmentKind m_kind;
    bool m_severed{};
  };
}  // namespace chaingore
