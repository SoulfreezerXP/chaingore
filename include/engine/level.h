#pragma once

#include <map>
#include <memory>
#include <vector>

#include "engine/collision_handler.h"
#include "engine/entity.h"
#include "engine/spatial_grid.h"
#include "engine/trigger_event.h"
#include "engine/trigger_queue.h"

namespace engine
{
  class Camera;
  class Renderer;

  class Level
  {
  public:
    Level() = default;
    ~Level();
    Level( const Level& ) = delete;
    auto operator=( const Level& ) -> Level& = delete;
    Level( Level&& ) = delete;
    auto operator=( Level&& ) -> Level& = delete;

    auto add( std::shared_ptr< Entity > entity ) -> void;
    auto setActiveCamera( const std::shared_ptr< Camera >& camera ) -> void;
    [[nodiscard]] auto activeCamera() const -> std::shared_ptr< const Camera >;
    // Set to the actual viewport aspect ratio before culling.
    auto setAspectRatio( float aspectRatio ) -> void;
    [[nodiscard]] auto collisionHandler() const -> const CollisionHandler&;
    auto trigger( const Entity& source, Entity& target, TriggerReason reason )
        -> void;
    auto update( double deltaTime ) -> void;
    auto draw( Renderer& renderer ) const -> void;

  private:
    friend class Entity;
    auto updateRegistration( Entity& entity ) -> void;
    auto updateModeChanged( Entity& entity ) -> void;
    [[nodiscard]] auto collectUpdateEntities() const -> std::vector< Entity* >;
    [[nodiscard]] auto collectDrawEntities() const -> std::vector< Entity* >;
    [[nodiscard]] auto collectInView( float margin ) const
        -> std::vector< Entity* >;

    std::vector< std::shared_ptr< Entity > > m_entities;
    std::weak_ptr< Camera > m_activeCamera;
    SpatialGrid m_entityRegistry;
    CollisionHandler m_collisionHandler{ m_entityRegistry };
    SpatialGrid m_lightRegistry;
    TriggerQueue m_triggerQueue;
    std::map< EntityId, Entity* > m_alwaysUpdate;
    float m_aspectRatio{ 1.0F };
  };
}  // namespace engine
