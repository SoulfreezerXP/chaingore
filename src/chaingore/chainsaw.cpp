#include "chaingore/chainsaw.h"

#include <algorithm>
#include <memory>
#include <string_view>
#include <utility>

#include "chaingore/player.h"
#include "engine/game/entity.h"
#include "engine/game/model_entity.h"
#include "engine/game/sound_manager_interface.h"

namespace chaingore
{
  namespace
  {
    constexpr std::string_view idleSound{ "chainsaw-idle-loop" };
    constexpr std::string_view swingSound{ "chainsaw-swing-accent" };
  }

  Chainsaw::Chainsaw( std::shared_ptr< const engine::game::Model > model,
                      engine::game::SoundManagerInterface& sounds )
      : ModelEntity{ std::move( model ) }, m_sounds{ sounds }
  {
    m_sounds.preload( idleSound );
    m_sounds.preload( swingSound );
    setUpdatePolicy( engine::game::UpdatePolicy::Always );
    setAnimation( "Cut" );
    setAnimationSpeed( 0.0F );

    // The bar grows forward from the housing. Keep the centre fixed at both lengths.
    constexpr float extension = 0.64F;
    auto bounds = dimensions();
    bounds.z += 2.0F * extension;
    setDimensions( bounds );
  }

  auto Chainsaw::toggleExtension() -> void
  {
    // Align the links before blending between bar lengths.
    m_chainSpeed = 0.0F;
    setAnimationSpeed( 0.0F );
    setAnimation( m_extended ? "Extended" : "Standard", 0.0F );
    m_extended = !m_extended;
    setAnimation( m_extended ? "Cut_Extended" : "Cut", 0.18F );
  }

  auto Chainsaw::playSwingSound() -> void
  {
    m_sounds.play( swingSound );
  }

  auto Chainsaw::updateMotor( double deltaTime, const Player& player ) -> void
  {
    const bool cutting = player.swinging();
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

    const bool running = cutting || player.chainsawReady();
    if ( running == m_motorRunning )
      return;

    if ( running )
      m_sounds.startLoop( idleSound );
    else
      m_sounds.stopLoop( idleSound );
    m_motorRunning = running;
  }
}  // namespace chaingore
