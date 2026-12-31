#pragma once

#include <array>
#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <random>
#include <vector>

#include "combat.h"
#include "engine/game_ext/entity_state.h"

namespace engine::game
{
  class AssetManagerInterface;
  struct Model;
  struct Material;
}  // namespace engine::game
namespace engine::game_ext
{
  class SceneRenderer;
}

namespace chaingore
{
  // Visual fragments never become colliders or trigger recipients.
  class Debris
  {
  public:
    explicit Debris( engine::game::AssetManagerInterface& assets );
    auto update( float dt, const Feedback& feedback ) -> void;
    auto draw( engine::game_ext::SceneRenderer& renderer ) const -> void;

  private:
    using Model = std::shared_ptr< const engine::game::Model >;
    struct Fragment
    {
      Model m_model;
      engine::game_ext::TransformState m_previous, m_current;
      engine::game_ext::AppearanceState m_previousAppearance, m_appearance;
      glm::vec3 m_velocity, m_spin;
      float m_remaining{};
    };
    auto scatter( const Cue& cue ) -> void;
    std::array< Model, 3 > m_flesh;
    Model m_chip, m_shard, m_glass;
    std::shared_ptr< const engine::game::Material > m_timber, m_metal;
    std::vector< Fragment > m_fragments;
    std::minstd_rand m_random{ std::random_device{}() };
  };
}  // namespace chaingore
