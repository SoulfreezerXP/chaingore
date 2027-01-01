#include "debris.h"

#include <glm/ext/quaternion_float.hpp>
#include <glm/ext/vector_float3.hpp>
#include <random>

#include "combat.h"
#include "engine/game/asset_manager_interface.h"
#include "engine/game/entity_state.h"
#include "engine/game/level.h"
#include "engine/game/particle_emitter.h"

namespace chaingore
{
  using namespace engine::game;

  Debris::Debris( engine::game::AssetManagerInterface& assets )
      : m_flesh{ assets.loadModel( "gore-fragment" ),
                 assets.loadModel( "marrow-chip" ),
                 assets.loadModel( "offal" ) },
        m_chip{ assets.loadModel( "wall-chip" ) },
        m_shard{ assets.loadModel( "wall-shard" ) },
        m_glass{ assets.loadModel( "glass-shard" ) },
        m_timber{ assets.loadMaterial( "beam" ) },
        m_metal{ assets.loadMaterial( "iron" ) }
  {
  }

  auto Debris::scatter( Level& level, const Cue& cue ) -> void
  {
    const auto effect = cue.m_effect;
    const bool blood = effect == Effect::Kill || effect == Effect::Flesh;
    const bool glass = effect == Effect::Glass;
    const bool metal = effect == Effect::Metal;
    const bool splinter = effect == Effect::Splinter;
    if ( !blood && !glass && !metal && !splinter && effect != Effect::Wood &&
         effect != Effect::Crash )
      return;
    const bool burst = effect == Effect::Crash || effect == Effect::Kill;
    const auto sample = [ this ]() -> float
    {
      return std::uniform_real_distribution< float >{ -1, 1 }( m_random );
    };
    const auto count = blood ? ( burst ? 32U : 8U ) : cue.m_amount;
    for ( unsigned i = 0; i < count; ++i )
    {
      const bool shard = splinter ? sample() > -.36F : burst && i % 4 == 0;
      const auto& model = blood   ? m_flesh[ i % m_flesh.size() ]
                          : glass ? m_glass
                          : shard ? m_shard
                                  : m_chip;
      TransformState pose;
      pose.m_position =
          cue.m_position + ( splinter ? .05F : .12F ) *
                               glm::vec3{ sample(), sample(), sample() };
      pose.m_rotation =
          glm::quat{ glm::vec3{ sample(), sample(), sample() } * 3.F };
      pose.m_scale = glm::vec3{ .85F + .36F * sample() };
      AppearanceState look;
      if ( !blood && !glass )
        look.m_materialOverride = metal ? m_metal : m_timber;
      const auto speed = burst ? 5.2F : 3.2F;
      ParticleEmitter::emitModel(
          level,
          { .m_model = model,
            .m_transform = pose,
            .m_appearance = look,
            .m_velocity =
                speed * glm::vec3{ sample(), .7F + .4F * sample(), sample() },
            .m_spin = 14.F * glm::vec3{ sample(), sample(), sample() },
            .m_lifetime = 5.F + 1.5F * sample(),
            .m_fade = 1.F,
            .m_restitution = .29F,
            .m_tangentRetention = .48F,
            .m_restSpeed = .48F } );
    }
  }
}  // namespace chaingore
