#include "pickup.h"

#include <glm/ext/quaternion_trigonometric.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/geometric.hpp>
#include <memory>
#include <numbers>
#include <variant>

#include "engine/game/draw_interface.h"
#include "engine/game/entity.h"
#include "engine/game/entity_state.h"
#include "engine/game/level.h"
#include "engine/game/light.h"
#include "engine/game/model.h"
#include "engine/game/model_entity.h"
#include "engine/game/render_state.h"
#include "trigger_context.h"

namespace chaingore
{
  using namespace engine::game;
  namespace
  {
    auto pickup( const engine::game::Model& model, glm::vec3 position )
        -> EntityState
    {
      auto state = ModelEntity::initialState( model );
      setAllCollisionShapesAttribute( state.m_geometry,
                                      CollisionShapeAttribute::Solid, false );
      state.m_transform.m_position = position;
      state.m_transform.m_rotation =
          glm::angleAxis( std::numbers::pi_v< float >, glm::vec3{ 0, 1, 0 } );
      state.m_appearance.m_castsShadow = true;
      return state;
    }
  }  // namespace

  Pickup::Pickup( const std::shared_ptr< const engine::game::Model >& model,
                  glm::vec3 position, const Interaction& interaction,
                  TriggerContexts& contexts, TriggerContext item )
      : ModelEntity{ model, pickup( *model, position ) },
        m_interaction{ interaction },
        m_contexts{ contexts },
        m_item{ item },
        m_beacon{ .m_position = position + glm::vec3{ 0, .35F, 0 } }
  {
  }

  auto Pickup::draw( DrawInterface& renderer, const RenderStates& states ) const
      -> void
  {
    const RenderState beacon{ .m_transform = m_beacon,
                              .m_appearance = states.m_current.m_appearance,
                              .m_geometry = states.m_current.m_geometry,
                              .m_bones = {} };
    renderer.pushLight( { .m_type = LightType::Point,
                          .m_color = glm::vec3{ 1.F, .03F, .15F },
                          .m_intensity = 1.65F,
                          .m_radius = 1.65F,
                          .m_considersLightBlocking = false },
                        { .m_previous = beacon, .m_current = beacon } );
  }

  auto Pickup::inReach( const Level& level ) const -> bool
  {
    return chaingore::inReach( level, m_interaction.m_actor, id() );
  }

  auto inReach( const Level& level, EntityId actor, EntityId item ) -> bool
  {
    const auto& state = level.state( item );
    const auto distance =
        glm::distance( worldCenter( state.m_transform ),
                       worldCenter( level.state( actor ).m_transform ) );
    return state.m_appearance.m_visible && distance < 1.9F &&
           level.hasLineOfSight( item, actor );
  }

  auto Pickup::update( double, const Level& level, const EntityState& oldState,
                       UpdateState& newState ) -> void
  {
    if ( !oldState.m_appearance.m_visible || m_interaction.m_target != id() )
      return;
    m_contexts.send( level, m_interaction.m_actor, m_item );
    newState.setVisible( false );
    newState.setCollisionMesh( {} );
  }
}  // namespace chaingore
