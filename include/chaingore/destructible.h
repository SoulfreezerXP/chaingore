#pragma once

#include <cstdint>
#include <glm/ext/vector_float3.hpp>
#include <optional>
#include <vector>

#include "chaingore/debris.h"

namespace engine::game
{
  class CollidableModelEntity;
  class Entity;
  class Level;
}  // namespace engine::game

namespace chaingore
{
  class Breakable;
  class Destruction;
  class LevelSounds;

  // Optional damage capability. Movement collision is defined independently.
  class Destructible
  {
  public:
    enum class Impact : std::uint8_t
    {
      Solid,
      Soft,
      Flesh,
      Glass
    };

    struct Contact
    {
      float m_fraction;
      glm::vec3 m_localPoint;
      Impact m_impact{ Impact::Solid };
      glm::vec3 m_bladeTravel{};
      int m_damage{};
    };

    virtual ~Destructible() = default;
    [[nodiscard]] virtual auto trace( glm::vec3 base, glm::vec3 tip,
                                      float radius ) const
        -> std::optional< Contact > = 0;
    virtual auto cut( Contact hit, glm::vec3 attacker, std::uint64_t swingId,
                      Debris& debris ) -> void = 0;
    // Return true while a crack or fall still needs another simulation step.
    virtual auto advanceBreaks( engine::game::Level&, Destruction&, float )
        -> bool = 0;
  };

  // Non-owning references to targets in the active level.
  class Destruction
  {
  public:
    // A hit and its spatial bounds always refer to the same level object.
    auto add( auto& target ) -> void
    {
      registerTarget( target, target );
    }

    // Stone stops the blade without acquiring a damage capability.
    auto addStone( const engine::game::CollidableModelEntity& stone ) -> void;
    auto beginSwing() -> void;
    auto sweep( glm::vec3 base, glm::vec3 tip, glm::vec3 attacker, int damage,
                const LevelSounds& levelSounds ) -> void;
    auto breakPane( Breakable& pane, glm::vec3 point ) -> void;
    auto advanceBreaks( engine::game::Level& level, float dt,
                        const LevelSounds& sounds ) -> void;
    auto debris() -> Debris&;
    auto draw( engine::game::RenderSubmissionInterface& renderer ) const
        -> void;

  private:
    auto registerTarget( Destructible& target,
                         const engine::game::Entity& body ) -> void;

    struct Target
    {
      Destructible* m_target;
      const engine::game::Entity* m_body;
      float m_radius;
    };
    std::vector< Target > m_targets;
    std::vector< const engine::game::CollidableModelEntity* > m_stones;
    std::vector< const engine::game::CollidableModelEntity* > m_nearbyStones;
    std::vector< Destructible* > m_nearby;
    std::vector< Destructible* > m_breaking;
    Debris m_debris;
    std::uint64_t m_swingId{};
    glm::vec3 m_previousBase{}, m_previousTip{};
    bool m_hasPreviousBlade{};
    bool m_playedContact{};
    bool m_playedFleshContact{};
    bool m_playedBreak{};
    bool m_glassBroken{};
    bool m_playedStoneImpact{};
  };
}  // namespace chaingore
