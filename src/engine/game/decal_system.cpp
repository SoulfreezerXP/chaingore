#include "decal_system.h"

#include <vector>

#include "engine/game/decal.h"
#include "engine/game/surface_hit.h"

namespace engine::game
{
  auto DecalSystem::emit( const SurfaceHit& hit, const Decal::Style& style )
      -> void
  {
    if ( !hit.m_receivesDecals )
      return;

    if ( m_free.empty() )
    {
      if ( m_marks.size() < capacity )
        m_free.push_back( &m_marks.emplace_back() );
      else
      {
        m_free.push_back( m_live.front() );
        m_live.erase( m_live.begin() );
      }
    }
    auto* slot = m_free.back();
    slot->emplace( style ).project( hit );
    m_live.push_back( slot );
    m_free.pop_back();
  }

  auto DecalSystem::update( double deltaTime ) -> void
  {
    std::erase_if( m_live,
                   [ & ]( Slot* slot ) -> bool
                   {
                     auto& mark = **slot;
                     mark.update( deltaTime );
                     if ( !mark.expired() )
                       return false;
                     slot->reset();
                     m_free.push_back( slot );
                     return true;
                   } );
  }

  auto DecalSystem::draw( RenderSubmissionInterface& renderer ) const -> void
  {
    for ( const auto* slot : m_live )
      if ( *slot )
        ( *slot )->draw( renderer );
  }
}  // namespace engine::game
