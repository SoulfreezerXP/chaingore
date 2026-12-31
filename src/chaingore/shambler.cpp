#include "shambler.h"

#include <memory>

#include "enemy.h"
#include "engine/game_ext/entity_state.h"
#include "engine/game_ext/trigger_message.h"
#include "trigger_context_registry.h"

namespace chaingore
{
  Shambler::Shambler( const std::shared_ptr< const engine::game::Model >& model,
                      Encounter encounter, Patrol patrol )
      : Enemy{ model,
               encounter,
               patrol,
               { .m_health = 20,
                 .m_reward = 25,
                 .m_range = 7.5F,
                 .m_reach = 1.F,
                 .m_stride = .84F,
                 .m_rest = .23F },
               80.F },
        m_hand{ getCollisionShapeIdByName( "Hand_R" ) },
        m_swipe{ getAnimationIdByName( "Swipe" ) }
  {
  }

  auto Shambler::chooseBlow() -> Blow
  {
    return { .m_clip = m_swipe,
             .m_weapon = Weapon::Hand,
             .m_open = .44F,
             .m_close = .62F,
             .m_damage = 50,
             .m_impulse = 128.F };
  }

  auto Shambler::strikingShape( engine::game_ext::UpdateState& )
      -> engine::game_ext::CollisionShapeId
  {
    return m_hand;
  }
}  // namespace chaingore
