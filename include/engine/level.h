#pragma once

#include <memory>
#include <vector>

#include "engine/entity.h"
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
    auto trigger( const Entity& source, Entity& target, TriggerReason reason )
        -> void;
    auto update( double deltaTime ) -> void;
    auto draw( Renderer& renderer ) const -> void;

  private:
    std::vector< std::shared_ptr< Entity > > m_entities;
    std::weak_ptr< Camera > m_activeCamera;
    TriggerQueue m_triggerQueue;
  };
}  // namespace engine
