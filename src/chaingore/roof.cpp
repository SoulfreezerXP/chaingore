#include "roof.h"

#include <algorithm>
#include <glm/common.hpp>
#include <glm/ext/quaternion_trigonometric.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/gtc/quaternion.hpp>
#include <utility>
#include <vector>

#include "engine/game/collision_mesh.h"
#include "engine/game/draw_interface.h"
#include "engine/game/entity.h"
#include "engine/game/entity_state.h"
#include "engine/game/level.h"
#include "engine/game/model.h"
#include "engine/game/render_state.h"
#include "engine/game/trigger_message.h"
#include "player_camera.h"
#include "player_controls.h"

namespace chaingore
{
  using namespace engine::game;
  namespace
  {
    auto interior( glm::vec3 centre, glm::vec3 size, float yaw, float entry,
                   float porch ) -> EntityState
    {
      EntityState state;
      state.m_transform.m_position = centre;
      state.m_transform.m_rotation =
          glm::angleAxis( yaw, glm::vec3{ 0, 1, 0 } );
      state.m_geometry.m_collisionMesh.push_back( { .m_dimensions = size } );
      if ( porch > 0 )
        state.m_geometry.m_collisionMesh.push_back(
            { .m_position = { 0, 0, ( size.z + porch ) * .5F },
              .m_dimensions = { entry, size.y, porch } } );
      setAllCollisionShapesAttribute( state.m_geometry,
                                      CollisionShapeAttribute::Solid, false );
      setAllCollisionShapesAttribute(
          state.m_geometry, CollisionShapeAttribute::ReceiveContacts, true );
      state.m_appearance.m_castsShadow = true;
      return state;
    }
  }  // namespace

  Roof::Roof( EntityId player, glm::vec3 centre, glm::vec3 size,
              std::vector< Panel > panels, const CameraInput& camera, float yaw,
              float entry, float porch )
      : Entity{ interior( centre, size, yaw, entry, porch ) },
        m_player{ player },
        m_panels{ std::move( panels ) },
        m_camera{ camera }
  {
    for ( auto& panel : m_panels )
    {
      panel.m_previous = panel.m_current;
      const auto& pose = panel.m_transform;
      const Model& model = *panel.m_model;
      const auto axes = glm::mat3_cast( pose.m_rotation );
      panel.m_bounds = { .m_center = pose.m_position,
                         .m_halfExtent = .5F * glm::abs( pose.m_scale ) *
                                         model.naturalDimensions(),
                         .m_axes = { axes[ 0 ], axes[ 1 ], axes[ 2 ] } };
    }
  }

  auto Roof::obscuresPlayer( const Level& level ) const -> bool
  {
    const auto centre = level.state( m_player ).m_transform.m_position;
    const auto eye = cameraEye( m_camera, centre );
    const auto chest =
        centre + glm::vec3{ 0, .28F * m_camera.m_playerHeight, 0 };
    for ( const auto& panel : m_panels )
      if ( intersectSegment( panel.m_bounds, eye, chest ) ||
           intersectSegment( panel.m_bounds, eye, centre ) )
        return true;
    return false;
  }

  auto Roof::update( double dt, const Level& level, const EntityState& oldState,
                     UpdateState& newState ) -> void
  {
    // The player can leave through a cut while the camera is still
    // behind the roof. Interior contacts can also hide it in onTrigger().
    const float step = m_firstTick || m_camera.m_view == View::Isometric
                           ? 1.F
                           : static_cast< float >( dt ) / .15F;
    m_firstTick = false;
    const float opacity = oldState.m_appearance.m_opacity;
    m_insideOpacity = std::max( 0.F, opacity - step );
    newState.setOpacity( m_camera.m_fadeRoofs && obscuresPlayer( level )
                             ? m_insideOpacity
                             : std::min( 1.F, opacity + step ) );
  }

  auto Roof::onTrigger( const std::vector< TriggerMessage >& messages,
                        TriggerState newState ) -> void
  {
    if ( m_camera.m_fadeRoofs &&
         std::ranges::any_of( messages,
                              [ this ]( const auto& event ) -> auto
                              {
                                return event.m_sourceId == m_player &&
                                       event.m_type == TriggerType::Contact;
                              } ) )
      newState.m_appearance.m_opacity = m_insideOpacity;
  }

  auto Roof::draw( DrawInterface& renderer, const RenderStates& states ) const
      -> void
  {
    for ( const auto& panel : m_panels )
    {
      const auto view = [ & ]( const RenderState& state,
                               AppearanceState& appearance ) -> RenderState
      {
        appearance.m_opacity = state.m_appearance.m_opacity;
        appearance.m_castsShadow = state.m_appearance.m_castsShadow;
        return { .m_transform = panel.m_transform,
                 .m_appearance = appearance,
                 .m_geometry = state.m_geometry,
                 .m_bones = {} };
      };
      renderer.pushModel(
          *panel.m_model,
          { .m_previous = view( states.m_previous, panel.m_previous ),
            .m_current = view( states.m_current, panel.m_current ) } );
    }
    renderer.pushDebug( states.m_current, nullptr );
  }
}  // namespace chaingore
