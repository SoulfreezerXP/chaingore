#pragma once

#include <array>
#include <cmath>
#include <cstdint>
#include <glm/ext/vector_float3.hpp>
#include <map>
#include <memory>
#include <numbers>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>

#include "breakable.h"
#include "chaingore/debris.h"
#include "chaingore/destructible.h"
#include "engine/game/asset_manager_interface.h"
#include "engine/game/collidable_model_entity.h"
#include "engine/game/entity.h"
#include "engine/game/level.h"
#include "engine/game/light.h"
#include "engine/game/mesh.h"
#include "engine/game/model.h"
#include "engine/game/model_entity.h"
#include "engine/game/model_shape.h"
#include "falling_tree.h"

namespace chaingore
{
  inline constexpr float quarterTurn = std::numbers::pi_v< float > / 2.0F;

  // Reuse identical boxes during level construction and later cuts.
  class BoxModels
  {
  public:
    explicit BoxModels( engine::game::AssetManagerInterface& assetManager )
        : m_assetManager{ assetManager }
    {
    }

    BoxModels( const BoxModels& ) = delete;
    auto operator=( const BoxModels& ) -> BoxModels& = delete;
    BoxModels( BoxModels&& ) = delete;
    auto operator=( BoxModels&& ) -> BoxModels& = delete;

    auto boxModel( std::string_view surface, glm::vec3 size,
                   float repeatMetres )
        -> std::shared_ptr< const engine::game::Model >
    {
      return boxModel( surface, size, size / repeatMetres, {} );
    }

    auto boxModel( std::string_view surface, glm::vec3 size,
                   glm::vec3 surfaceUvExtents,
                   engine::game::BoxUvRegion region )
        -> std::shared_ptr< const engine::game::Model >
    {
      // Equal-sized pieces can sample different parts of the original face.
      const auto xyz = []( glm::vec3 v ) -> Axes
      {
        return { v.x, v.y, v.z };
      };
      const BoxKey key{ surface, xyz( size ), xyz( surfaceUvExtents ),
                        xyz( region.m_min ), xyz( region.m_max ) };
      if ( const auto found = m_boxes.find( key ); found != m_boxes.end() )
        if ( auto live = found->second.lock() )
          return live;

      // Reclaim expired keys incrementally as new cut shapes arrive.
      for ( int i = 0; i < 2 && !m_boxes.empty(); ++i )
      {
        if ( m_cursor == m_boxes.end() )
          m_cursor = m_boxes.begin();
        if ( m_cursor->second.expired() )
          m_cursor = m_boxes.erase( m_cursor );
        else
          ++m_cursor;
      }

      // Each mask spans the original face once, even after a cut.
      static std::uint64_t nextBox{};
      auto model = m_assetManager.createModel(
          "farm-block-" + std::to_string( nextBox++ ),
          engine::game::ModelShape::Box, size,
          m_assetManager.loadMaterial( surface ), surfaceUvExtents,
          glm::vec3{ 1.0F }, region );
      m_boxes.insert_or_assign( key, model );
      return model;
    }

  private:
    using Axes = std::array< float, 3 >;
    using BoxKey = std::tuple< std::string, Axes, Axes, Axes, Axes >;
    engine::game::AssetManagerInterface& m_assetManager;
    std::map< BoxKey, std::weak_ptr< const engine::game::Model > > m_boxes;
    decltype( m_boxes )::iterator m_cursor{ m_boxes.end() };
  };

  // Construction helpers for this level. The level owns every placed object.
  class Scenery
  {
  public:
    Scenery( engine::game::Level& level,
             engine::game::AssetManagerInterface& assetManager,
             Destruction& destruction )
        : m_level{ level },
          m_assetManager{ assetManager },
          m_destruction{ destruction },
          m_boxModels{ std::make_shared< BoxModels >( assetManager ) }
    {
      m_destruction.debris().prepare( *m_boxModels );
    }

    auto boxModels() -> std::shared_ptr< BoxModels >
    {
      return m_boxModels;
    }

    auto addDestructible( auto& target ) -> void
    {
      m_destruction.add( target );
    }

    auto boxModel( std::string_view surface, glm::vec3 size,
                   float repeatMetres )
        -> std::shared_ptr< const engine::game::Model >
    {
      return m_boxModels->boxModel( surface, size, repeatMetres );
    }

    auto box( std::string_view surface, glm::vec3 size, glm::vec3 center,
              glm::vec3 rotation = {}, float repeatMetres = 2.0F )
        -> engine::game::ModelEntity&
    {
      return place( boxModel( surface, size, repeatMetres ), center, rotation );
    }

    auto ground( std::string_view surface, glm::vec3 center, float width,
                 float yaw ) -> void
    {
      const glm::vec3 size{ width, .08F, width };
      center.y -= size.y * .5F;
      auto tile = std::make_unique< engine::game::CollidableModelEntity >(
          boxModel( surface, size, 2.5F ) );
      tile->setCollisionShapes( { { .m_dimensions = size } } );
      tile->setPosition( center );
      tile->setRotation( { 0, yaw, 0 } );
      tile->setCastsShadow( false );
      tile->setUpdatePolicy( engine::game::UpdatePolicy::Never );
      m_level.add( std::move( tile ) );
    }

