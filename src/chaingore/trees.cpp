#include "trees.h"

#include <algorithm>
#include <cmath>
#include <glm/ext/quaternion_trigonometric.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/geometric.hpp>
#include <memory>
#include <numbers>
#include <random>
#include <utility>
#include <vector>

#include "breakable.h"
#include "combat.h"
#include "engine/game/asset_manager_interface.h"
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
    constexpr glm::vec3 up{ 0, 1, 0 };
    constexpr float splitAngle = .84F;
  }  // namespace

  class Trees::Tree final : public ModelEntity
  {
  public:
    Tree( Trees& trees,
          const std::shared_ptr< const engine::game::Model >& model,
          EntityState state, int health )
        : ModelEntity{ model, std::move( state ) },
          m_trees{ trees },
          m_health{ health }
    {
    }

  protected:
    auto onTrigger( const std::vector< TriggerMessage >& messages,
                    TriggerState state ) -> void override
    {
      for ( const auto& hit : messages )
      {
        if ( m_health <= 0 )
          return;
        const auto* attack = receiveAttack( m_trees.m_contexts, hit, state );
        if ( !attack || attack->m_weapon == Weapon::Hand )
          continue;
        m_trees.m_feedback.push_back( { .m_effect = Effect::Wood,
                                        .m_position = hit.m_point,
                                        .m_amount = 8 } );
        m_health -= attack->m_damage;
        if ( m_health > 0 )
          continue;
        m_trees.m_feedback.push_back(
            { .m_effect = Effect::Crash, .m_position = hit.m_point } );
        m_axis = glm::cross( up, attack->m_direction );
        m_axis = glm::length( m_axis ) > 0.F ? glm::normalize( m_axis )
                                             : glm::vec3{ 1, 0, 0 };
        state.m_updatePolicy = UpdatePolicy::Near;
      }
    }

    auto update( double dt, const Level&, const EntityState& oldState,
                 UpdateState& state ) -> void override
    {
      // The cut releases the trunk. Its pivot stays at the root until it
      // splits.
      if ( m_progress == 0.F )
      {
        state.setCollisionMesh( {} );
        m_upright = oldState.m_transform.m_rotation;
      }
      m_progress =
          std::min( 1.F, m_progress + static_cast< float >( dt ) / .46F );
      const auto pitch = splitAngle * m_progress * ( .3F + .7F * m_progress );
      state.setRotation( glm::angleAxis( pitch, m_axis ) * m_upright );
      if ( m_progress >= 1.F )
      {
        state.setVisible( false );
        state.setUpdatePolicy( UpdatePolicy::Never );
        m_trees.m_felled.push_back( id() );
      }
    }

  private:
    Trees& m_trees;
    int m_health;
    float m_progress{};
    glm::vec3 m_axis{};
    glm::quat m_upright{ 1, 0, 0, 0 };
  };

  Trees::Trees( AssetManagerInterface& assets, TriggerContexts& contexts,
                Feedback& feedback )
      : m_contexts{ contexts },
        m_feedback{ feedback },
        m_log{ assets.loadModel( "sawn-log" ) },
        m_bough{ assets.loadModel( "sawn-bough" ) }
  {
  }

  auto Trees::plant( Level& level,
                     const std::shared_ptr< const engine::game::Model >& model,
                     glm::vec3 base, float yaw,
                     const std::shared_ptr< const Material >& bark, int health )
      -> EntityId
  {
    auto state = ModelEntity::initialState( *model );
    state.m_transform = { .m_position = base,
                          .m_rotation = glm::angleAxis( yaw, up ),
                          .m_pivot = -model->localCenter() };
    state.m_appearance.m_materialOverride = bark;
    state.m_appearance.m_castsShadow = true;
    state.m_updatePolicy = UpdatePolicy::Never;
    using enum CollisionShapeAttribute;
    setAllCollisionShapesAttribute( state.m_geometry, Walkable, false );
    setAllCollisionShapesAttribute( state.m_geometry, ReceiveContacts, true );
    setAllCollisionShapesAttribute( state.m_geometry, Hurtbox, true );
    auto tree =
        std::make_unique< Tree >( *this, model, std::move( state ), health );
    const auto id = tree->id();
    level.add( std::move( tree ) );
    return id;
  }

  auto Trees::addFallenWood( Level& level ) -> void
  {
    for ( const auto id : m_felled )
    {
      const auto& tree = level.state( id );
      const auto& root = tree.m_transform;
      const auto axis = root.m_rotation * up;
      const auto forward = glm::normalize( glm::vec3{ axis.x, 0, axis.z } );
      const auto side = glm::cross( up, forward );
      const auto yaw = std::atan2( forward.x, forward.z );
      const auto pitch = splitAngle - .5F * std::numbers::pi_v< float >;
      const auto orientation = glm::angleAxis( yaw, up ) *
                               glm::angleAxis( pitch, glm::vec3{ 1, 0, 0 } );
      const auto length = .61F * tree.m_geometry.m_dimensions.y;
      std::minstd_rand random{
          static_cast< std::minstd_rand::result_type >( id ) };
      std::uniform_real_distribution< float > vary{ 0.F, 1.F };
      // Leave room for the bottom corner of the tilted first log above ground.
      float distance = .5F * m_log->naturalDimensions().y / axis.y;
      for ( int i = 0; i < 4 && length - distance >= .45F; ++i )
      {
        const auto& model =
            i == 0 || ( length - distance >= m_log->naturalDimensions().z &&
                        vary( random ) > .37F )
                ? m_log
                : m_bough;
        const auto size = model->naturalDimensions();
        const auto along = distance + .5F * size.z;
        auto piece = ModelEntity::initialState( *model );
        piece.m_transform = { .m_position = root.m_position + along * axis,
                              .m_rotation = orientation };
        piece.m_appearance.m_materialOverride =
            tree.m_appearance.m_materialOverride;
        piece.m_appearance.m_castsShadow = true;
        setAllCollisionShapesAttribute(
            piece.m_geometry, CollisionShapeAttribute::Walkable, false );
        // Give each piece an initial spin towards horizontal. The level
        // integrates gravity and resolves contacts with the actual ground.
        const float lift = 1.F + .85F * vary( random ) - .46F * along;
        const float lateral =
            ( i % 2 == 0 ? 1.F : -1.F ) * ( 1.05F + 1.75F * vary( random ) );
        const float gravity = -level.gravity().y;
        const float height = along * axis.y - .5F * size.y;
        auto& motion = piece.m_physics;
        motion.m_mass = 1.F;
        motion.m_velocity =
            ( 1.15F + .48F * along ) * forward + lateral * side + lift * up;
        if ( gravity > 0.F )
        {
          const float flight =
              ( lift + std::sqrt( lift * lift + 2.F * gravity * height ) ) /
              gravity;
          motion.m_angularVelocity = ( -pitch / flight ) * side;
        }
        level.add( std::make_unique< Breakable >( model, std::move( piece ),
                                                  Breakable::Kind::Log,
                                                  m_contexts, m_feedback ) );
        distance += size.z + .02F;
      }
      m_feedback.push_back(
          { .m_effect = Effect::Splinter,
            .m_position = root.m_position + .56F * distance * axis,
            .m_amount = 32 } );
    }
    m_felled.clear();
  }
}  // namespace chaingore
