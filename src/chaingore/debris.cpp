#include "chaingore/debris.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <glm/ext/vector_float3.hpp>
#include <glm/geometric.hpp>
#include <memory>
#include <random>
#include <utility>

#include "engine/game/asset_manager_interface.h"
#include "engine/game/level.h"
#include "engine/game/material.h"
#include "engine/game/model_entity.h"
#include "scenery.h"

namespace chaingore
{
  namespace
  {
    constexpr std::size_t capacity = 320;
  }

  auto Debris::prepare( BoxModels& boxes,
                        engine::game::AssetManagerInterface& assetManager )
      -> void
  {
    m_fragments.reserve( capacity );
    m_wallShard = assetManager.loadModel( "wall-shard" );
    m_wallChip = assetManager.loadModel( "wall-chip" );
    // A small fixed set of proportions keeps scattered pieces instanceable.
    const auto shard = [ & ]( const char* surface, glm::vec3 size ) -> Model
    {
      return boxes.boxModel( surface, size, .75F );
    };
    m_shards[ std::to_underlying( FragmentKind::Wood ) ] = {
        .m_shapes = { m_wallShard, m_wallChip,
                      shard( "beam", { .07F, .025F, .039F } ) },
        .m_surface = boxes.loadMaterial( "beam" ) };
    m_shards[ std::to_underlying( FragmentKind::Metal ) ] = {
        .m_shapes = { m_wallShard, m_wallChip,
                      shard( "iron", { .05F, .043F, .078F } ) },
        .m_surface = boxes.loadMaterial( "iron" ) };
    const auto sliver = assetManager.loadModel( "glass-shard" );
    m_shards[ std::to_underlying( FragmentKind::Glass ) ].m_shapes = {
        sliver, sliver, sliver };
    m_shards[ std::to_underlying( FragmentKind::Leaves ) ].m_shapes = {
        shard( "rail", { .19F, .023F, .022F } ),
        shard( "beam", { .1F, .02F, .026F } ),
        shard( "rail", { .075F, .025F, .026F } ) };
  }

  auto Debris::wallFragment( bool small ) const -> Model
  {
    return small ? m_wallChip : m_wallShard;
  }

  auto Debris::launch( Model model, glm::vec3 origin, glm::vec3 velocity,
                       glm::vec3 spin, float floor, glm::vec3 rotation,
                       std::shared_ptr< const engine::game::Material > surface,
                       Flight flight ) -> void
  {
    if ( m_fragments.size() == capacity )
      m_fragments.erase( m_fragments.begin(), m_fragments.begin() + 32 );
    auto body =
        std::make_unique< engine::game::ModelEntity >( std::move( model ) );
    if ( surface )
      body->setMaterialOverride( std::move( surface ) );
    body->setCastsShadow( false );
    body->setPosition( origin );
    body->setRotation( rotation );
    body->setVelocity( velocity );
    body->setAngularVelocity( spin );
    const auto height = floor + .5F * body->naturalDimensions().y;
    m_fragments.push_back( { .m_body = std::move( body ),
                             .m_restHeight = height,
                             .m_remaining = flight.m_lifetime,
                             .m_trace = flight.m_trace } );
  }

  auto Debris::burst( FragmentKind kind, glm::vec3 center, glm::vec3 size,
                      float yaw, glm::vec3 impact, const Shards& shards )
      -> void
  {
    const auto& shapes = shards.m_shapes.front()
                             ? shards
                             : m_shards[ std::to_underlying( kind ) ];
    const int count =
        kind == FragmentKind::Leaves
            ? 6
            : 3 * std::clamp( static_cast< int >( glm::length( size ) * 11.F ),
                              12, 48 );
    scatter( shapes, count, center, size, yaw, impact );
  }

  auto Debris::scatter( const Shards& shards, int count, glm::vec3 center,
                        glm::vec3 size, float yaw, glm::vec3 impact ) -> void
  {
    const float c = std::cos( yaw ), s = std::sin( yaw );
    std::uniform_real_distribution< float > spread{ -1, 1 };
    const auto randomVector = [ & ]() -> glm::vec3
    {
      return { spread( m_random ), spread( m_random ), spread( m_random ) };
    };
    for ( int i = 0; i < count; ++i )
    {
      const auto fraction = static_cast< std::size_t >( i % 3 );
      auto delta = randomVector() * size * .43F;
      const auto origin =
          center + glm::vec3{ c * delta.x + s * delta.z, delta.y,
                              -s * delta.x + c * delta.z };
      const bool fine = fraction == 2;
      auto speed =
          randomVector() * ( fine ? 5.F : 2.6F ) + ( origin - impact ) * 1.3F;
      speed.y = 1.6F + std::abs( speed.y ) * .85F;
      launch( shards.m_shapes[ fraction ], origin, speed, randomVector() * 17.F,
              .04F, randomVector() * 2.F, shards.m_surface );
    }
  }

  auto Debris::update( const engine::game::Level& level, float dt ) -> void
  {
    for ( auto& fragment : m_fragments )
    {
      auto& body = *fragment.m_body;
      fragment.m_remaining -= dt;
      auto velocity = body.velocity();
      if ( velocity != glm::vec3{} )
      {
        velocity.y -= 12.F * dt;
        auto next = body.position() + velocity * dt;
        float rest = fragment.m_restHeight;
        if ( fragment.m_trace )
        {
          // Sweep the centre before advancing. Even a fast chip can hit
          // a thin pane between ticks. Use the live shapes after a breach.
          if ( const auto hit = level.traceSegment( body.position(), next ) )
          {
            const auto normal = hit->m_normal;
            next = hit->m_point + normal * .002F;
            if ( normal.y > .9F )
              rest = std::max(
                  rest, hit->m_point.y + .5F * body.naturalDimensions().y );
            else
              velocity -= 1.32F * glm::dot( velocity, normal ) * normal;
          }
        }
        if ( next.y <= rest )
        {
          next.y = rest;
          if ( velocity.y < -2.4F )
          {
            velocity *= .44F;
            velocity.y *= -.61F;
            body.setAngularVelocity( body.angularVelocity() * .4F );
          }
          else
          {
            velocity = {};
            body.setRotation( { 0, body.rotation().y, 0 } );
            body.setAngularVelocity( {} );
          }
        }
        body.setVelocity( velocity );
        body.setPosition( next );
        body.setRotation( body.rotation() + body.angularVelocity() * dt );
      }
      body.setOpacity( std::clamp( fragment.m_remaining * 3.F, 0.F, 1.F ) );
    }
    std::erase_if( m_fragments,
                   []( const Fragment& f ) -> bool
                   {
                     return f.m_remaining <= 0.F;
                   } );
  }

  auto Debris::draw( engine::game::RenderSubmissionInterface& renderer ) const
      -> void
  {
    for ( const auto& fragment : m_fragments )
      fragment.m_body->draw( renderer );
  }
}  // namespace chaingore
