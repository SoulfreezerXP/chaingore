#include "engine/game_ext/light.h"

#include <cmath>
#include <numbers>
#include <stdexcept>

#include "engine/game_ext/entity.h"
#include "engine/game_ext/entity_state.h"
#include "engine/game_ext/scene_renderer.h"

namespace engine::game_ext
{
  Light::Light( LightSettings settings, TransformState transform,
                UpdatePolicy policy )
      : Entity{
            EntityState{ .m_transform = transform, .m_updatePolicy = policy } },
        m_settings{ settings }
  {
    if ( !std::isfinite( settings.m_intensity ) || settings.m_intensity < 0.F ||
         !std::isfinite( settings.m_radius ) || settings.m_radius < 0.F )
      throw std::invalid_argument(
          "Light intensity and radius must be finite and non-negative" );
    if ( !std::isfinite( settings.m_openingAngle ) ||
         settings.m_openingAngle < 0.F ||
         settings.m_openingAngle > std::numbers::pi_v< float > )
      throw std::invalid_argument( "Light cone must be between zero and pi" );
  }

  auto Light::draw( SceneRenderer& renderer, const RenderStates& states ) const
      -> void
  {
    renderer.submitLight( m_settings, states );
  }
}  // namespace engine::game_ext
