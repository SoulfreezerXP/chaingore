#pragma once

#include <cstdint>
#include <glm/ext/vector_float3.hpp>
#include <optional>
#include <vector>

namespace engine::game
{
  class Level;
  class Entity;
  class AssetManagerInterface;
}  // namespace engine::game

namespace chaingore
{
  struct GoreGain
  {
    std::uint32_t m_amount{};
    glm::vec3 m_origin{};
    bool m_recovered{};
  };

  // Owned by the player for one life. Credit is immediate even while the
  // mist is reaching the player or the counter is rolling.
  class GoreBalance
  {
  public:
    auto credit( GoreGain gain ) -> void;
    [[nodiscard]] auto total() const -> std::uint32_t
    {
      return m_total;
    }
    [[nodiscard]] auto gains() const -> const std::vector< GoreGain >&
    {
      return m_gains;
    }
    auto clearGains() -> void
    {
      m_gains.clear();
    }
    [[nodiscard]] auto drop( glm::vec3 point ) -> std::optional< GoreGain >;

  private:
    std::uint32_t m_total{};
    std::vector< GoreGain > m_gains;
  };

  // Only the value and position survive a level reset. The beacon and
  // all its children belong to the newly built level.
  class GoreRecovery
  {
  public:
    auto leave( GoreBalance& balance, glm::vec3 position ) -> void;
    auto spawn( engine::game::Level& level,
                engine::game::AssetManagerInterface& assets ) -> void;
    [[nodiscard]] auto inReach( const engine::game::Entity& player,
                                const engine::game::Level& level ) const -> bool;
    auto collect( GoreBalance& balance, const engine::game::Entity& player,
                  const engine::game::Level& level ) -> bool;

  private:
    std::optional< GoreGain > m_lost;
    engine::game::Entity* m_beacon{};
  };
}  // namespace chaingore
