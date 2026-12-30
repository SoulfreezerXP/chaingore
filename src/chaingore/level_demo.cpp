#include "level_demo.h"

#include <glm/ext/quaternion_float.hpp>
#include <glm/ext/quaternion_trigonometric.hpp>
#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <string_view>
#include <utility>

#include "engine/game/asset_manager_interface.h"
#include "engine/game/model.h"
#include "engine/game/model_shape.h"
#include "engine/game_ext/entity.h"
#include "engine/game_ext/entity_state.h"
#include "engine/game_ext/level.h"
#include "engine/game_ext/light.h"
#include "engine/game_ext/model_entity.h"
#include "engine/game_ext/scene_renderer.h"
#include "engine/game_ext/trigger_message.h"
#include "player.h"

namespace chaingore
{
  namespace
  {
    using namespace engine::game_ext;
    using engine::game::AssetManagerInterface;

    // The top face of the procedural meadow is the level's zero height.
    class Ground final : public Entity
    {
    public:
      explicit Ground( AssetManagerInterface& assets )
          : Entity{ initialState() },
            m_model{ assets.createModel(
                "demo-ground", engine::game::ModelShape::Box, size,
                assets.loadMaterial( "meadow" ), size / 2.5F ) }
      {
      }

    protected:
      auto draw( SceneRenderer& renderer, const RenderStates& states ) const
          -> void override
      {
        renderer.submitModel( *m_model, states );
        renderer.submitDebug( states.m_current, m_model.get() );
      }

    private:
      static constexpr glm::vec3 size{ 140.F, .08F, 140.F };
      std::shared_ptr< const engine::game::Model > m_model;

      static auto initialState() -> EntityState
      {
        EntityState state;
        state.m_transform.m_position.y = -.5F * size.y;
        state.m_geometry.m_dimensions = size;
        state.m_geometry.m_collisionMesh.push_back( { .m_dimensions = size } );
        return state;
      }
    };

    auto addLighting( Level& level ) -> void
    {
      level.add( std::make_unique< Light >(
          LightSettings{ .m_type = LightType::Ambient,
                         .m_color = { .59F, .71F, 1.F },
                         .m_intensity = .62F } ) );
      level.add( std::make_unique< Light >(
          LightSettings{ .m_type = LightType::Directional,
                         .m_color = { 1.F, .69F, .43F },
                         .m_intensity = 1.45F },
          TransformState{ .m_rotation =
                              glm::quat{ glm::vec3{ .41F, .52F, 0.F } } } ) );
      level.add( std::make_unique< Light >(
          LightSettings{ .m_type = LightType::Point,
                         .m_color = { 1.F, .76F, .57F },
                         .m_intensity = 2.2F,
                         .m_radius = 4.F },
          TransformState{ .m_position = { -1.24F, 1.56F, 1.4F } } ) );
    }

    auto addClearing( Level& level, AssetManagerInterface& assets ) -> void
    {
      const auto place = [ &assets, &level ]( std::string_view name, float x,
                                              float z, float yaw,
                                              bool walkable ) -> void
      {
        const auto model = assets.loadModel( name );
        auto initial = ModelEntity::initialState( *model );
        initial.m_transform.m_position = {
            x, model->naturalDimensions().y * .5F, z };
        initial.m_transform.m_rotation =
            glm::angleAxis( yaw, glm::vec3{ 0.F, 1.F, 0.F } );
        initial.m_appearance.m_castsShadow = true;
        Entity::setAllCollisionShapesAttribute(
            initial, CollisionShapeAttribute::Walkable, walkable );
        level.add(
            std::make_unique< ModelEntity >( model, std::move( initial ) ) );
      };

      place( "club-chair", 0.F, 0.F, -.46F, true );

      const auto placeTree = [ &place ]( std::string_view name, float x,
                                         float z, float yaw ) -> void
      {
        place( name, x, z, yaw, false );
      };
      placeTree( "elder", -2.35F, -1.7F, .7F );
      placeTree( "sapling", 2.68F, -1.42F, -.4F );
      placeTree( "elder", 2.25F, -6.8F, .8F );
      placeTree( "sapling", -3.2F, -9.1F, .35F );
      placeTree( "elder", -6.1F, -10.8F, 1.5F );
      placeTree( "sapling", 6.4F, -11.2F, 1.8F );
      placeTree( "elder", -1.6F, -15.6F, -1.2F );
      placeTree( "elder", 9.2F, -15.F, 1.2F );
      placeTree( "sapling", -4.8F, -19.F, -.6F );
      placeTree( "elder", -11.8F, -20.1F, 2.F );
      placeTree( "sapling", 4.7F, -19.2F, .6F );

      // A staggered tree line behind the clearing.
      for ( int i = -5; i <= 5; ++i )
      {
        const auto x = static_cast< float >( i );
        placeTree( "black-pine", 4.3F * x + 1.8F,
                   -28.F + 2.7F * static_cast< float >( i % 3 ), x );
        placeTree( "elder", 5.1F * x - 1.2F,
                   -38.F + 1.7F * static_cast< float >( i % 4 ), -x );
      }
    }
  }  // namespace

  auto buildDemoLevel( Level& level, AssetManagerInterface& assets,
                       const PlayerInput& input ) -> EntityId
  {
    addLighting( level );
    level.add( std::make_unique< Ground >( assets ) );
    addClearing( level, assets );
    return addPlayer( level, assets, input, { -1.F, 0.F, 3.6F } );
  }
}  // namespace chaingore
