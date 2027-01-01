#include "bat.h"

#include <cmath>
#include <glm/ext/quaternion_trigonometric.hpp>
#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <numbers>

#include "engine/game/entity.h"
#include "engine/game/entity_state.h"
#include "engine/game/level.h"
#include "engine/game/model.h"
#include "engine/game/model_entity.h"

namespace chaingore
{
  using namespace engine::game;
  namespace
  {
    auto orbit( glm::vec3 roost, float phase ) -> TransformState
    {
      const auto x = std::sin( phase ), z = std::cos( phase );
      return { .m_position =
                   roost + glm::vec3{ 3.4F * x, .42F * std::sin( phase * 3.F ),
                                      2.6F * z },
               .m_rotation = glm::angleAxis( std::atan2( 3.4F * z, -2.6F * x ),
                                             glm::vec3{ 0, 1, 0 } ) };
    }

    auto flying( const engine::game::Model& model, glm::vec3 roost,
                 float phase ) -> EntityState
    {
      auto state = ModelEntity::initialState(
          model,
          AnimationState{ .m_clipIndex = model.getAnimationIdByName( "Fly" ),
                          .m_timeSeconds = phase * .06F } );
      state.m_transform = orbit( roost, phase );
      setAllCollisionShapesAttribute( state.m_geometry,
                                      CollisionShapeAttribute::Solid, false );
      return state;
    }
  }  // namespace

  Bat::Bat( const std::shared_ptr< const engine::game::Model >& model,
            glm::vec3 roost, float phase )
      : ModelEntity{ model, flying( *model, roost, phase ) },
        m_roost{ roost },
        m_phase{ phase }
  {
  }

  auto Bat::update( double dt, const Level& level, const EntityState& oldState,
                    UpdateState& newState ) -> void
  {
    m_phase = std::fmod( m_phase + static_cast< float >( dt ) * 1.6F,
                         2.F * std::numbers::pi_v< float > );
    newState.setTransform( orbit( m_roost, m_phase ) );
    ModelEntity::update( dt, level, oldState, newState );
  }
}  // namespace chaingore
