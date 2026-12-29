#pragma once

#include <glm/ext/vector_float2.hpp>
#include <optional>
#include <vector>

namespace engine::game
{
  class Entity;
  class Camera;
  class Level;
}  // namespace engine::game
namespace chaingore
{
  class Combatant;

  // Non-owning references valid for one level. The game decides who can be
  // targeted.
  class Targeting
  {
  public:
    struct View
    {
      const engine::game::Entity& m_player;
      const engine::game::Camera& m_camera;
      const engine::game::Level& m_level;
      float m_aspect;
    };

    auto add( const engine::game::Entity& body, const Combatant& health )
        -> void;
    auto clear() -> void;
    auto toggle( const View& view ) -> void;
    auto switchTarget( const View& view, glm::vec2 direction ) -> void;
    auto update( const View& view, glm::vec2 mouseDelta, float dt ) -> void;
    [[nodiscard]] auto target() const -> const engine::game::Entity*;
    [[nodiscard]] auto marker( const engine::game::Camera& camera,
                               float aspect ) const
        -> std::optional< glm::vec2 >;

  private:
    struct Candidate
    {
      const engine::game::Entity* m_body{};
      const Combatant* m_health{};
    };
    auto select( const View& view, glm::vec2 gesture ) -> void;
    std::vector< Candidate > m_candidates;
    Candidate m_selected{};
    float m_occluded{};
    glm::vec2 m_motion{};
    float m_settle{};
  };
}  // namespace chaingore
