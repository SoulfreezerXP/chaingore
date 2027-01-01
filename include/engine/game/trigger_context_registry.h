#pragma once

#include <algorithm>
#include <unordered_map>
#include <utility>
#include <vector>

#include "engine/game/entity_state.h"
#include "engine/game/level.h"
#include "engine/game/trigger_message.h"

namespace engine::game
{
  // One registry per level. Messages only carry the ID, never a pointer to
  // game data. Retired IDs remain readable through the last trigger batch.
  template < typename Context >
  class TriggerContextRegistry
  {
  public:
    [[nodiscard]] auto registerContext( Context context ) -> TriggerContextId
    {
      const auto id = m_next++;
      m_entries.emplace( id, Entry{ .m_context = std::move( context ) } );
      return id;
    }

    [[nodiscard]] auto getContext( TriggerContextId id ) const -> const Context&
    {
      return m_entries.at( id ).m_context;
    }

    // Optional. The caller decides which messages require one use per target.
    [[nodiscard]] auto claimTarget( TriggerContextId id, EntityId target )
        -> bool
    {
      auto& targets = m_entries.at( id ).m_targets;
      if ( std::ranges::contains( targets, target ) )
        return false;
      targets.push_back( target );
      return true;
    }

    auto release( TriggerContextId id ) -> void
    {
      if ( id )
        m_retired.push_back( id );
    }

    auto send( const Level& level, EntityId recipient, Context context ) -> void
    {
      const auto id = registerContext( std::move( context ) );
      release( id );
      level.sendTriggerMessage( recipient, id );
    }

    auto finishTick() -> void
    {
      for ( const auto id : m_retired ) m_entries.erase( id );
      m_retired.clear();
    }

  private:
    struct Entry
    {
      Context m_context;
      std::vector< EntityId > m_targets{};
    };
    TriggerContextId m_next{ 1 };
    std::unordered_map< TriggerContextId, Entry > m_entries;
    std::vector< TriggerContextId > m_retired;
  };
}  // namespace engine::game
