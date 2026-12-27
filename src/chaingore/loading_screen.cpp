#include "chaingore/loading_screen.h"

#include <algorithm>
#include <glm/ext/vector_float2.hpp>

#include "engine/game/asset_manager_interface.h"
#include "engine/game/entity.h"
#include "engine/game/render_submission_interface.h"

namespace chaingore
{
  namespace
  {
    constexpr float hold = 0.30F;
    constexpr float fade = 0.35F;
  }  // namespace

  LoadingScreen::LoadingScreen(
      engine::game::AssetManagerInterface& assetManager )
  {
    m_backdrop.setColor( { 0.025F, 0.019F, 0.016F, 1 } );
    m_backdrop.setDimensions( { 1, 1, 0 } );
    m_title.setTexture( assetManager.loadTexture( "hud-title" ) );
    m_track.setColor( { 0.12F, 0.06F, 0.04F, 1 } );
    m_fill.setColor( { 1, 0.43F, 0.045F, 1 } );
    m_tip.setColor( { 1, 0.93F, 0.63F, 1 } );
    m_frame.setTexture( assetManager.loadTexture( "hud-loading" ) );
  }

  auto LoadingScreen::update( glm::vec2 viewport, float progress,
                              double deltaTime ) -> void
  {
    if ( viewport.x <= 0 || viewport.y <= 0 )
      return;

    // Keep the full gauge visible during the first scene upload.
    m_progress = progress;
    if ( isProgressComplete() )
      m_secondsAtFullProgress += static_cast< float >( deltaTime );
    const float opacity =
        1 - std::clamp( ( m_secondsAtFullProgress - hold ) / fade, 0.0F, 1.0F );
    m_backdrop.setOpacity( opacity );

    constexpr glm::vec2 art{ 1672, 941 };
    const float scale = std::min( viewport.x / art.x, viewport.y / art.y );
    const auto offset = ( viewport - art * scale ) * 0.5F;
    const auto place = [ & ]( engine::game::Entity& item, glm::vec2 origin,
                              glm::vec2 size ) -> void
    {
      item.setPosition( { ( offset + scale * origin ) / viewport, 0.0F } );
      item.setDimensions( { scale * size / viewport, 0.0F } );
      item.setOpacity( opacity );
    };
    place( m_title, { 0, 0 }, art );
    constexpr glm::vec2 frame{ 48, 721 };
    constexpr glm::vec2 track = frame + glm::vec2{ 30, 41 };
    const float length = 556 * m_progress;
    place( m_track, track, { 556, 12 } );
    place( m_fill, track, { length, 12 } );
    const auto tip = std::min( length, 5.0F );
    place( m_tip, track + glm::vec2{ length - tip, 0 }, { tip, 12 } );
    place( m_frame, frame, { 616, 70 } );
  }

  auto LoadingScreen::isProgressComplete() const -> bool
  {
    return m_progress >= 1;
  }

  auto LoadingScreen::isFinished() const -> bool
  {
    return m_secondsAtFullProgress >= hold + fade;
  }

  auto LoadingScreen::draw(
      engine::game::RenderSubmissionInterface& renderer ) const -> void
  {
    m_backdrop.draw( renderer );
    m_title.draw( renderer );
    m_track.draw( renderer );
    m_fill.draw( renderer );
    m_tip.draw( renderer );
    m_frame.draw( renderer );
  }
}  // namespace chaingore
