#include "debris.h"

#include <algorithm>
#include <glm/ext/quaternion_float.hpp>
#include <glm/ext/quaternion_geometric.hpp>
#include <glm/ext/vector_float3.hpp>
#include <random>

#include "combat.h"
#include "engine/game/asset_manager_interface.h"
#include "engine/game_ext/entity_state.h"
#include "engine/game_ext/scene_renderer.h"

namespace chaingore
{
  using namespace engine::game_ext;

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

  auto Debris::scatter( const Cue& cue ) -> void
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
      m_fragments.push_back(
          { .m_model = model,
            .m_previous = pose,
            .m_current = pose,
            .m_previousAppearance = look,
            .m_appearance = look,
            .m_velocity =
                speed * glm::vec3{ sample(), .7F + .4F * sample(), sample() },
            .m_spin = 14.F * glm::vec3{ sample(), sample(), sample() },
            .m_remaining = 5.F + 1.5F * sample() } );
    }
  }

  auto Debris::update( float dt, const Feedback& feedback ) -> void
  {
    for ( auto& piece : m_fragments )
    {
      piece.m_previous = piece.m_current;
      piece.m_previousAppearance = piece.m_appearance;
      piece.m_remaining -= dt;
      piece.m_appearance.m_opacity = std::clamp( piece.m_remaining, 0.F, 1.F );
      auto& velocity = piece.m_velocity;
      if ( velocity == glm::vec3{} )
        continue;
      auto& pose = piece.m_current;
      pose.m_position += dt * velocity;
      pose.m_position.y -= .5F * 9.81F * dt * dt;
      velocity.y -= 9.81F * dt;
      pose.m_rotation =
          glm::normalize( glm::quat{ piece.m_spin * dt } * pose.m_rotation );
      if ( pose.m_position.y < .035F && velocity.y < 0 )
      {
        pose.m_position.y = .035F;
        velocity *= glm::vec3{ .48F, -.29F, .48F };
        piece.m_spin *= .48F;
        if ( velocity.y < .48F )
          velocity = {};
      }
    }
    std::erase_if( m_fragments,
                   []( const Fragment& f ) -> bool
                   {
                     return f.m_remaining <= 0.F;
                   } );
    for ( const auto& cue : feedback ) scatter( cue );
  }

  auto Debris::draw( SceneRenderer& renderer ) const -> void
  {
    static const GeometryState geometry;
    for ( const auto& piece : m_fragments )
      renderer.submitModel(
          *piece.m_model,
          { .m_previous = { .m_transform = piece.m_previous,
                            .m_appearance = piece.m_previousAppearance,
                            .m_geometry = geometry,
                            .m_bones = {} },
            .m_current = { .m_transform = piece.m_current,
                           .m_appearance = piece.m_appearance,
                           .m_geometry = geometry,
                           .m_bones = {} } } );
  }
}  // namespace chaingore
