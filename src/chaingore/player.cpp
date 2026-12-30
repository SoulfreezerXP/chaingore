#include "player.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <glm/ext/quaternion_trigonometric.hpp>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/geometric.hpp>
#include <memory>
#include <numbers>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include "engine/game/animation.h"
#include "engine/game/asset_manager_interface.h"
#include "engine/game/model.h"
#include "engine/game_ext/camera.h"
#include "engine/game_ext/entity_state.h"
#include "engine/game_ext/level.h"
#include "engine/game_ext/model_entity.h"
#include "engine/game_ext/trigger_message.h"
#include "player_controls.h"

namespace chaingore
{
  namespace
  {
    using namespace engine::game_ext;
    using engine::game::Model;

    constexpr float pi = std::numbers::pi_v< float >;
    constexpr glm::vec3 up{ 0.F, 1.F, 0.F };
    constexpr glm::vec3 forward{ 0.F, 0.F, 1.F };

    auto clip( const Model& model, std::string_view name ) -> std::uint32_t
    {
      const auto& clips = model.data().m_animations;
      const auto found =
          std::ranges::find( clips, name, &engine::game::Animation::m_name );
      if ( found == clips.end() )
        throw std::runtime_error( "Missing player animation " +
                                  std::string{ name } );
      return static_cast< std::uint32_t >( found - clips.begin() );
    }

    auto steer( PhysicsState& physics, glm::vec2 target, float dt ) -> void
    {
      auto& velocity = physics.m_velocity;
      glm::vec2 current{ velocity.x, velocity.z };
      // A reversal cancels only the opposing component, preserving lateral
      // motion.
      if ( glm::length( target ) >= .05F )
      {
        const auto heading = glm::normalize( target );
        current -= heading * std::min( 0.F, glm::dot( current, heading ) );
        velocity.x = current.x;
        velocity.z = current.y;
      }

      constexpr float maxAcceleration = 110.F;
      const auto change = target - current;
      const auto acceleration =
          change / std::max( dt, glm::length( change ) / maxAcceleration );
      physics.m_acceleration.x = acceleration.x;
      physics.m_acceleration.z = acceleration.y;
    }

    class Player final : public ModelEntity
    {
    public:
      Player( const std::shared_ptr< const Model >& model,
              const PlayerInput& input, glm::vec3 center )
          : ModelEntity{
                model,
                TransformState{
                    .m_position = center,
                    .m_rotation = glm::angleAxis( pi + input.m_yaw, up ) },
                AnimationState{ .m_clipIndex = clip( *model, "Idle_Loop" ) },
                PhysicsState{ .m_mass = 80.F },
                AppearanceState{ .m_castsShadow = true } },
            m_input{ input },
            m_idle{ clip( *model, "Idle_Loop" ) },
            m_walk{ clip( *model, "Walk_Loop" ) },
            m_jog{ clip( *model, "Jog_Fwd_Loop" ) },
            m_sprint{ clip( *model, "Sprint_Loop" ) }
      {
      }

    protected:
      auto update( double deltaTime, const Level& level, EntityState& next )
          -> void override
      {
        const auto dt = static_cast< float >( deltaTime );
        if ( dt <= 0.F )
          return;

        const auto facing = glm::angleAxis( pi + m_input.m_yaw, up );
        const auto move = m_input.m_movement;
        const auto direction = facing * glm::vec3{ -move.x, 0.F, move.y };
        const float speed = m_input.m_walk     ? 1.9F
                            : m_input.m_sprint ? 6.F
                                               : 4.6F;
        const glm::vec2 target = glm::vec2{ direction.x, direction.z } * speed;
        const float desiredSpeed = glm::length( target );

        auto& rotation = next.m_transform.m_rotation;
        if ( !m_input.m_freeTurn )
          rotation = facing;
        else if ( desiredSpeed >= .05F )
        {
          constexpr float turnRate = pi / .1F;
          const auto heading = rotation * forward;
          const float yaw = std::atan2( heading.x, heading.z );
          const float turn = std::remainder(
              std::atan2( target.x, target.y ) - yaw, 2.F * pi );
          rotation = glm::angleAxis(
              yaw + std::clamp( turn, -turnRate * dt, turnRate * dt ), up );
        }

        const auto velocity = next.m_physics.m_velocity;
        steer( next.m_physics, target, dt );
        if ( next.m_animation )
          setGait( *next.m_animation, desiredSpeed,
                   std::hypot( velocity.x, velocity.z ) );
        ModelEntity::update( deltaTime, level, next );
      }

    private:
      const PlayerInput& m_input;
      const std::uint32_t m_idle;
      const std::uint32_t m_walk;
      const std::uint32_t m_jog;
      const std::uint32_t m_sprint;

      auto setGait( AnimationState& animation, float desired,
                    float actual ) const -> void
      {
        const auto play = [ &animation ]( std::uint32_t index,
                                          float rate ) -> void
        {
          if ( animation.m_clipIndex != index )
          {
            animation.m_clipIndex = index;
            animation.m_timeSeconds = 0.F;
          }
          animation.m_speed = rate;
        };

        if ( desired < .05F || actual < .05F )
          play( m_idle, 1.F );
        else if ( desired < 2.F )
          play( m_walk, actual );
        else if ( desired < 5.F )
          play( m_jog, actual / 5.8F );
        else
          play( m_sprint, actual / 8.9F );
      }
    };

    class PlayerCamera final : public Camera
    {
    public:
      PlayerCamera( EntityId player, const PlayerInput& input,
                    glm::vec3 center )
          : Camera{ view( center, input ), Projection::Perspective },
            m_player{ player },
            m_input{ input }
      {
      }

    protected:
      auto update( double, const Level& level, EntityState& next )
          -> void override
      {
        next.m_transform =
            view( level.state( m_player ).m_transform.m_position, m_input );
      }

    private:
      EntityId m_player;
      const PlayerInput& m_input;

      static auto view( glm::vec3 center, const PlayerInput& input )
          -> TransformState
      {
        const auto rotation =
            glm::angleAxis( pi + input.m_yaw, up ) *
            glm::angleAxis( input.m_pitch, glm::vec3{ 1.F, 0.F, 0.F } );
        return { .m_position = center + .4F * up - rotation * forward * 7.5F,
                 .m_rotation = rotation };
      }
    };
  }  // namespace

  auto addPlayer( Level& level, engine::game::AssetManagerInterface& assets,
                  const PlayerInput& input, glm::vec3 spawn ) -> EntityId
  {
    const auto model = assets.loadModel( "player" );
    const auto center = spawn + up * ( .5F * model->naturalDimensions().y );
    auto player = std::make_unique< Player >( model, input, center );
    const auto id = player->id();
    level.add( std::move( player ) );
    level.add( std::make_unique< PlayerCamera >( id, input, center ) );
    return id;
  }
}  // namespace chaingore
