#include "chaingore/rolling_counter.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <glm/common.hpp>
#include <glm/ext/vector_float2.hpp>

#include "engine/game/asset_manager_interface.h"
#include "engine/game/sprite.h"

namespace chaingore
{
  auto RollingCounter::load( engine::game::AssetManagerInterface& assets )
      -> void
  {
    const auto shell = assets.loadTexture( "hud-drum" );
    for ( auto& wheel : m_wheels ) wheel.m_shell.setTexture( shell );
    m_goal = 0;
    m_from = m_value = m_duration = m_elapsed = 0.;
    m_count = 0;
  }

  auto RollingCounter::advance( std::uint32_t amount, float dt ) -> void
  {
    if ( amount )
    {
      // Continue from the visible position, including partial turns.
      m_from = m_value;
      m_goal += amount;
      m_duration = std::min( 2.4, .33 + .17 * std::log1p( m_goal - m_from ) );
      m_elapsed = 0.;
    }
    if ( m_value >= m_goal )
      return;
    m_elapsed += static_cast< double >( dt );
    const double t = std::min( 1., m_elapsed / m_duration );
    m_value = m_goal - ( m_goal - m_from ) * ( 1. - t ) * ( 1. - t );
  }

  auto RollingCounter::layout( glm::vec2 origin, glm::vec2 viewport,
                               float scale, const Digits& digits ) -> void
  {
    m_count = 4;
    for ( auto n = m_goal; n >= 10000; n /= 10 ) ++m_count;
    const float pitch = 100.F / static_cast< float >( m_count );
    const auto place = [ & ]( engine::game::Sprite& item, glm::vec2 center,
                              glm::vec2 size ) -> void
    {
      item.setPosition(
          { ( origin + scale * ( center - .5F * size ) ) / viewport, 0 } );
      item.setDimensions( { scale * size / viewport, 0 } );
    };
    double unit = 1.;
    for ( std::size_t i = 0; i < m_count; ++i, unit *= 10. )
    {
      auto& wheel = m_wheels[ i ];
      const float x = 100.F - pitch * ( .5F + static_cast< float >( i ) );
      place( wheel.m_shell, { x, 15 }, { pitch, 30 } );
      const double turns = std::floor( m_value / unit );
      const auto digit = static_cast< std::size_t >( turns ) % 10;
      // The next wheel engages only at carry. At high speed the teeth
      // catch a little earlier so the carry remains visible at 50 ticks/s.
      const double travel = std::clamp( .025 * ( m_goal - m_from ), 1.,
                                        std::max( 1., .34 * unit ) );
      const double left = ( turns + 1. ) * unit - m_value;
      const auto fraction =
          static_cast< float >( 1. - glm::smoothstep( 0., travel, left ) );
      const auto face = [ & ]( engine::game::Sprite& item, std::size_t index,
                               float offset ) -> void
      {
        const float visible = 1.F - std::abs( offset );
        item.setVisible( visible > .012F );
        if ( !item.isVisible() )
          return;
        item.setTexture( digits[ index ] );
        item.setOpacity( .34F + .66F * visible );
        place( item, { x, 15 + 12.F * offset },
               { std::min( 15.5F, pitch * .83F ), 22.F * visible } );
      };
      face( wheel.m_current, digit, -fraction );
      face( wheel.m_next, ( digit + 1 ) % 10, 1.F - fraction );
    }
  }

  auto RollingCounter::draw(
      engine::game::RenderSubmissionInterface& renderer ) const -> void
  {
    for ( std::size_t i = 0; i < m_count; ++i )
    {
      const auto& wheel = m_wheels[ i ];
      wheel.m_shell.draw( renderer );
      if ( wheel.m_current.isVisible() )
        wheel.m_current.draw( renderer );
      if ( wheel.m_next.isVisible() )
        wheel.m_next.draw( renderer );
    }
  }
}  // namespace chaingore
