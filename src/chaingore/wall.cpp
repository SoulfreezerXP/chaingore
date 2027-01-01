#include "wall.h"

#include <algorithm>
#include <cmath>
#include <glm/common.hpp>
#include <glm/ext/quaternion_common.hpp>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/ext/vector_int2.hpp>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "combat.h"
#include "engine/game/asset_manager_interface.h"
#include "engine/game/draw_interface.h"
#include "engine/game/entity.h"
#include "engine/game/entity_state.h"
#include "engine/game/level.h"
#include "engine/game/mesh.h"
#include "engine/game/model_shape.h"
#include "engine/game/render_state.h"
#include "engine/game/trigger_message.h"
#include "trigger_context.h"

namespace chaingore
{
  using namespace engine::game;
  namespace
  {
    auto panel( TransformState transform, glm::vec3 size, EntityId fade,
                bool destructible ) -> EntityState
    {
      EntityState state;
      if ( !fade )
        state.m_updatePolicy = UpdatePolicy::Never;
      state.m_transform = transform;
      state.m_geometry.m_dimensions = size;
      state.m_appearance.m_decalSurface = DecalSurface::CollisionMesh;
      state.m_geometry.m_collisionMesh.push_back( { .m_dimensions = size } );
      setAllCollisionShapesAttribute( state.m_geometry,
                                      CollisionShapeAttribute::ReceiveContacts,
                                      destructible );
      setAllCollisionShapesAttribute(
          state.m_geometry, CollisionShapeAttribute::Hurtbox, destructible );
      setAllCollisionShapesAttribute(
          state.m_geometry, CollisionShapeAttribute::Walkable, false );
      state.m_appearance.m_castsShadow = true;
      return state;
    }

    // Remove a rectangle from each solid piece. The remaining strips never
    // overlap, even when two openings join.
    auto breach( std::vector< CollisionShape >& mesh, float left, float right,
                 float bottom, float top, const auto& removed ) -> bool
    {
      bool changed = false;
      std::vector< CollisionShape > remaining;
      remaining.reserve( mesh.size() );
      for ( const auto& section : mesh )
      {
        const auto half = section.m_dimensions * .5F;
        const auto lo = section.m_position - half,
                   hi = section.m_position + half;
        const auto start =
            glm::max( glm::vec2{ lo }, glm::vec2{ left, bottom } );
        const auto end = glm::min( glm::vec2{ hi }, glm::vec2{ right, top } );
        if ( end.x - start.x < 1.e-5F || end.y - start.y < 1.e-5F )
        {
          remaining.push_back( section );
          continue;
        }
        changed = true;
        removed( start, end );
        const auto strip = [ & ]( float x, float y, float endX,
                                  float endY ) -> void
        {
          if ( endX - x < .02F || endY - y < .02F )
            return;
          auto& piece = remaining.emplace_back( section );
          piece.m_position = { .5F * ( x + endX ), .5F * ( y + endY ), 0 };
          piece.m_dimensions = { endX - x, endY - y, section.m_dimensions.z };
        };
        strip( lo.x, lo.y, left, hi.y );
        strip( right, lo.y, hi.x, hi.y );
        strip( std::max( lo.x, left ), lo.y, std::min( right, hi.x ), bottom );
        strip( std::max( lo.x, left ), top, std::min( right, hi.x ), hi.y );
      }
      if ( changed )
        mesh = std::move( remaining );
      return changed;
    }
  }  // namespace

  Wall::Wall( engine::game::AssetManagerInterface& assets,
              TransformState transform, glm::vec3 size,
              std::string_view outside, std::string_view inside,
              TriggerContexts& contexts, Feedback& feedback, EntityId fade,
              glm::vec2 fullSize, glm::vec2 offset, bool destructible )
      : Wall{ assets,   panel( transform, size, fade, destructible ),
              outside,  inside,
              contexts, feedback,
              fade,     fullSize,
              offset }
  {
  }

  Wall::Wall( engine::game::AssetManagerInterface& assets,
              const EntityState& state, std::string_view outside,
              std::string_view inside, TriggerContexts& contexts,
              Feedback& feedback, EntityId fade, glm::vec2 fullSize,
              glm::vec2 offset )
      : Entity{ state },
        m_assets{ assets },
        m_contexts{ contexts },
        m_feedback{ feedback },
        m_fade{ fade },
        m_fullSize{ fullSize.x > 0 && fullSize.y > 0
                        ? fullSize
                        : glm::vec2{ state.m_geometry.m_dimensions } },
        m_offset{ offset },
        m_outside{ assets.loadMaterial( outside ) },
        m_inside{ assets.loadMaterial( inside ) }
  {
    rebuild( state.m_transform, state.m_geometry );
  }

  auto Wall::onTrigger( const std::vector< TriggerMessage >& messages,
                        TriggerState newState ) -> void
  {
    for ( const auto& hit : messages )
    {
      const auto* attack = receiveAttack( m_contexts, hit, newState );
      if ( !attack || attack->m_weapon == Weapon::Hand )
        continue;
      const auto& transform = newState.m_transform;
      const auto point = glm::conjugate( transform.m_rotation ) *
                         ( hit.m_point - transform.m_position );
      const auto& piece = newState.m_geometry.m_collisionMesh.at(
          hit.m_targetCollisionShapeId );
      const auto half = piece.m_dimensions * .5F;
      newState.m_updatePolicy = UpdatePolicy::Near;
      m_cuts.push_back(
          { .m_point = glm::vec2{ glm::clamp( point, piece.m_position - half,
                                              piece.m_position + half ) } } );
      m_feedback.push_back(
          { .m_effect = Effect::Wood, .m_position = hit.m_point } );
    }
  }

