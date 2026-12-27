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
    Stone,
    Leaves
  };

  // Short-lived visual fragments. No colliders or permanent level entries.
  class Debris
  {
  public:
    auto prepare( BoxModels& boxes ) -> void;
    auto launch( std::shared_ptr< const engine::game::Model > model,
                 glm::vec3 origin, glm::vec3 velocity, glm::vec3 spin,
                 float floor, glm::vec3 rotation = {} ) -> void;
    auto burst( FragmentKind kind, glm::vec3 center, glm::vec3 size, float yaw,
                glm::vec3 impact ) -> void;
    auto update( float dt ) -> void;
    auto draw( engine::game::RenderSubmissionInterface& renderer ) const
        -> void;

  private:
    struct Fragment
    {
      std::unique_ptr< engine::game::ModelEntity > m_body;
      float m_restHeight;
      float m_age{};
    };
    using Model = std::shared_ptr< const engine::game::Model >;
    std::array< std::array< Model, 3 >, 4 > m_shards;
    std::vector< Fragment > m_fragments;
    std::mt19937 m_random{ std::random_device{}() };
  };
}  // namespace chaingore
