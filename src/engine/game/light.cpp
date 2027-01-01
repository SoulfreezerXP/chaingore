#include "engine/game/light.h"

#include <cmath>
#include <numbers>
#include <stdexcept>

#include "engine/game/draw_interface.h"
#include "engine/game/entity.h"
#include "engine/game/entity_state.h"

namespace engine::game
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

  auto Light::draw( DrawInterface& renderer, const RenderStates& states ) const
      -> void
  {
    renderer.pushLight( m_settings, states );
  }
}  // namespace engine::game
