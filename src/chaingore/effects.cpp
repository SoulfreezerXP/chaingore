#include "effects.h"

#include <cmath>
#include <glm/ext/vector_float4.hpp>
#include <string_view>

#include "combat.h"
#include "engine/game/asset_manager_interface.h"
#include "engine/game/entity_state.h"
#include "engine/game/level.h"
#include "game_level.h"
#include "scenery.h"
#include "trigger_context.h"

namespace chaingore
{
  using namespace engine::game;

  namespace
  {
    auto spray( AssetManagerInterface& assets, std::string_view texture,
                glm::vec4 color, float speed ) -> ParticleEmitter::Settings
    {
      return { .m_texture = assets.loadTexture( texture ),
               .m_launch = { 0, speed * .5F, 0 },
               .m_spread = glm::vec3{ speed * .5F },
               .m_acceleration = { 0, -9.81F, 0 },
               .m_startSize = { .11F, .15F },
               .m_endSize = { .07F, .09F },
               .m_startColor = color,
               .m_endColor = { glm::vec3{ color }, 0 },
               .m_lifetime = .65F,
               .m_spin = 6.F };
    }

    auto blood( AssetManagerInterface& assets, std::string_view texture,
                const DecalEmitter& spatter ) -> ParticleEmitter::Settings
    {
      auto settings =
          spray( assets, texture, { .81F, .025F, .013F, 1 }, 4.65F );
      settings.m_acceleration.y = -14.F;
      settings.m_lifetime = 1.55F;
      settings.m_onImpact = spatter;
      return settings;
    }
  }  // namespace

  Effects::Effects( AssetManagerInterface& assets )
      : m_debris{ assets },
        m_souls{ assets },
        m_pool{ { .m_texture = assets.loadTexture( "blood-pool" ),
                  .m_size = { 1.8F, 1.8F },
                  .m_color = { .56F, .035F, .025F, .92F },
                  .m_lifetime = 32.F,
                  .m_fade = 4.F } },
        m_splatter{ { .m_texture = assets.loadTexture( "spatter" ),
                      .m_size = { .48F, .59F },
                      .m_color = { .56F, .035F, .025F, .92F },
                      .m_lifetime = 32.F,
                      .m_fade = 4.F } },
        m_drops{ blood( assets, "droplet", m_splatter ) },
        m_clots{ blood( assets, "clot", m_splatter ) },
        m_dust{ { .m_texture = assets.loadTexture( "smoke" ),
                  .m_launch = { 0, 1, 0 },
                  .m_spread = { 2.4F, .5F, 2.4F },
                  .m_acceleration = { 0, -1.6F, 0 },
                  .m_startSize = { .54F, .54F },
                  .m_endSize = { 1.9F, 1.9F },
                  .m_startColor = { .64F, .53F, .38F, .52F },
                  .m_endColor = { .64F, .53F, .38F, 0 },
                  .m_lifetime = .64F,
                  .m_spin = 1.2F } },
        m_sparks{ spray( assets, "gore-star", { 1, .8F, .23F, 1 }, 3.F ) },
        m_glass{ spray( assets, "gore-star", { .55F, .86F, 1, 1 }, 3.F ) },
        m_leaves{ spray( assets, "clot", { .54F, .56F, .15F, 1 }, 3.F ) },
        m_wood{ spray( assets, "clot", { .75F, .42F, .18F, 1 }, 3.F ) },
        m_glints{ { .m_texture = assets.loadTexture( "loot-glint" ),
                    .m_launch = { 0, .55F, 0 },
                    .m_spread = { .5F, .25F, .5F },
                    .m_startSize = { .21F, .22F },
                    .m_endSize = { .067F, .07F },
                    .m_lifetime = 1.1F,
                    .m_spin = .21F,
                    .m_rate = 17.F,
                    .m_inheritVisibility = true } },
        m_heart{ assets.loadTexture( "gore-heart" ) },
        m_glint{ m_glints.settings().m_texture }
  {
  }

  auto Effects::burst( Level& level, const Cue& cue ) const -> void
  {
    const TransformState source{ .m_position = cue.m_position };
    switch ( cue.m_effect )
    {
      case Effect::Kill:
      case Effect::Wound:
      case Effect::Flesh:
      {
        const bool killed = cue.m_effect == Effect::Kill;
        const auto& stain = killed ? m_pool : m_splatter;
        stain.emit( level, cue.m_position,
                    cue.m_position - glm::vec3{ 0, 5, 0 } );
        m_drops.emit( level, source, killed ? 28 : 10 );
        m_clots.emit( level, source, killed ? 14 : 6 );
        break;
      }
      case Effect::GroundImpact:
        m_dust.emit( level, source, 18 );
        break;
      case Effect::Block:
      case Effect::Impact:
      case Effect::Metal:
        m_sparks.emit( level, source, 16 );
        break;
      case Effect::Leaves:
        m_leaves.emit( level, source, 16 );
        break;
      case Effect::Glass:
        m_glass.emit( level, source, 16 );
        break;
      case Effect::Wood:
        m_wood.emit( level, source, 16 );
        break;
      case Effect::Crash:
        m_wood.emit( level, source, 42 );
        break;
      case Effect::PickUp:
      case Effect::Rewarded:
      case Effect::Ravens:
      case Effect::Recover:
      case Effect::Swing:
      case Effect::Splinter:
      case Effect::Count:
        break;
    }
  }

  auto Effects::update( Level& level, const GameLevel& game, EntityId saw,
                        float dt ) -> void
  {
    m_souls.update( game.feedback(), game.position() + glm::vec3{ 0, .32F, 0 },
                    dt );
    for ( const auto& cue : game.feedback() )
    {
      m_debris.scatter( level, cue );
      burst( level, cue );
    }

    m_time += dt;
    m_icons.clear();
    if ( const auto lost = game.remains() )
      m_icons.push_back(
          { .m_serial = 0,
            .m_position = *lost + glm::vec3{ 0, .54F, 0 },
            .m_size = { 1.66F, 2.2F + .18F * std::sin( m_time * 5.F ) },
            .m_angle = 0,
            .m_color = glm::vec4{ 1 },
            .m_textureId = m_heart->id() } );
    if ( saw && !level.parentOf( saw ) )
    {
      m_glints.update(
          level,
          { .m_position = worldCenter( level.state( saw ).m_transform ) +
                          glm::vec3{ 0, .11F, 0 } },
          static_cast< double >( dt ), saw );
      m_icons.push_back(
          { .m_serial = 1,
            .m_position = worldCenter( level.state( saw ).m_transform ) +
                          glm::vec3{ 0, .43F, 0 },
            .m_size = { .85F, 1.64F + .14F * std::sin( m_time * 8.F ) },
            .m_angle = 0,
            .m_color = glm::vec4{ 1 },
            .m_textureId = m_glint->id() } );
    }
    m_markers.setInstances( m_icons );
  }

  auto Effects::draw( DrawInterface& renderer ) const -> void
  {
    m_souls.draw( renderer );
    m_markers.draw( renderer );
  }
}  // namespace chaingore
