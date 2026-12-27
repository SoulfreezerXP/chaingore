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
      float fraction;  // Distance along the segment, in [0, 1].
      glm::vec3 localPoint;
    };

    virtual ~Destructible() = default;
    [[nodiscard]] virtual auto trace( glm::vec3 base, glm::vec3 tip,
                                      float radius ) const
        -> std::optional< Contact > = 0;
    virtual auto cut( Contact hit, glm::vec3 attacker, std::uint64_t swing,
                      engine::game::SoundManagerInterface& sounds ) -> void = 0;
    virtual auto advanceBreaks( engine::game::Level& level,
                                engine::game::SoundManagerInterface& sounds,
                                float dt ) -> void = 0;
  };

  // Level-owned targets. Resolve the nearest remaining surface before
  // applying damage, regardless of the order in which the level was built.
  class Destruction
  {
  public:
    auto add( Destructible& target ) -> void;
    auto beginSwing() -> void;
    auto sweep( glm::vec3 base, glm::vec3 tip, glm::vec3 attacker,
                engine::game::SoundManagerInterface& sounds ) -> void;
    auto advance( engine::game::Level& level,
                  engine::game::SoundManagerInterface& sounds, float dt )
        -> void;

  private:
    std::vector< Destructible* > m_targets;
    std::uint64_t m_swing{};
    glm::vec3 m_base{}, m_tip{};
    bool m_previous{};
  };
}  // namespace chaingore
