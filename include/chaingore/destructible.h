#pragma once

#include <array>
#include <cstdint>
#include <glm/ext/vector_float3.hpp>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "chaingore/debris.h"
#include "engine/game/collision_mesh.h"

namespace engine::game
{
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
      std::string_view m_sourceCollisionShapeName{};
      std::string_view m_targetCollisionShapeName{};
    };

    struct Cut
    {
      glm::vec3 m_start;
      glm::vec3 m_end;
      float m_radius;
      // Empty for the clearance check between the actor and the blade.
      std::span< const engine::game::CollisionBox > m_edge;
    };

    virtual ~Destructible() = default;
    [[nodiscard]] virtual auto trace( const Cut& cut ) const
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
      m_targets.push_back( { .m_target = &target, .m_body = &target } );
    }

    // Stone stops the blade without acquiring a damage capability.
    auto addStone( const engine::game::Entity& stone ) -> void;
    auto beginSwing() -> void;
    using Blade = std::array< engine::game::CollisionBox, 2 >;
    auto sweep( const Blade& edge, glm::vec3 attacker, int damage,
                const LevelSounds& levelSounds ) -> void;
    auto breakPane( Breakable& pane, glm::vec3 point ) -> void;
    auto advanceBreaks( engine::game::Level& level, float dt,
                        const LevelSounds& sounds ) -> void;
    auto debris() -> Debris&;
    auto draw( engine::game::RenderSubmissionInterface& renderer ) const
        -> void;

  private:
    struct Target
    {
      Destructible* m_target;
      const engine::game::Entity* m_body;
    };
    std::vector< Target > m_targets;
    std::vector< const engine::game::Entity* > m_stones;
    std::vector< const engine::game::Entity* > m_nearbyStones;
    std::vector< Destructible* > m_nearby;
    std::vector< Destructible* > m_breaking;
    Debris m_debris;
    std::uint64_t m_swingId{};
    Blade m_previousBlade{};
    bool m_hasPreviousBlade{};
    bool m_playedContact{};
    bool m_playedFleshContact{};
    bool m_playedBreak{};
    bool m_glassBroken{};
    bool m_playedStoneImpact{};
  };
}  // namespace chaingore
