#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace chaingore
{
  enum class Item : std::uint8_t
  {
    Chainsaw
  };
  enum class Hand : std::uint8_t
  {
    Left,
    Right
  };

  // Both slots can point to the same entry. Stowing an equipped weapon
  // changes the player's pose, not ownership or the occupied slots.
  class Inventory
  {
  public:
    auto equipTwoHanded( Item item ) -> void
    {
      m_items.push_back( item );
      m_hands.fill( m_items.size() - 1 );
    }

    [[nodiscard]] auto equipped( Hand hand ) const -> const Item*
    {
      const auto slot = m_hands[ static_cast< std::size_t >( hand ) ];
      return slot ? &m_items[ *slot ] : nullptr;
    }

  private:
    std::vector< Item > m_items;
    std::array< std::optional< std::size_t >, 2 > m_hands{};
  };
}  // namespace chaingore
