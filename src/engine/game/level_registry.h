#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/ext/vector_float4.hpp>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <vector>

namespace engine::game
{
  class Entity;
  struct EntityState;
  class Light;
  struct OrientedBox;

  // The indices match the level's insertion order. Only Level writes entries,
  // on add and once collision and trigger processing have finished.
  class LevelRegistry
  {
  public:
    using Cell = std::array< int, 3 >;
    [[nodiscard]] static auto cell( glm::vec3 point ) -> Cell;
    using Candidates = std::vector< std::size_t >;
    struct Region
    {
      glm::vec3 m_minimum, m_maximum;
    };
    [[nodiscard]] static auto bounds( const OrientedBox& box ) -> Region;
    [[nodiscard]] static auto bounds( const Entity& entity,
                                      const EntityState& state ) -> Region;
    auto update( std::size_t index, const Entity& entity,
                 const EntityState& state ) -> void;
    [[nodiscard]] auto updateCandidates(
        const std::optional< glm::mat4 >& viewProjection ) const -> Candidates;
    [[nodiscard]] auto drawCandidates(
        const std::optional< glm::mat4 >& viewProjection,
        bool modelsOnly = false ) const -> Candidates;
    [[nodiscard]] auto query( glm::vec3 minimum, glm::vec3 maximum ) const
        -> Candidates;

  private:
    struct Range
    {
      Cell m_minimum, m_maximum;
      friend auto operator==( const Range&, const Range& ) -> bool = default;
    };
    struct Entry
    {
      std::optional< Range > m_cells;
      const Light* m_light{};
      glm::vec3 m_lightDirection{};
      bool m_castsShadow{};
      bool m_updates{};
    };
    [[nodiscard]] static auto cells( const Entity& entity,
                                     const EntityState& state )
        -> std::optional< Range >;
    [[nodiscard]] auto viewRegion( const glm::mat4& viewProjection ) const
        -> std::optional< Region >;
    enum class Query : std::uint8_t
    {
      Update,
      Scene,
      Models
    };
    [[nodiscard]] auto candidates(
        const std::optional< glm::mat4 >& viewProjection, Query query ) const
        -> Candidates;
    auto collect( const Region& region, const auto& include,
                  std::span< const glm::vec4 > planes = {},
                  bool collectByRow = true ) const -> void;

    std::vector< Entry > m_entries;
    std::map< Cell, Candidates > m_cells;
    std::map< int, std::size_t > m_heights;
    std::set< std::size_t > m_global, m_always;

    // Scratch space shared by the level's sequential update and draw queries.
    mutable std::vector< std::uint32_t > m_candidateStamps;
    mutable std::uint32_t m_candidateGeneration{};
  };
}  // namespace engine::game
