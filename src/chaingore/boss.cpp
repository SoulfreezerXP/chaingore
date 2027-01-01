#include "boss.h"

#include <memory>
#include <optional>
#include <stdexcept>
#include <utility>

#include "enemy.h"
#include "engine/game/entity_state.h"
#include "engine/game/model.h"
#include "trigger_context.h"
#include "weapon.h"

namespace chaingore
{
  Boss::Boss( const std::shared_ptr< const engine::game::Model >& model,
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

  auto Boss::approach( engine::game::UpdateState& newState, float distance )
      -> float
  {
    if ( !engaged() || distance < 5.F )
      return Enemy::approach( newState, distance );
    setAnimation( newState, m_rush, 1.F, .12F );
    return 3.6F / animationDuration( m_rush );
  }

  auto Boss::equip( engine::game::Level& level, WeaponEntity& weapon ) -> void
  {
    if ( m_weapon )
      throw std::logic_error( "Release the current weapon first" );
    weapon.attach( level, id(), m_grip );
    m_weapon = &weapon;
  }

  auto Boss::dropWeapon( engine::game::Level& level ) -> WeaponEntity&
  {
    if ( !m_weapon )
      throw std::logic_error( "Boss has no weapon" );
    m_weapon->drop( level );
    return *std::exchange( m_weapon, nullptr );
  }

  auto Boss::strike( engine::game::UpdateState&, TriggerContexts&,
                     std::optional< Attack > attack, bool groundImpact ) -> void
  {
    if ( m_weapon )
      m_weapon->swing( attack, attack.has_value(), false, groundImpact );
  }
}  // namespace chaingore
