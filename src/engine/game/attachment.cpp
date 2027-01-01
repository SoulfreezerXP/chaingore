#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <set>
#include <stdexcept>

#include "engine/game/entity_state.h"
#include "engine/game/level.h"
#include "engine/game/model.h"
#include "engine/game/model_entity.h"
#include "engine/game/render_state.h"
#include "engine/game/trigger_message.h"
#include "level_registry.h"

namespace engine::game
{
  auto Level::addChild( EntityId parent, EntityId child, TransformState local )
      -> void
  {
    bind( parent, child, {}, local );
  }

  auto Level::addChildToBone( EntityId parent, EntityId child,
                              std::uint32_t bone, TransformState local ) -> void
  {
    bind( parent, child, bone, local );
  }

  auto Level::bind( EntityId parent, EntityId child,
                    std::optional< std::uint32_t > bone, TransformState local )
      -> void
  {
    if ( m_updating )
      throw std::logic_error( "Attach between ticks" );
    const auto target = m_byId.at( parent );
    const auto index = m_byId.at( child );
    for ( auto ancestor = target;; ancestor = m_children[ ancestor ]->m_parent )
    {
      if ( ancestor == index )
        throw std::invalid_argument( "Attachment cycle" );
      if ( !m_children[ ancestor ] )
        break;
    }
    if ( bone )
    {
      const auto* model =
          dynamic_cast< const ModelEntity* >( m_entities[ target ].get() );
      if ( !model || *bone >= model->m_model->data().m_bones.size() )
        throw std::invalid_argument( "Unknown attachment bone" );
    }
    local.m_pivot = state( child ).m_transform.m_pivot;
    if ( !m_children[ index ] )
      m_childOrder.push_back( index );
    m_children[ index ] =
        std::make_unique< Child >( Child{ .m_parent = target,
                                          .m_root = target,
                                          .m_bone = bone,
                                          .m_local = local,
                                          .m_previous = local } );
    refreshLinks( index );
  }

  auto Level::parentOf( EntityId child ) const -> EntityId
  {
    const auto& link = m_children[ m_byId.at( child ) ];
    return link ? m_entities[ link->m_parent ]->id() : 0;
  }

  auto Level::detachChild( EntityId child ) -> void
  {
    if ( m_updating )
      throw std::logic_error( "Detach between ticks" );
    const auto index = m_byId.at( child );
    if ( m_children[ index ] )
    {
      m_children[ index ].reset();
      std::erase( m_childOrder, index );
      // The published pose already is the child's final world pose.
      auto& states = m_entities[ index ]->m_states;
      states[ getNewStateIndex() ] = states[ m_oldStateIndex ];
      refreshLinks( index );
    }
  }

  // Rebuild parent-first order only when the hierarchy changes. Snap the
  // affected subtree so pickup never sweeps from the floor into the hand.
  auto Level::refreshLinks( std::size_t changed ) -> void
  {
    const auto depth = [ & ]( std::size_t index ) -> std::size_t
    {
      std::size_t count = 0;
      while ( m_children[ index ] )
      {
        index = m_children[ index ]->m_parent;
        ++count;
      }
      return count;
    };
    std::ranges::stable_sort( m_childOrder, {}, depth );
    std::set< std::size_t > affected{ changed };
    for ( auto index : m_childOrder )
    {
      auto& link = *m_children[ index ];
      const auto& parent = m_children[ link.m_parent ];
      link.m_root = parent ? parent->m_root : link.m_parent;
      if ( index != changed && !affected.contains( link.m_parent ) )
        continue;
      affected.insert( index );
      auto& entity = *m_entities[ index ];
      auto& states = entity.m_states;
      preparePath( index, true );
      auto& current = states[ m_oldStateIndex ];
      current.m_transform =
          samplePath( link.m_path, 1.F, link.m_path.front().m_to.m_position );
      states[ getNewStateIndex() ] = current;
      m_registry->update( index, entity, current );
    }
  }

  auto Level::preparePath( std::size_t index, bool snap ) -> void
  {
    auto& link = *m_children[ index ];
    auto& path = link.m_path;
    const auto& parent = *m_entities[ link.m_parent ];
    const auto& from = parent.m_states[ m_oldStateIndex ];
    const auto& to = snap ? from : parent.m_states[ getNewStateIndex() ];
    if ( snap || link.m_root == link.m_parent )
    {
      path.clear();
      path.push_back( { .m_from = from.m_transform, .m_to = to.m_transform } );
    }
    else
    {
      path = m_children[ link.m_parent ]->m_path;
    }
    if ( link.m_bone )
      static_cast< const ModelEntity& >( parent ).appendBonePath(
          path, *link.m_bone, from, to );
    link.m_local.m_pivot =
        m_entities[ index ]
            ->m_states[ snap ? m_oldStateIndex : getNewStateIndex() ]
            .m_transform.m_pivot;
    path.push_back( { .m_from = snap ? link.m_local : link.m_previous,
                      .m_to = link.m_local } );
  }

  // A visible child can bring its parent into range, and vice versa.
  auto Level::selectFamilies() -> void
  {
    auto include = [ & ]( std::size_t member, std::size_t relative ) -> void
    {
      if ( !std::ranges::binary_search( m_writtenEntities, member ) )
        return;
      auto pos = std::ranges::lower_bound( m_writtenEntities, relative );
      if ( pos == m_writtenEntities.end() || *pos != relative )
        m_writtenEntities.insert( pos, relative );
    };
    for ( auto index : m_childOrder )
      include( index, m_children[ index ]->m_root );
    for ( auto index : m_childOrder )
      include( m_children[ index ]->m_root, index );
  }

  auto Level::drawChild( DrawInterface& renderer, std::size_t index ) const
      -> void
  {
    const auto& entity = m_entities[ index ];
    const auto& link = *m_children[ index ];
    auto inherited = [ & ]( std::size_t slot ) -> RenderState
    {
      const auto& state = entity->m_states[ slot ];
      auto& appearance = link.m_appearance[ slot ];
      appearance = state.m_appearance;
      auto ancestor = link.m_parent;
      for ( ;; )
      {
        const auto& parent =
            m_entities[ ancestor ]->m_states[ slot ].m_appearance;
        appearance.m_visible &= parent.m_visible;
        appearance.m_opacity *= parent.m_opacity;
        if ( !m_children[ ancestor ] )
          break;
        ancestor = m_children[ ancestor ]->m_parent;
      }
      return { .m_transform = state.m_transform,
               .m_appearance = appearance,
               .m_geometry = state.m_geometry,
               .m_bones = renderState( state ).m_bones };
    };
    const auto now = inherited( m_oldStateIndex );
    if ( now.m_appearance.m_visible )
      entity->draw( renderer, { .m_previous = inherited( getNewStateIndex() ),
                                .m_current = now,
                                .m_path = link.m_path } );
  }

}  // namespace engine::game
