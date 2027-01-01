#include "engine/game/decal.h"

#include <algorithm>
#include <cmath>
#include <glm/common.hpp>
#include <glm/ext/matrix_float3x3.hpp>
#include <glm/ext/quaternion_common.hpp>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/ext/vector_float4.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/matrix.hpp>
#include <stdexcept>
#include <utility>
#include <vector>

#include "engine/game/asset_id.h"
#include "engine/game/draw_interface.h"
#include "engine/game/entity_state.h"
#include "engine/game/level.h"
#include "engine/game/render_state.h"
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

  Decal::Decal( const Level& level, const SurfaceHit& hit, Style style )
      : m_style{ std::move( style ) },
        m_receiver{ hit.m_entityId },
        m_rotateWithEntity{ hit.m_rotateWithEntity }
  {
    validate( m_style );
    const auto& pose = level.state( m_receiver ).m_transform;
    const auto inverse = m_rotateWithEntity ? glm::conjugate( pose.m_rotation )
                                            : glm::quat{ 1, 0, 0, 0 };
    // Store the anchor in unscaled local coordinates. Its printed size
    // stays in world units, including when a wall is cut or resized.
    m_localPoint = inverse * ( hit.m_point - pose.m_position );
    for ( int axis = 0; axis < 3; ++axis )
      if ( pose.m_scale[ axis ] != 0.F )
        m_localPoint[ axis ] /= pose.m_scale[ axis ];
    const auto right = glm::cross( hit.m_up, hit.m_normal );
    m_localRotation =
        inverse * glm::quat_cast( glm::mat3{ right, hit.m_up, hit.m_normal } );
    update( level, 0.F );
    m_previous = m_current;
  }

  auto Decal::color() const -> glm::vec4
  {
    auto color = m_style.m_color;
    if ( m_style.m_fade > 0 )
      color.a *=
          glm::smoothstep( 0.F, m_style.m_fade, m_style.m_lifetime - m_age );
    color.a *= m_opacity;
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

  auto Decal::update( const Level& level, float dt ) -> void
  {
    m_age += dt;
    const auto& owner = level.state( m_receiver );
    const auto& pose = owner.m_transform;
    const auto basis =
        m_rotateWithEntity ? pose.m_rotation : glm::quat{ 1, 0, 0, 0 };
    m_previous = m_current;
    m_current.m_position =
        pose.m_position + basis * ( pose.m_scale * m_localPoint );
    m_current.m_rotation = basis * m_localRotation;
    m_opacity =
        owner.m_appearance.m_visible ? owner.m_appearance.m_opacity : 0.F;
    m_clips.clear();

    // Re-evaluate the visible face after cuts. Do not retain a shape index.
    const auto inverse =
        glm::transpose( glm::mat3_cast( m_current.m_rotation ) );
    const auto half = m_style.m_size * .5F;
    const auto clip = [ & ]( const CollisionShape& shape ) -> void
    {
      const auto box = worldOrientedBox( renderState( owner ), shape );
      const auto center = inverse * ( box.m_center - m_current.m_position );
      const auto frame = inverse * glm::mat3{ box.m_axes[ 0 ], box.m_axes[ 1 ],
                                              box.m_axes[ 2 ] };
      // A replacement run must still have its edges aligned with the mark.
      // An enclosing AABB of a tilted surface would paint empty corners.
      const auto aligned = []( glm::vec3 v ) -> bool
      {
        const auto a = glm::abs( v );
        return std::max( { a.x, a.y, a.z } ) > .999999F;
      };
      if ( !aligned( frame[ 0 ] ) || !aligned( frame[ 1 ] ) ||
           !aligned( frame[ 2 ] ) )
        return;
      const auto size = box.m_halfExtent;
      const auto extent = glm::abs( frame[ 0 ] ) * size.x +
                          glm::abs( frame[ 1 ] ) * size.y +
                          glm::abs( frame[ 2 ] ) * size.z;
      if ( std::abs( center.z + extent.z ) > .0001F )
        return;
      const auto lo = glm::max( -half, glm::vec2{ center - extent } );
      const auto hi = glm::min( half, glm::vec2{ center + extent } );
      if ( lo.x < hi.x && lo.y < hi.y )
        m_clips.emplace_back( lo, hi );
    };
    if ( owner.m_appearance.m_decalSurface == DecalSurface::Box )
      clip( { .m_dimensions = owner.m_geometry.m_dimensions } );
    else if ( owner.m_appearance.m_decalSurface == DecalSurface::CollisionMesh )
      for ( const auto& shape : owner.m_geometry.m_collisionMesh )
        if ( shape.m_rotateWithEntity == m_rotateWithEntity &&
             hasCollisionShapeAttribute( shape,
                                         CollisionShapeAttribute::Solid ) )
          clip( shape );
  }

  auto Decal::draw( DrawInterface& renderer ) const -> void
  {
    if ( !expired() && m_opacity > 0.F && !m_clips.empty() )
      renderer.pushDecal( *this );
  }
}  // namespace engine::game
