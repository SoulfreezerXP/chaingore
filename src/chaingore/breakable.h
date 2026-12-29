#pragma once

#include <cstdint>
#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <optional>

#include "chaingore/debris.h"
#include "chaingore/destructible.h"
#include "engine/game/level.h"
#include "engine/game/model_entity.h"

namespace chaingore
{
  inline constexpr float lowPropReach = 1.36F;

  [[nodiscard]] auto traceScenery(
      const engine::game::Entity& body, glm::vec3 base,
      glm::vec3 tip, float radius, float minimumTop = 0.F )
      -> std::optional< Destructible::Contact >;

  // Cuts use the collision mesh even for passable or visually hidden objects.
  class Breakable : public engine::game::ModelEntity,
                    public Destructible
  {
  public:
    Breakable( std::shared_ptr< const engine::game::Model > model,
               FragmentKind kind, Debris::Shards shards = {} );

    [[nodiscard]] auto trace( const Cut& cut ) const
        -> std::optional< Contact > override;
    auto shatter( glm::vec3 point, Debris& debris ) -> bool;
    auto cut( Contact hit, glm::vec3 attacker, std::uint64_t swingId,
              Debris& debris ) -> void override;

    auto advanceBreaks( engine::game::Level&, Destruction&, float )
        -> bool override
    {
      return false;
    }

  protected:
    auto sever() -> void;
    [[nodiscard]] auto shards() const -> const Debris::Shards&
    {
      return m_shards;
    }

  private:
    FragmentKind m_kind;
    Debris::Shards m_shards;
    bool m_severed{};
  };
}  // namespace chaingore
