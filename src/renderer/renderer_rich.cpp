#include "renderer/renderer_rich.h"

#include <algorithm>
#include <glm/common.hpp>
#include <glm/ext/matrix_float3x3.hpp>
#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/ext/quaternion_common.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/gtc/quaternion.hpp>

#include "engine/game/camera.h"
#include "engine/game/entity.h"
#include "renderer/renderer_basic.h"

namespace renderer
{
  auto RendererRich::render( double alpha ) -> void
  {
    m_alpha = static_cast< float >( std::clamp( alpha, 0.0, 1.0 ) );
    RendererBasic::render( alpha );
  }

  auto RendererRich::poseVariesWithinTick( const engine::game::Entity& entity ) const -> bool
  {
    const auto* old = entity.oldState();

    return old->position() != entity.position() ||
           old->rotation() != entity.rotation();
  }

  auto RendererRich::entityTransform( const engine::game::Entity& entity ) const -> glm::mat4
  {
    const auto* old = entity.oldState();
    const auto currentPosition = entity.position();
    const auto currentRotation = entity.rotation();

    if ( m_alpha >= 1.0F || old == &entity )
      return transform( currentPosition, currentRotation );

    if ( m_alpha <= 0.0F )
      return transform( old->position(), old->rotation() );

    const auto position = glm::mix( old->position(), currentPosition, m_alpha );

    if ( old->rotation() == currentRotation )
      return transform( position, currentRotation );

    // Spherical interpolation follows the shortest rotation, including
    // wraparound at +/- pi. Preserve the existing Y/X/Z Euler convention.
    const auto from = glm::quat_cast( glm::mat3{ transform( glm::vec3{ 0.0F }, old->rotation() ) } );
    const auto to = glm::quat_cast( glm::mat3{ transform( glm::vec3{ 0.0F }, currentRotation ) } );
    return glm::translate( glm::mat4{ 1.0F }, position ) *
           glm::mat4_cast( glm::slerp( from, to, m_alpha ) );
  }

  auto RendererRich::cameraView( const engine::game::Camera& camera ) const -> glm::mat4
  {
    const auto* old = camera.oldState();
    const auto currentView = camera.viewMatrix();

    if ( m_alpha >= 1.0F || old == &camera )
      return currentView;

    const auto oldView = old->viewMatrix();

    if ( m_alpha <= 0.0F )
      return oldView;

    // Interpolate the optical orientation rather than matrix entries or
    // Euler angles. This also handles follow cameras and vertical views.
    const auto from = glm::quat_cast( glm::mat3{ oldView } );
    const auto to = glm::quat_cast( glm::mat3{ currentView } );
    const auto position = glm::mix( old->position(), camera.position(), m_alpha );

    return glm::mat4_cast( glm::slerp( from, to, m_alpha ) ) *
           glm::translate( glm::mat4{ 1.0F }, -position );
  }
}  // namespace renderer
