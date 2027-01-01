#pragma once

#include <string>

#include "engine/game/rectangle.h"

namespace engine::game
{
  class DrawInterface;

  class Text : public Rectangle
  {
  public:
    [[nodiscard]] auto text() const -> const std::string&;
    auto setText( std::string text ) -> void;
    // Single UTF-8 line, top left at position(). Height is relative to
    // the viewport. A zero width lets the renderer measure the line.
    [[nodiscard]] auto height() const -> float;
    auto setHeight( float height ) -> void;

    auto draw( DrawInterface& renderer ) const -> void override;

  private:
    std::string m_text;
    float m_height{};
  };
}  // namespace engine::game
