#pragma once

#include <memory>
#include <utility>
#include <vector>

#include "chaingore/player.h"
#include "engine/game/collidable_model_entity.h"
#include "engine/game/trigger.h"

namespace chaingore
{
  // The cutaway changes visibility only. The wall shapes stay on the floor.
  class HouseFloor final : public engine::game::CollidableModelEntity
  {
  public:
    HouseFloor( std::shared_ptr< const engine::game::Model > model,
                engine::game::Entity& shell, const Player& player )
        : CollidableModelEntity{ std::move( model ) },
          m_shell{ shell },
          m_player{ player }
    {
    }

    auto onTrigger( const std::vector< engine::game::Trigger >& triggers )
        -> void override
    {
      for ( const auto& trigger : triggers )
      {
        if ( trigger.m_source != &m_player )
          continue;
        if ( trigger.m_type == engine::game::TriggerType::Enter )
          m_shell.setVisible( false );
        else if ( trigger.m_type == engine::game::TriggerType::Exit )
          m_shell.setVisible( true );
      }
    }

  private:
    engine::game::Entity& m_shell;
    const Player& m_player;
  };
}  // namespace chaingore
