#include "chaingore/chainsaw.h"

#include <algorithm>
#include <cstddef>
#include <glm/ext/matrix_float3x3.hpp>
#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtx/euler_angles.hpp>
#include <memory>
#include <stdexcept>
#include <string_view>
#include <utility>

#include "chaingore/player.h"
#include "engine/game/bone.h"
#include "engine/game/entity.h"
#include "engine/game/model.h"
#include "engine/game/model_entity.h"
#include "engine/game/sound_manager_interface.h"

namespace chaingore
{
  namespace
  {
    constexpr std::string_view idleSound{ "chainsaw-idle-loop" };
    constexpr std::string_view swingSound{ "chainsaw-swing-accent" };
  }  // namespace

  Chainsaw::Chainsaw( std::shared_ptr< const engine::game::Model > model,
                      engine::game::SoundManagerInterface& soundManager )
      : ModelEntity{ std::move( model ) }, m_soundManager{ soundManager }
  {
    const auto& bones = this->model().data().m_bones;
    const auto tip =
        std::ranges::find( bones, "BarTip", &engine::game::Bone::m_name );
    if ( tip == bones.end() )
      throw std::invalid_argument( "Expected a BarTip joint" );
    m_barTipBoneIndex = static_cast< std::size_t >( tip - bones.begin() );
    m_soundManager.preload( idleSound );
    m_soundManager.preload( swingSound );
    setUpdatePolicy( engine::game::UpdatePolicy::Always );
    setAnimation( "Cut" );
    setAnimationSpeed( 0.0F );
  }

  auto Chainsaw::blade() const -> Blade
  {
    // Guide centreline in the scripted model, including the animated nose.
    const auto angles = rotation();
    const glm::mat3 basis{ glm::eulerAngleYXZ( angles.y, angles.x, angles.z ) };
    const auto base = position() + basis * ( glm::vec3{ .049F, -.074F, .36F } -
                                             model().localCenter() );
    const float length = .64F + bonePose()[ m_barTipBoneIndex ].m_translation.z;
    return { .m_base = base, .m_tip = base + basis[ 2 ] * length };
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
    m_soundManager.play( swingSound );
  }

  auto Chainsaw::updateMotor( double deltaTime, const Player& player ) -> void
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
      m_soundManager.startLoop( idleSound );
    else
      m_soundManager.stopLoop( idleSound );
    m_motorRunning = running;
  }
}  // namespace chaingore
