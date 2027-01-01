#pragma once
#include <array>
#include <cstdint>
#include <glm/ext/vector_float2.hpp>
#include <numbers>

#include "engine/game/event.h"

namespace engine::game
{
  class EventReaderInterface;
}

namespace chaingore
{
  enum class View : std::uint8_t
  {
    Close,
    Perspective,
    Telephoto,
    Isometric
  };
  enum class Cut : std::uint8_t
  {
    None,
    Light,
    Heavy
  };

  struct PlayerInput
  {
    glm::vec2 m_movement{};
    float m_yaw{};
    float m_pitch{ .61547971F };
    View m_view{ View::Perspective };
    bool m_freeTurn{}, m_walk{}, m_sprint{};
    Cut m_attack{};
    bool m_charge{}, m_guard{}, m_dodge{}, m_interact{}, m_toggleSaw{};
    bool m_focus{}, m_toggleRoofs{}, m_map{}, m_inventory{}, m_back{},
        m_anyPress{};
    int m_cycle{};
    glm::vec2 m_flick{};
    bool m_locked{}, m_repeatLight{}, m_clearAttack{}, m_clearDodge{};
  };

  class PlayerControls
  {
  public:
    [[nodiscard]] auto read( engine::game::EventReaderInterface& events,
                             double deltaTime, bool cameraActive,
                             float heading = 0.F ) -> PlayerInput;
    auto reset( bool usePad, const engine::game::GamepadState& pad ) -> void;
    auto suspend() -> void;
    auto align( float yaw ) -> void
    {
      m_orbit.x = yaw;
      m_history = {};
    }

  private:
    auto pad( const engine::game::GamepadState& state, double timestampMs,
              PlayerInput& input ) -> void;
    auto key( const engine::game::Event& event, PlayerInput& input ) -> void;
    auto dodge( bool held, PlayerInput& input ) -> void;
    [[nodiscard]] auto movement() const -> glm::vec2;

    engine::game::GamepadState m_pad;
    decltype( m_pad.m_buttons ) m_blocked{};
    double m_rightStickReadyMs{};
    bool m_usePad{ true }, m_blockMove{}, m_blockLook{};
    bool m_freeTurn{}, m_flick{}, m_latch{}, m_run{};
    glm::vec2 m_tapDirection{};
    bool m_left{}, m_right{}, m_forward{}, m_back{}, m_walk{}, m_shiftL{},
        m_shiftR{};
    bool m_guard{}, m_light{}, m_heavy{}, m_dodge{};
    glm::vec2 m_flickTravel{}, m_arrows{};
    std::array< glm::vec2, 5 > m_history{};
    float m_settle{}, m_held{};
    glm::vec2 m_orbit{ std::numbers::pi_v< float > * .5F - .28F,
                       PlayerInput{}.m_pitch };
    glm::vec2 m_overview{};
    View m_view{ View::Perspective };
  };
}  // namespace chaingore
