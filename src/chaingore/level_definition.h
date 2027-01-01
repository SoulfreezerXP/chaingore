#pragma once

#include <array>
#include <cstdint>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>
#include <map>
#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace chaingore
{
  // Value types only. Metres, Euler angles in radians and local asset names.
  struct PropDefinition
  {
    enum class MaterialKind : std::uint8_t
    {
      Wood,
      Metal,
      Glass,
      Foliage
    };
    std::string m_model, m_material;
    MaterialKind m_kind{ MaterialKind::Wood };
    bool m_solid{ true }, m_destructible{};
    int m_health{ 20 };
    float m_mass{};
  };

  struct LightDefinition
  {
    enum class Type : std::uint8_t
    {
      Point,
      Spot,
      Ambient,
      Directional
    };
    Type m_type{ Type::Point };
    glm::vec3 m_color{ 1.F };
    float m_intensity{ 1.F }, m_radius{}, m_cone{};
    bool m_shadows{ true };
  };

  struct PlayerDefinition
  {
    std::string m_body;
  };
  struct WeaponDefinition
  {
    std::string m_variant;
    std::string m_model;
  };
  struct EnemyDefinition
  {
    enum class Role : std::uint8_t
    {
      Regular,
      Boss
    };
    Role m_role{ Role::Regular };
    std::string m_variant;
    std::string m_body, m_weapon;
  };
  struct AnimalDefinition
  {
    enum class Type : std::uint8_t
    {
      Bat,
      Raven
    };
    Type m_type{};
    std::string m_model;
  };
  struct FireDefinition
  {
    enum class Type : std::uint8_t
    {
      Campfire,
      Barrel
    };
    Type m_type{};
    std::string m_model;
  };
  struct TreeDefinition
  {
    std::string m_model, m_bark;
    int m_health{ 40 };
  };

  struct PlacementDefinition
  {
    std::string m_objectName;
    glm::vec3 m_position{}, m_rotation{};
    std::optional< int > m_health;
    std::optional< float > m_mass;
    std::optional< bool > m_solid, m_destructible;
    std::optional< glm::vec3 > m_patrolEnd;
    std::optional< float > m_pace;
    std::vector< PlacementDefinition > m_children;
  };

  struct TerrainDefinition
  {
    struct Tile
    {
      std::string m_material;
      float m_yaw{};
    };
    float m_tileSize{};
    std::map< std::string, Tile > m_tiles;
    std::vector< std::vector< std::string > > m_rows;
  };

  struct FloorDefinition
  {
    std::string m_surface;
    glm::vec3 m_size{};
  };

  struct OpeningDefinition
  {
    enum class Type : std::uint8_t
    {
      Door,
      Window
    };
    Type m_type{};
    float m_at{}, m_width{}, m_height{}, m_sill{};
  };

  struct WallDefinition
  {
    glm::vec3 m_size{};
    std::string m_outside, m_inside;
    bool m_destructible{ true };
    std::vector< OpeningDefinition > m_openings{};
  };

  enum class Building : std::uint8_t
  {
    Farm,
    Barn,
    Cabin,
    Station
  };

  struct HouseDefinition
  {
    std::optional< Building > m_variant;
    glm::vec3 m_size{};
    float m_rise{};
    std::string m_floor, m_roof;
    // Front (+Z), back, left, right. Contents use house coordinates.
    std::array< WallDefinition, 4 > m_walls;
    std::vector< PlacementDefinition > m_placements;
  };

  struct DistrictDefinition
  {
    std::string m_variant;
    // Rebuild the same farmland after every respawn.
    std::uint32_t m_seed{ 1742U };
  };

  enum class SoundAction : std::uint8_t
  {
    Ravens,
    PickUp,
    Recover,
    Swing,
    Impact,
    GroundImpact,
    Block,
    Hit,
    Kill,
    Wood,
    Metal,
    Crash,
    Glass,
    InventoryOpen,
    InventoryClose,
    Defeat
  };
  // All clips assigned to one action play together.
  using SoundMapping = std::map< SoundAction, std::vector< std::string > >;

  struct AudioDefinition
  {
    std::string m_music, m_sawIdle;
    SoundMapping m_sounds;
  };

  struct ObjectDefinition
  {
    std::string m_name;
    std::variant< PropDefinition, LightDefinition, PlayerDefinition,
                  WeaponDefinition, EnemyDefinition, TreeDefinition,
                  AnimalDefinition, FireDefinition, TerrainDefinition,
                  FloorDefinition, WallDefinition, HouseDefinition,
                  DistrictDefinition >
        m_properties;
    SoundMapping m_sounds{};
  };

  struct LevelDefinition
  {
    std::string m_version, m_poolVersion, m_name, m_type;
    AudioDefinition m_audio;
    // Direct references in the level and additional files requested by game
    // code.
    std::vector< std::string > m_assets, m_dynamicAssets;
    std::vector< ObjectDefinition > m_objects;
    std::vector< PlacementDefinition > m_placements;
    glm::vec2 m_mapCentre{ 150.F };
    float m_mapWidth{ 300.F };
  };
}  // namespace chaingore
