#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <glm/ext/vector_float3.hpp>
#include <map>
#include <optional>
#include <set>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace engine::game
{
  class Camera;
  class Entity;

  // Determines how the registry indexes an entity.
  enum class LevelRegistryEntryType : std::uint8_t
  {
    Geometry,
    Light,
    NonSpatial
  };

  // Non-owning index of the entities belonging to one level.
  class LevelRegistry
  {
  public:
    struct Bounds
    {
      glm::vec3 m_minimum;
      glm::vec3 m_maximum;
    };

    // Classify and register a newly added entity.
    auto add( Entity& entity ) -> void;
    // Refresh the occupied cells and update-policy membership.
    auto update( Entity& entity ) -> void;
    // Return unique entities overlapping the specified world-space bounds.
    [[nodiscard]] auto query( const Bounds& bounds ) const -> std::unordered_set< Entity* >;

    // Independent update and draw candidate lists, in level insertion order.
    [[nodiscard]] auto updateCandidates( const Camera* camera, float aspectRatio ) const
        -> std::vector< Entity* >;
    [[nodiscard]] auto drawCandidates( const Camera* camera, float aspectRatio ) const
        -> std::vector< Entity* >;

  private:
    using Cell = std::array< int, 3 >;

    struct CellRange
    {
      Cell m_first;
      Cell m_last;

      auto operator==( const CellRange& other ) const -> bool = default;
    };

    struct Entry
    {
      LevelRegistryEntryType m_type;
      std::size_t m_order;
      std::optional< CellRange > m_cells;
    };

    static auto entryType( const Entity& entity ) -> LevelRegistryEntryType;
    static auto cell( glm::vec3 position ) -> Cell;
    auto removeCells( Entity& entity, const Entry& entry ) -> void;
    auto addCells( Entity& entity, const Entry& entry ) -> void;

    [[nodiscard]] auto geometryBounds() const -> std::optional< Bounds >;
    [[nodiscard]] auto viewCandidates( const Camera* camera, float aspectRatio,
                                      float padding ) const -> std::unordered_set< Entity* >;
    auto includeShadowCasters( std::unordered_set< Entity* >& candidates,
                               const Bounds& view, const Bounds& world ) const -> void;
    [[nodiscard]] auto ordered( const std::unordered_set< Entity* >& candidates ) const
        -> std::vector< Entity* >;

    static constexpr float cellSize{ 4.0F };
    std::map< Cell, std::vector< Entity* > > m_cells;
    std::unordered_map< Entity*, Entry > m_entries;
    // Global lights and non-spatial entities are independent of grid queries.
    std::unordered_set< Entity* > m_global;
    std::unordered_set< Entity* > m_always;
    // Cell-range endpoints allow occupied geometry bounds without scanning entities.
    std::array< std::multiset< int >, 3 > m_geometryAxes;
  };
}  // namespace engine::game
