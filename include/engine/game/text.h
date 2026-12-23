#pragma once

#include <glm/ext/vector_float4.hpp>
#include <memory>
#include <string>

#include "engine/game/entity.h"

namespace engine::game
{
  class RenderSubmissionInterface;

  // Screen-space position (X/Y, normalized viewport coordinates). Z is unused.
  class Text : public Entity
  {
  public:
    [[nodiscard]] auto color() const -> glm::vec4;
    auto setColor( glm::vec4 color ) -> void;

    [[nodiscard]] auto text() const -> const std::string&;
    auto setText( std::string text ) -> void;
    // Default-font height relative to the viewport height.
    [[nodiscard]] auto height() const -> float;
    auto setHeight( float height ) -> void;

    [[nodiscard]] auto oldState() const -> const Text* override;
    auto saveOldState() -> void override;
    auto update( double deltaTime ) -> void override;
    auto draw( RenderSubmissionInterface& renderer ) const -> void override;

  private:
    std::unique_ptr< Text > m_oldState;
    glm::vec4 m_color{ 1.0F };
    std::string m_text;
    float m_height{};
  };
}  // namespace engine::game
