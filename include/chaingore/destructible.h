#pragma once

#include <cstdint>
#include <glm/ext/vector_float3.hpp>
#include <optional>
#include <vector>

namespace engine::game
{
  class Level;
  class SoundManagerInterface;
}  // namespace engine::game

namespace chaingore
{
  // Optional damage capability. Movement collision is defined independently.
  class Destructible
  {
  public:
    struct Contact
    {
      float m_fraction;  // Distance along the segment, in [0, 1].
      glm::vec3 m_localPoint;
    };

    virtual ~Destructible() = default;
    [[nodiscard]] virtual auto trace( glm::vec3 base, glm::vec3 tip,
                                      float radius ) const
        -> std::optional< Contact > = 0;
    virtual auto cut( Contact hit, glm::vec3 attacker, std::uint64_t swingId,
                      engine::game::SoundManagerInterface& soundManager )
        -> void = 0;
    virtual auto advanceBreaks(
        engine::game::Level& level,
        engine::game::SoundManagerInterface& soundManager, float dt )
        -> void = 0;
  };

  // Level-owned targets. Resolve the nearest remaining surface before
  // applying damage, regardless of the order in which the level was built.
  class Destruction
  {
  public:
    auto add( Destructible& target ) -> void;
    auto beginSwing() -> void;
    auto sweep( glm::vec3 base, glm::vec3 tip, glm::vec3 attacker,
                engine::game::SoundManagerInterface& soundManager ) -> void;
    auto advanceBreaks( engine::game::Level& level,
                        engine::game::SoundManagerInterface& soundManager,
                        float dt ) -> void;

  private:
    std::vector< Destructible* > m_targets;
    std::uint64_t m_swingId{};
    glm::vec3 m_previousBase{}, m_previousTip{};
    bool m_hasPreviousBlade{};
  };
}  // namespace chaingore
