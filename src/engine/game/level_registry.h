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
    NonGeometry,
    Light
  };

  // Non-owning result of a spatial query.
  struct LevelRegistryEntry
  {
    Entity* m_entity;
    LevelRegistryEntryType m_type;
  };

  // Non-owning index of the entities belonging to one level.
  class LevelRegistry
  {
  public:
    // Classify and register a newly added entity.
    auto add( Entity& entity ) -> void;
    // Refresh the occupied cells and update-policy membership.
    auto update( Entity& entity ) -> void;
    // Return unique candidates in level insertion order from overlapping grid cells.
    // Dimensions are full extents in metres. No exact intersection test is made.
    // Entities without spatial cells are not included.
    [[nodiscard]] auto query( glm::vec3 position, glm::vec3 dimensions ) const
        -> std::vector< LevelRegistryEntry >;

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
    };

    // Internal registration data, keyed by entity pointer.
    struct EntityRegistration
    {
      LevelRegistryEntryType m_type;
      std::size_t m_order;
      std::optional< CellRange > m_cells;
    };

    // Centred world-space region used by the view and shadow queries.
    struct SearchRegion
    {
      glm::vec3 m_position;
      glm::vec3 m_dimensions;
    };

    static auto entryType( const Entity& entity ) -> LevelRegistryEntryType;
    static auto cell( glm::vec3 position ) -> Cell;
    auto removeCells( Entity& entity, const EntityRegistration& registration ) -> void;
    auto addCells( Entity& entity, const EntityRegistration& registration ) -> void;
    auto collectCellCandidates(
        glm::vec3 position, glm::vec3 dimensions,
        std::unordered_set< Entity* >& candidates ) const -> void;

    static auto regionFromExtrema( glm::vec3 minimum, glm::vec3 maximum ) -> SearchRegion;
    static auto viewRegion( const Camera& camera, float aspectRatio,
                            const SearchRegion& world ) -> std::optional< SearchRegion >;
    [[nodiscard]] auto geometryRegion() const -> std::optional< SearchRegion >;
    [[nodiscard]] auto viewCandidates( const Camera* camera, float aspectRatio,
                                      float padding ) const -> std::unordered_set< Entity* >;
    auto includeShadowCasters( std::unordered_set< Entity* >& candidates,
                               const SearchRegion& view, const SearchRegion& world ) const -> void;
    [[nodiscard]] auto ordered( const std::unordered_set< Entity* >& candidates ) const
        -> std::vector< Entity* >;

    static constexpr float cellSize{ 4.0F };
    // Sparse cells and the registration data of each entity.
    std::map< Cell, std::vector< Entity* > > m_cells;
    std::unordered_map< Entity*, EntityRegistration > m_registrations;
    // Global lights and non-geometry entities remain relevant independently of grid queries.
    std::unordered_set< Entity* > m_globalEntities;
    std::unordered_set< Entity* > m_alwaysUpdatedEntities;
    // Cell-range endpoints allow occupied geometry bounds without scanning entities.
    std::array< std::multiset< int >, 3 > m_geometryAxes;
  };
}  // namespace engine::game
