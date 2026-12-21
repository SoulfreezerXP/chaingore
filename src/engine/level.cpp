#include "engine/level.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <glm/common.hpp>
#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/ext/vector_float4.hpp>
#include <glm/matrix.hpp>
#include <memory>
#include <stdexcept>
#include <utility>
#include <vector>

#include "engine/camera.h"
#include "engine/collision_handler.h"
#include "engine/entity.h"
#include "engine/light.h"
#include "engine/spatial_bounds.h"
#include "engine/trigger_event.h"

namespace engine
{
  namespace
  {
    auto corners( SpatialBounds bounds ) -> std::array< glm::vec3, 8 >
    {
      const auto lo = bounds.m_minimum;
      const auto hi = bounds.m_maximum;
      return { glm::vec3{ lo.x, lo.y, lo.z }, glm::vec3{ hi.x, lo.y, lo.z },
               glm::vec3{ lo.x, hi.y, lo.z }, glm::vec3{ hi.x, hi.y, lo.z },
               glm::vec3{ lo.x, lo.y, hi.z }, glm::vec3{ hi.x, lo.y, hi.z },
               glm::vec3{ lo.x, hi.y, hi.z }, glm::vec3{ hi.x, hi.y, hi.z } };
    }

    // Broad-phase bounds of the camera's expanded view frustum.
    auto viewBounds( const glm::mat4& viewProjection, float margin )
        -> SpatialBounds
    {
      const auto inverse = glm::inverse( viewProjection );
      SpatialBounds bounds{};
      bool first = true;
      for ( const auto point : corners(
                { .m_minimum = { -margin, -margin, -1.0F },
                  .m_maximum = { margin, margin, 1.0F } } ) )
      {
        const auto world = inverse * glm::vec4{ point, 1.0F };
        const auto position = glm::vec3{ world } / world.w;
        if ( first )
        {
          bounds = { .m_minimum = position, .m_maximum = position };
          first = false;
        }
        else
        {
          bounds.m_minimum = glm::min( bounds.m_minimum, position );
          bounds.m_maximum = glm::max( bounds.m_maximum, position );
        }
      }
      return bounds;
    }

    // Reject a box only when all eight corners lie outside the same plane.
    auto intersectsView( SpatialBounds bounds, const glm::mat4& viewProjection,
                         float margin ) -> bool
    {
      std::array< bool, 6 > outside{ true, true, true, true, true, true };
      for ( const auto point : corners( bounds ) )
      {
        const auto clip = viewProjection * glm::vec4{ point, 1.0F };
        outside[0] = outside[0] && clip.x < -clip.w * margin;
        outside[1] = outside[1] && clip.x > clip.w * margin;
        outside[2] = outside[2] && clip.y < -clip.w * margin;
        outside[3] = outside[3] && clip.y > clip.w * margin;
        outside[4] = outside[4] && clip.z < -clip.w;
        outside[5] = outside[5] && clip.z > clip.w;
      }
      return std::ranges::none_of( outside, []( bool value ) -> bool { return value; } );
    }
  }  // namespace

  Level::~Level()
  {
    for ( const auto& entity : m_entities )
      entity->m_level = nullptr;
  }

  auto Level::add( std::shared_ptr< Entity > entity ) -> void
  {
    if ( !entity || entity->m_level )
      throw std::invalid_argument( "Entity must belong to exactly one level" );

    m_entities.push_back( std::move( entity ) );
    auto& added = *m_entities.back();
    added.m_level = this;
    updateRegistration( added );
    updateModeChanged( added );
  }

  auto Level::updateRegistration( Entity& entity ) -> void
  {
    if ( dynamic_cast< Light* >( &entity ) )
      m_lightRegistry.set( entity, entity.visualBounds() );
    else
    {
      auto bounds = entity.visualBounds();
      // The shared grid must also cover colliders outside the visible mesh.
      if ( const auto collision = CollisionHandler::bounds( entity ) )
      {
        bounds.m_minimum = glm::min( bounds.m_minimum, collision->m_minimum );
        bounds.m_maximum = glm::max( bounds.m_maximum, collision->m_maximum );
      }
      m_entityRegistry.set( entity, bounds );
    }
  }

