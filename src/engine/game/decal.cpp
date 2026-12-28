#include "engine/game/decal.h"

#include <algorithm>
#include <cmath>
#include <glm/common.hpp>
#include <glm/ext/matrix_float3x3.hpp>
#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/ext/vector_float4.hpp>
#include <glm/geometric.hpp>
#include <glm/matrix.hpp>
#include <vector>
#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtx/euler_angles.hpp>
#include <stdexcept>
#include <utility>

#include "engine/game/asset_id.h"
#include "engine/game/collidable.h"
#include "engine/game/entity.h"
#include "engine/game/render_submission_interface.h"
#include "engine/game/surface_hit.h"
#include "engine/game/texture.h"

namespace engine::game
{
  auto Decal::validate( const Style& style ) -> void
  {
    if ( !( style.m_size.x > 0 && style.m_size.y > 0 &&
            std::isfinite( style.m_size.x ) &&
            std::isfinite( style.m_size.y ) &&
            std::isfinite( style.m_lifetime ) && style.m_lifetime >= 0 &&
            style.m_fade >= 0 && style.m_fade <= style.m_lifetime ) )
      throw std::invalid_argument( "Invalid decal dimensions or lifetime" );
  }

  Decal::Decal( Style style ) : m_style{ std::move( style ) }
  {
    validate( m_style );
    setDimensions( { m_style.m_size, 0.F } );
  }

  auto Decal::color() const -> glm::vec4
  {
    auto color = m_style.m_color;
    if ( m_style.m_fade > 0 )
      color.a *=
          glm::smoothstep( 0.F, m_style.m_fade, m_style.m_lifetime - m_age );
    return color;
  }

  auto Decal::textureId() const -> AssetId
  {
    const Texture* texture = m_style.m_texture.get();
    return texture ? texture->id() : AssetId::None;
  }

  auto Decal::expired() const -> bool
  {
    return m_style.m_lifetime > 0 && m_age >= m_style.m_lifetime;
  }

  namespace
  {
    auto axes( glm::vec3 r ) -> glm::mat3
    {
      return glm::mat3{ glm::eulerAngleYXZ( r.y, r.x, r.z ) };
    }
  }  // namespace

  auto Decal::receiver() const -> const Entity*
  {
    return m_receiver;
  }

  auto Decal::project( const SurfaceHit& hit ) -> void
  {
    if ( !hit.m_entity || !hit.m_receivesDecals )
      throw std::invalid_argument( "Missing decal surface" );
    m_receiver = hit.m_entity;
    m_rotateWithEntity = hit.m_rotateWithEntity;
    const auto inverse = m_rotateWithEntity
                             ? glm::transpose( axes( m_receiver->rotation() ) )
                             : glm::mat3{ 1.F };
    m_localPoint = inverse * ( hit.m_point - m_receiver->position() );
    const auto normal = inverse * hit.m_normal;
    const auto up = inverse * hit.m_up;
    const auto right = glm::normalize( glm::cross( up, normal ) );
    m_localFrame = { right, glm::cross( normal, right ), normal };
    followSurface();
  }

  auto Decal::followSurface() -> void
  {
    const auto basis =
        m_rotateWithEntity ? axes( m_receiver->rotation() ) : glm::mat3{ 1.F };
    setPosition( m_receiver->position() + basis * m_localPoint );
    glm::vec3 angles{};
    glm::extractEulerAngleYXZ( glm::mat4{ basis * m_localFrame }, angles.y,
                               angles.x, angles.z );
    setRotation( angles );
  }

  auto Decal::appendClips( std::vector< glm::vec4 >& clips ) const -> void
  {
    const glm::vec2 half = .5F * m_style.m_size;
    if ( !m_receiver )
    {
      clips.emplace_back( -half, half );
      return;
    }
    const auto* body = dynamic_cast< const Collidable* >( m_receiver );
    if ( !body )
      return;
    // Read the current boxes at submission. A cut can replace them after
    // the level update and before this draw, including in the impact tick.
    const auto inverse = glm::transpose( m_localFrame );
    for ( const auto& shape : body->collisionShapes() )
    {
      if ( !shape.m_blocking || !shape.m_receivesDecals ||
           shape.m_rotateWithEntity != m_rotateWithEntity )
        continue;
      const auto center = inverse * ( shape.m_position - m_localPoint );
      const auto frame = inverse * axes( shape.m_rotation );
      // A replacement run must still have its edges aligned with the mark.
      // An enclosing AABB of a tilted surface would paint empty corners.
      const auto aligned = []( glm::vec3 v ) -> bool
      {
        const auto a = glm::abs( v );
        return std::max( { a.x, a.y, a.z } ) > .999999F;
      };
      if ( !aligned( frame[ 0 ] ) || !aligned( frame[ 1 ] ) ||
           !aligned( frame[ 2 ] ) )
        continue;
      const auto size = shape.m_dimensions * .5F;
      const auto extent = glm::abs( frame[ 0 ] ) * size.x +
                          glm::abs( frame[ 1 ] ) * size.y +
                          glm::abs( frame[ 2 ] ) * size.z;
      if ( std::abs( center.z + extent.z ) > .0001F )
        continue;
      const auto lo = glm::max( -half, glm::vec2{ center - extent } );
      const auto hi = glm::min( half, glm::vec2{ center + extent } );
      if ( lo.x < hi.x && lo.y < hi.y )
        clips.emplace_back( lo, hi );
    }
  }

  auto Decal::update( double deltaTime ) -> void
  {
    if ( m_receiver )
      followSurface();
    if ( m_style.m_lifetime > 0 )
      m_age += static_cast< float >( deltaTime );
  }

  auto Decal::draw( RenderSubmissionInterface& renderer ) const -> void
  {
    if ( !expired() && ( !m_receiver || m_receiver->isVisible() ) )
      renderer.pushDecal( this );
  }
}  // namespace engine::game
