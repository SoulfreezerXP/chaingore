#include "trigger_context_registry.h"

#include <algorithm>

#include "engine/game_ext/level.h"

namespace chaingore
{
  auto TriggerContextRegistry::registerContext( TriggerContext context )
      -> TriggerContextId
  {
    const auto id = m_next++;
    m_entries.emplace( id, Entry{ .m_context = context } );
    return id;
  }

  auto TriggerContextRegistry::getContext( TriggerContextId id ) const
      -> const TriggerContext&
  {
    return m_entries.at( id ).m_context;
  }

  auto TriggerContextRegistry::claimHit( TriggerContextId id, EntityId target )
      -> bool
  {
    auto& hit = m_entries.at( id ).m_hit;
    if ( std::ranges::contains( hit, target ) )
      return false;
    hit.push_back( target );
    return true;
  }

  auto TriggerContextRegistry::release( TriggerContextId id ) -> void
  {
    if ( id )
      m_retired.push_back( id );
  }

  auto TriggerContextRegistry::send( const engine::game_ext::Level& level,
                                     EntityId recipient,
                                     TriggerContext context ) -> void
  {
    const auto id = registerContext( context );
    release( id );
    level.sendTriggerMessage( recipient, id );
  }

  auto TriggerContextRegistry::finishTick() -> void
  {
    for ( const auto id : m_retired ) m_entries.erase( id );
    m_retired.clear();
  }
}  // namespace chaingore