  auto Wall::update( double dt, const Level& level, const EntityState&,
                     UpdateState& newState ) -> void
  {
    if ( m_fade )
      newState.setOpacity( level.state( m_fade ).m_appearance.m_opacity );
    if ( m_cuts.empty() )
      return;
    auto pieces = newState.geometry().m_collisionMesh;
    const auto floor = -.5F * m_fullSize.y - m_offset.y;
    const auto half = .5F * newState.geometry().m_dimensions.y;
    // Emit each cell once, when the opening first crosses its centre.
    // The grid determines fragment density only. Contact geometry stays exact.
    const auto splinters = [ this, &newState ]( glm::vec2 start,
                                                glm::vec2 end ) -> void
    {
      constexpr float cell = .20F;
      const glm::ivec2 first{ glm::ceil( ( start + m_offset ) / cell - .5F ) };
      const glm::ivec2 last{ glm::ceil( ( end + m_offset ) / cell - .5F ) };
      for ( int y = first.y; y < last.y; ++y )
        for ( int x = first.x; x < last.x; ++x )
        {
          const auto centre =
              ( glm::vec2{ glm::ivec2{ x, y } } + .5F ) * cell - m_offset;
          m_feedback.push_back(
              { .m_effect = Effect::Splinter,
                .m_position =
                    newState.transform().m_position +
                    newState.transform().m_rotation * glm::vec3{ centre, 0 },
                .m_amount = 1 } );
        }
    };
    bool changed = false;
    for ( auto& cut : m_cuts )
    {
      const auto point = cut.m_point;
      if ( cut.m_reach == 0.F )
      {
        cut.m_reach = .45F;
        const auto world =
            newState.transform().m_position +
            newState.transform().m_rotation * glm::vec3{ point, 0 };
        m_feedback.push_back(
            { .m_effect = Effect::Crash, .m_position = world } );
      }
      // Cracks travel along the boards at 10 m/s. The boards at the blade
      // split first, leaving a higher opening in the middle.
      cut.m_reach += 10.F * static_cast< float >( dt );
      const float crown = std::max( floor + 2.3F, point.y + .55F );
      for ( const float offset : { 0.F, .2F, .4F } )
      {
        const float width = .35F + 1.25F * offset;
        const float radius = cut.m_reach - offset;
        changed |=
            breach( pieces, point.x - width, point.x + width, point.y - radius,
                    std::min( point.y + radius, crown - offset ), splinters );
      }
    }
    std::erase_if( m_cuts,
                   [ half ]( const Fracture& cut ) -> bool
                   {
                     return cut.m_reach >=
                            half + std::abs( cut.m_point.y ) + .4F;
                   } );
    newState.setVisible( !pieces.empty() );
    if ( !m_fade && m_cuts.empty() )
      newState.setUpdatePolicy( UpdatePolicy::Never );
    if ( changed )
    {
      newState.setCollisionMesh( std::move( pieces ) );
      rebuild( newState.transform(), newState.geometry() );
    }
  }

  auto Wall::rebuild( const TransformState& transform,
                      const GeometryState& geometry ) -> void
  {
    m_surfaces.clear();
    const auto name = "wall-" + std::to_string( id() ) + "-" +
                      std::to_string( ++m_revision ) + "-";
    for ( const auto& section : geometry.m_collisionMesh )
    {
      const auto centre =
          .5F + ( m_offset + glm::vec2{ section.m_position } ) / m_fullSize;
      const auto half = .5F * glm::vec2{ section.m_dimensions } / m_fullSize;
      const engine::game::BoxUvRegion uv{
          .m_min = { glm::max( centre - half, glm::vec2{ 0 } ), 0 },
          .m_max = { glm::min( centre + half, glm::vec2{ 1 } ), 1 } };
      const auto depth = section.m_dimensions.z;
      const auto layer = [ & ]( const auto& material, float thickness,
                                float offset ) -> void
      {
        auto pose = transform;
        pose.m_position += pose.m_rotation *
                           ( section.m_position + glm::vec3{ 0, 0, offset } );
        const auto model = m_assets.createModel(
            name + std::to_string( m_surfaces.size() ),
            engine::game::ModelShape::Box,
            { section.m_dimensions.x, section.m_dimensions.y, thickness },
            material, glm::vec3{ m_fullSize, thickness } / 2.24F,
            glm::vec3{ 1.F }, uv );
        m_surfaces.push_back( { .m_model = model, .m_transform = pose } );
      };
      layer( m_outside, 2.F * depth / 3.F, depth / 6.F );
      layer( m_inside, depth / 3.F, -depth / 3.F );
    }
  }

  auto Wall::draw( DrawInterface& renderer, const RenderStates& states ) const
      -> void
  {
    for ( const auto& face : m_surfaces )
    {
      const auto view = [ &face ]( const RenderState& state ) -> RenderState
      {
        return { .m_transform = face.m_transform,
                 .m_appearance = state.m_appearance,
                 .m_geometry = state.m_geometry,
                 .m_bones = {} };
      };
      renderer.pushModel( *face.m_model,
                          { .m_previous = view( states.m_previous ),
                            .m_current = view( states.m_current ) } );
    }
    renderer.pushDebug( states.m_current, nullptr );
  }
}  // namespace chaingore
