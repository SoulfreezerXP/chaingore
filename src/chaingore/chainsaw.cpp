#include "chaingore/chainsaw.h"

#include <algorithm>
#include <array>
#include <memory>
#include <utility>

#include "chaingore/level_sounds.h"
#include "chaingore/player.h"
#include "engine/game/collision_mesh.h"
#include "engine/game/entity.h"
#include "engine/game/model.h"
#include "engine/game/model_entity.h"

namespace chaingore
{
  Chainsaw::Chainsaw( std::shared_ptr< const engine::game::Model > model )
      : ModelEntity{ std::move( model ) },
        m_barShapeIndex{ collisionIndex( "Bar" ) },
        m_tipShapeIndex{ collisionIndex( "Tip" ) }
  {
    setUpdatePolicy( engine::game::UpdatePolicy::Always );
    setAnimation( "Cut" );
    setAnimationSpeed( 0.0F );
  }

  auto Chainsaw::blade() const -> std::array< engine::game::CollisionBox, 2 >
  {
    return { collisionBox( m_barShapeIndex ), collisionBox( m_tipShapeIndex ) };
  }

  auto Chainsaw::updateMotor( double deltaTime, const Player& player,
                              const LevelSounds& levelSounds ) -> void
  {
    const bool cutting = player.isSwinging();
    if ( cutting || m_chainSpeed > 0.0F )
    {
      // The looping clip covers one revolution. Keep its phase across strikes.
      const auto dt = static_cast< float >( deltaTime );
      if ( cutting )
      {
        const float acceleration = m_chainSpeed < 1.0F ? 5.0F : 0.55F;
        m_chainSpeed = std::min( 1.85F, m_chainSpeed + acceleration * dt );
      }
      else
        m_chainSpeed = std::max( 0.0F, m_chainSpeed - 4.5F * dt );
      setAnimationSpeed( m_chainSpeed );
    }

    const bool running = cutting || player.isChainsawReady();
    if ( running == m_motorRunning )
      return;

    if ( running )
      levelSounds.startChainsawIdle();
    else
      levelSounds.stopChainsawIdle();
    m_motorRunning = running;
  }
}  // namespace chaingore