  auto Level::updateModeChanged( Entity& entity ) -> void
  {
    if ( entity.updateMode() == UpdateMode::Always )
      m_alwaysUpdate.insert_or_assign( entity.id(), &entity );
    else
      m_alwaysUpdate.erase( entity.id() );
  }

  auto Level::setActiveCamera( const std::shared_ptr< Camera >& camera ) -> void
  {
    if ( !camera || camera->m_level != this )
      throw std::invalid_argument( "Active camera must belong to the level" );

    m_activeCamera = camera;
  }

  auto Level::activeCamera() const -> std::shared_ptr< const Camera >
  {
    return m_activeCamera.lock();
  }

  auto Level::setAspectRatio( float aspectRatio ) -> void
  {
    if ( !std::isfinite( aspectRatio ) || aspectRatio <= 0.0F )
      throw std::invalid_argument( "Aspect ratio must be positive and finite" );
    m_aspectRatio = aspectRatio;
  }

  auto Level::collisionHandler() const -> const CollisionHandler&
  {
    return m_collisionHandler;
  }

  auto Level::collectInView( float margin ) const -> std::vector< Entity* >
  {
    const auto camera = m_activeCamera.lock();
    if ( !camera )
    {
      // Without a camera there is no spatial restriction.
      std::vector< Entity* > all;
      all.reserve( m_entities.size() );
      for ( const auto& entity : m_entities )
        all.push_back( entity.get() );
      return all;
    }

    const auto viewProjection =
        camera->projectionMatrix( m_aspectRatio ) * camera->viewMatrix();
    const auto bounds = viewBounds( viewProjection, margin );
    auto entities = m_entityRegistry.candidates( bounds );
    const auto lights = m_lightRegistry.candidates( bounds );
    entities.insert( entities.end(), lights.begin(), lights.end() );
    std::erase_if( entities, [&]( const auto* entity ) -> bool
    {
      return !intersectsView( entity->visualBounds(), viewProjection, margin );
    } );
    return entities;
  }

  auto Level::collectUpdateEntities() const -> std::vector< Entity* >
  {
    // Half a viewport of additional space on each side.
    auto entities = collectInView( 2.0F );
    const auto camera = m_activeCamera.lock();
    std::erase_if( entities, [&]( const auto* entity ) -> bool
    {
      return entity == camera.get() || entity->updateMode() != UpdateMode::Nearby;
    } );

    for ( const auto& entry : m_alwaysUpdate )
      if ( entry.second != camera.get() )
        entities.push_back( entry.second );
    return entities;
  }

  auto Level::collectDrawEntities() const -> std::vector< Entity* >
  {
    auto entities = collectInView( 1.0F );
    const auto camera = m_activeCamera.lock();
    std::erase_if( entities, [&]( const auto* entity ) -> bool
    {
      return entity == camera.get() || !entity->isVisible();
    } );
    return entities;
  }

  auto Level::trigger( const Entity& source, Entity& target,
                       TriggerReason reason ) -> void
  {
    if ( source.m_level != this || target.m_level != this )
      throw std::invalid_argument( "Trigger entities must belong to this level" );

    m_triggerQueue.push( source, target, reason );
  }

  auto Level::update( double deltaTime ) -> void
  {
    const auto entities = collectUpdateEntities();
    for ( auto* entity : entities )
      entity->update( deltaTime );

    // Follow the updated target, regardless of entity insertion order.
    if ( const auto camera = m_activeCamera.lock() )
      camera->update( deltaTime );

    // All updates are complete. Events emitted by callbacks wait one tick.
    m_triggerQueue.dispatch();
  }

  auto Level::draw( Renderer& renderer ) const -> void
  {
    // TODO: Supply the active camera's view to the rendering backend.
    const auto entities = collectDrawEntities();
    for ( const auto* entity : entities )
      entity->draw( renderer );
  }
}  // namespace engine