    // Decorative models and damageable scenery share the same base convention.
    auto prop( std::string_view name, glm::vec3 base, float yaw = 0,
               std::string_view surface = {} ) -> engine::game::ModelEntity&
    {
      auto model = m_assetManager.loadModel( name );
      base.y += model->naturalDimensions().y * .5F;
      return place( std::move( model ), base, { 0, yaw, 0 }, surface );
    }

    auto breakable( std::string_view name, glm::vec3 base, float yaw,
                    std::string_view surface, glm::vec3 collider,
                    FragmentKind kind = FragmentKind::Wood,
                    float colliderYaw = 0.F ) -> Breakable&
    {
      auto body = std::make_unique< Breakable >(
          m_assetManager.loadModel( name ), kind );
      if ( !surface.empty() )
        body->setMaterialOverride( m_assetManager.loadMaterial( surface ) );
      const float halfHeight = body->naturalDimensions().y * .5F;
      base.y += halfHeight;
      body->setPosition( base );
      body->setRotation( { 0, yaw, 0 } );
      if ( collider.x > 0 )
        body->setCollisionShapes(
            { { .m_position = { 0, collider.y * .5F - halfHeight, 0 },
                .m_dimensions = collider,
                .m_rotation = { 0, colliderYaw, 0 } } } );
      return install( std::move( body ) );
    }

    auto tree( std::string_view name, glm::vec3 base, float yaw,
               glm::vec3 trunk, std::string_view surface = {} ) -> void
    {
      auto tree = std::make_unique< FallingTree >(
          m_assetManager.loadModel( name ),
          m_assetManager.loadModel( "sawn-log" ), base, yaw, trunk );
      if ( !surface.empty() )
        tree->setMaterialOverride( m_assetManager.loadMaterial( surface ) );
      install( std::move( tree ) );
    }

    auto post( std::string_view surface, glm::vec3 center, float yaw,
               glm::vec3 size ) -> Breakable&
    {
      auto body = std::make_unique< Breakable >( boxModel( surface, size, 2.F ),
                                                 FragmentKind::Metal );
      body->setPosition( center );
      body->setRotation( { 0, yaw, 0 } );
      body->setCollisionShapes( { { .m_dimensions = size } } );
      return install( std::move( body ) );
    }

    auto light( engine::game::LightType type, glm::vec3 color, float intensity,
                glm::vec3 position = {}, float radius = 0.0F,
                glm::vec3 rotation = {}, bool shadow = false )
        -> engine::game::Light&
    {
      auto light = std::make_unique< engine::game::Light >();
      light->setType( type );
      light->setPosition( position );
      light->setRadius( radius );
      light->setRotation( rotation );
      light->setIntensity( intensity );
      light->setColor( color );
      light->setConsidersLightBlocking( shadow );
      light->setUpdatePolicy( engine::game::UpdatePolicy::Never );
      auto& result = *light;
      m_level.add( std::move( light ) );
      return result;
    }

    auto fire( glm::vec3 base ) -> void
    {
      auto& barrel = breakable( "drum", base, 0.0F, {}, { .64F, .94F, .61F },
                                FragmentKind::Metal );
      auto& flames =
          prop( "embers", base + glm::vec3{ 0, .85F, 0 }, .78F, "bonfire" );
      flames.setCastsShadow( false );
      barrel.attachChild( flames );
      auto glow = std::make_unique< Firelight >();
      glow->setColor( { 1, .32F, .085F } );
      glow->setPosition( base + glm::vec3{ 0, 1.28F, 0 } );
      glow->setRadius( 4.75F );
      glow->setConsidersLightBlocking( false );
      auto& light = *glow;
      m_level.add( std::move( glow ) );
      barrel.attachChild( light );
    }

    auto level() -> engine::game::Level&
    {
      return m_level;
    }

  private:
    class Firelight final : public engine::game::Light
    {
    public:
      auto update( double deltaTime ) -> void override
      {
        if ( !isVisible() )
        {
          setUpdatePolicy( engine::game::UpdatePolicy::Never );
          return;
        }
        m_time += deltaTime;
        setIntensity( static_cast< float >( 2.35 +
                                            .18 * std::sin( m_time * 8.7 ) +
                                            .13 * std::sin( m_time * 17.3 ) ) );
      }

    private:
      double m_time{};
    };

    engine::game::Level& m_level;
    engine::game::AssetManagerInterface& m_assetManager;
    Destruction& m_destruction;
    std::shared_ptr< BoxModels > m_boxModels;

    auto install( std::unique_ptr< Breakable > item ) -> Breakable&
    {
      auto& result = *item;
      m_level.add( std::move( item ) );
      addDestructible( result );
      return result;
    }

    auto place( std::shared_ptr< const engine::game::Model > model,
                glm::vec3 center, glm::vec3 rotation,
                std::string_view surface = {} ) -> engine::game::ModelEntity&
    {
      auto item =
          std::make_unique< engine::game::ModelEntity >( std::move( model ) );
      if ( !surface.empty() )
        item->setMaterialOverride( m_assetManager.loadMaterial( surface ) );
      item->setPosition( center );
      item->setRotation( rotation );
      item->setUpdatePolicy( engine::game::UpdatePolicy::Never );
      auto& result = *item;
      m_level.add( std::move( item ) );
      return result;
    }
  };
}  // namespace chaingore
