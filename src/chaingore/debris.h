#pragma once

#include <array>
#include <memory>
#include <random>

#include "combat.h"

namespace engine::game
{
  class AssetManagerInterface;
  struct Model;
  struct Material;
  class Level;
}  // namespace engine::game

namespace chaingore
{
  // Visual fragments never become colliders or trigger recipients.
  class Debris
  {
  public:
    explicit Debris( engine::game::AssetManagerInterface& assets );
    auto scatter( engine::game::Level& level, const Cue& cue ) -> void;

  private:
    using Model = std::shared_ptr< const engine::game::Model >;
    std::array< Model, 3 > m_flesh;
    Model m_chip, m_shard, m_glass;
    std::shared_ptr< const engine::game::Material > m_timber, m_metal;
    std::minstd_rand m_random{ std::random_device{}() };
  };
}  // namespace chaingore
