#include "decal_system.h"

#include <cstddef>
#include <utility>

#include "engine/game/decal.h"
#include "engine/game/draw_interface.h"
#include "engine/game/level.h"
#include "engine/game/surface_hit.h"

namespace engine::game
{
  auto DecalSystem::emit( const Level& level, const SurfaceHit& hit,
                          Decal::Style style ) -> void
  {
    constexpr std::size_t capacity = 512;
    m_marks.emplace_back( level, hit, std::move( style ) );
    if ( m_marks.size() > capacity )
      m_marks.pop_front();
  }

  auto DecalSystem::update( const Level& level, double deltaTime ) -> void
  {
    for ( auto& mark : m_marks )
      mark.update( level, static_cast< float >( deltaTime ) );
    std::erase_if( m_marks,
                   []( const Decal& mark ) -> bool
                   {
                     return mark.expired();
                   } );
  }

  auto DecalSystem::draw( DrawInterface& renderer ) const -> void
  {
    for ( const auto& mark : m_marks ) mark.draw( renderer );
  }
}  // namespace engine::game
