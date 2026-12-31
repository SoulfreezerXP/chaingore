#include "boss.h"

#include <memory>
#include <utility>

#include "enemy.h"
#include "engine/game/model.h"
#include "engine/game_ext/entity_state.h"
#include "engine/game_ext/trigger_message.h"
#include "trigger_context_registry.h"

namespace chaingore
{
  Boss::Boss( const std::shared_ptr< const engine::game::Model >& model,
              std::shared_ptr< const engine::game::Model > cleaver,
              Encounter encounter, Patrol patrol )
      : Enemy{ model,
               encounter,
               patrol,
               { .m_health = 400,
                 .m_reward = 500,
                 .m_range = 16.F,
                 .m_reach = 2.65F,
                 .m_stride = 2.08F,
                 .m_rest = .16F },
               360.F },
        m_cleaver{ std::move( cleaver ) },
        m_grip{ getBoneIdByName( "Cleaver" ) },
        m_chop{ getAnimationIdByName( "Chop" ) },
        m_sweep{ getAnimationIdByName( "Sweep" ) },
        m_rush{ getAnimationIdByName( "Rush" ) }
  {
  }

  auto Boss::chooseBlow() -> Blow
  {
    m_overhead = !m_overhead;
    if ( m_overhead )
      return { .m_clip = m_chop,
               .m_weapon = Weapon::Cleaver,
               .m_open = .48F,
               .m_close = .57F,
               .m_damage = 80,
               .m_impulse = 400.F,
               .m_groundImpact = true };
    return { .m_clip = m_sweep,
             .m_weapon = Weapon::Cleaver,
             .m_open = .47F,
             .m_close = .66F,
             .m_damage = 50,
             .m_impulse = 260.F };
  }

  auto Boss::approach( engine::game_ext::UpdateState& newState, float distance )
      -> float
  {
    if ( !engaged() || distance < 5.F )
      return Enemy::approach( newState, distance );
    setAnimation( newState, m_rush, 1.F, .12F );
    return 3.6F / animationDuration( m_rush );
  }

  auto Boss::strikingShape( engine::game_ext::UpdateState& newState )
      -> engine::game_ext::CollisionShapeId
  {
    if ( newState.geometry().m_attachments.empty() )
    {
      const auto& tool = attachModel( newState, m_grip, m_cleaver, {} );
      m_blade = getCollisionShapeIdByName( tool, "Blade" );
      setCollisionShapeAttribute(
          newState, m_blade,
          engine::game_ext::CollisionShapeAttribute::ReceiveContacts, true );
    }
    return m_blade;
  }
}  // namespace chaingore
