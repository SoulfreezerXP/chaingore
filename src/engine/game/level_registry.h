#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <glm/ext/vector_float3.hpp>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace engine::game
{
  class Camera;
  class Entity;
  class Light;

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
    struct SearchRegion
    {
      glm::vec3 m_position;
      glm::vec3 m_dimensions;
    };

    // World-axis enclosure of maxDimensions() with its rotated local offset.
    [[nodiscard]] static auto maxRegion( const Entity& entity, glm::vec3 position,
                                         glm::vec3 rotation ) -> SearchRegion;

    // Classify and register a newly added entity.
    auto add( Entity& entity ) -> void;
    // Refresh the occupied cells and update-policy membership.
    auto update( Entity& entity ) -> void;
    // Return unique candidates in level insertion order from overlapping grid cells.
    // Dimensions are full extents in metres. No exact intersection test is made.
    // Entities without spatial cells are not included.
    [[nodiscard]] auto query( glm::vec3 position, glm::vec3 dimensions ) const
        -> std::vector< LevelRegistryEntry >;

    // Both lists preserve insertion order within each group. Cameras update last.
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

    // Indices remain stable when the level grows.
    struct EntityRegistration
    {
      Entity* m_entity;
      LevelRegistryEntryType m_type;
      std::optional< CellRange > m_cells;
    };

    static auto entryType( const Entity& entity ) -> LevelRegistryEntryType;
    static auto cell( glm::vec3 position ) -> Cell;
    auto removeCells( std::size_t index ) -> void;
    auto addCells( std::size_t index ) -> void;
    template < typename Visitor >
    auto visitCellCandidates( glm::vec3 position, glm::vec3 dimensions,
                              Visitor visit,
                              const CellRange* covered = nullptr ) const -> void;

    static auto regionFromExtrema( glm::vec3 minimum, glm::vec3 maximum ) -> SearchRegion;
    static auto viewRegion( const Camera& camera, float aspectRatio,
                            const SearchRegion& world ) -> std::optional< SearchRegion >;
    [[nodiscard]] auto geometryRegion() const -> std::optional< SearchRegion >;
    [[nodiscard]] auto viewCandidates( const Camera* camera, float aspectRatio,
                                       float padding ) const
        -> std::vector< Entity* >;
    auto includeShadowCasters( std::span< Entity* > candidates,
                               std::span< const Light* const > lights,
                               const SearchRegion& view,
                               const SearchRegion& world ) const -> void;

    static constexpr float cellSize{ 4.0F };
    // Cells and policy sets store indices into the same registration order.
    std::map< Cell, std::vector< std::size_t > > m_cells;
    std::vector< EntityRegistration > m_registrations;
    std::unordered_map< Entity*, std::size_t > m_indices;
    std::unordered_set< std::size_t > m_globalEntities;
    std::unordered_set< std::size_t > m_alwaysUpdatedEntities;
    // Cell-range endpoints allow occupied geometry bounds without scanning entities.
    std::array< std::multiset< int >, 3 > m_geometryAxes;
  };
}  // namespace engine::game
