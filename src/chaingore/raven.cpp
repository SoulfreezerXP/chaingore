#include "raven.h"

#include <algorithm>
#include <glm/ext/quaternion_trigonometric.hpp>
#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <utility>
#include <vector>

#include "combat.h"
#include "engine/game/entity.h"
#include "engine/game/entity_state.h"
#include "engine/game/level.h"
#include "engine/game/model.h"
#include "engine/game/model_entity.h"
#include "engine/game/trigger_message.h"
#include "trigger_context.h"

namespace chaingore
{
  using namespace engine::game;
  namespace
  {
    auto perched( const engine::game::Model& model, glm::vec3 perch,
                  float heading ) -> EntityState
    {
      auto state = ModelEntity::initialState(
          model, AnimationState{ .m_clipIndex =
                                     model.getAnimationIdByName( "Perch" ) } );
      state.m_transform.m_position =
          perch + glm::vec3{ 0, .5F * model.naturalDimensions().y, 0 };
      state.m_transform.m_rotation =
          glm::angleAxis( heading, glm::vec3{ 0, 1, 0 } );
      state.m_appearance.m_castsShadow = true;
      // The alarm covers the approach to the farmhouse below the ridge.
      auto& mesh = state.m_geometry.m_collisionMesh;
      mesh.push_back( { .m_position = { 0, -3.F, 0 },
                        .m_dimensions = { 10.F, 4.F, 11.F },
                        .m_rotateWithEntity = false } );
      setAllCollisionShapesAttribute( state.m_geometry,
                                      CollisionShapeAttribute::Solid, false );
      setCollisionShapeAttribute( state.m_geometry, mesh.size() - 1,
                                  CollisionShapeAttribute::ReceiveContacts,
                                  true );
      return state;
    }
  }  // namespace

  Raven::Raven( const std::shared_ptr< const engine::game::Model >& model,
                glm::vec3 perch, float heading, EntityId player,
                Feedback& feedback )
      : ModelEntity{ model, perched( *model, perch, heading ) },
        m_player{ player },
        m_fly{ getAnimationIdByName( "Fly" ) },
        m_feedback{ feedback }
  {
  }

  auto Raven::onTrigger( const std::vector< TriggerMessage >& messages,
                         TriggerState ) -> void
  {
    m_alarmed =
        std::ranges::any_of( messages,
                             [ this ]( const auto& event ) -> bool
                             {
                               return event.m_type == TriggerType::Contact &&
                                      event.m_sourceId == m_player;
                             } );
  }

  auto Raven::update( double dt, const Level& level,
                      const EntityState& oldState, UpdateState& newState )
      -> void
  {
    if ( !oldState.m_appearance.m_visible || !m_alarmed )
      return;
    if ( oldState.m_animation && oldState.m_animation->m_clipIndex != m_fly )
    {
      auto mesh = newState.geometry().m_collisionMesh;
      mesh.pop_back();
      newState.setCollisionMesh( std::move( mesh ) );
      setAnimation( newState, m_fly, 1.F, .09F );
      m_feedback.push_back( { .m_effect = Effect::Ravens,
                              .m_position = oldState.m_transform.m_position } );
    }
    const auto seconds = static_cast< float >( dt );
    m_flightTime += seconds;
    newState.setPosition( newState.transform().m_position +
                          newState.transform().m_rotation *
                              glm::vec3{ 0, 2.4F, 4.7F } * seconds );
    const auto opacity = std::clamp( 6.F - m_flightTime, 0.F, 1.F );
    newState.setOpacity( opacity );
    if ( opacity == 0.F )
    {
      newState.setVisible( false );
      newState.setGeometry( {} );
      newState.clearAnimation();
      return;
    }
    ModelEntity::update( dt, level, oldState, newState );
  }
}  // namespace chaingore
