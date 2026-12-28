#pragma once

#include <array>
#include <cstdint>
#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <random>
#include <vector>

#include "engine/game/model_entity.h"

namespace engine::game
{
  class AssetManagerInterface;
  class Level;
  struct Material;
  struct Model;
  class RenderSubmissionInterface;
}  // namespace engine::game

namespace chaingore
{
  class BoxModels;

  enum class FragmentKind : std::uint8_t
  {
    Wood,
    Metal,
    Leaves,
    Glass
  };

  // Short-lived visual fragments. No colliders or permanent level entries.
  class Debris
  {
  public:
    struct Flight
    {
      float m_lifetime;
      bool m_trace;
    };
    struct Shards
    {
      std::array< std::shared_ptr< const engine::game::Model >, 3 > m_shapes{};
      std::shared_ptr< const engine::game::Material > m_surface{};
    };
    auto prepare( BoxModels& boxes,
                  engine::game::AssetManagerInterface& assetManager ) -> void;
    [[nodiscard]] auto wallFragment( bool small ) const
        -> std::shared_ptr< const engine::game::Model >;
    auto launch( std::shared_ptr< const engine::game::Model > model,
                 glm::vec3 origin, glm::vec3 velocity, glm::vec3 spin,
                 float floor, glm::vec3 rotation = {},
                 std::shared_ptr< const engine::game::Material > surface = {},
                 Flight flight = { .m_lifetime = 1.58F, .m_trace = false } )
        -> void;
    auto burst( FragmentKind kind, glm::vec3 center, glm::vec3 size, float yaw,
                glm::vec3 impact, const Shards& shards ) -> void;
    auto scatter( const Shards& shards, int count, glm::vec3 center,
                  glm::vec3 size, float yaw, glm::vec3 impact ) -> void;
    auto update( const engine::game::Level& level, float dt ) -> void;
    auto draw( engine::game::RenderSubmissionInterface& renderer ) const
        -> void;

  private:
    struct Fragment
    {
      std::unique_ptr< engine::game::ModelEntity > m_body;
      float m_restHeight;
      float m_remaining;
      bool m_trace;
    };
    using Model = std::shared_ptr< const engine::game::Model >;
    std::array< Shards, 4 > m_shards;
    Model m_wallShard;
    Model m_wallChip;
    std::vector< Fragment > m_fragments;
    std::mt19937 m_random{ std::random_device{}() };
  };
}  // namespace chaingore
