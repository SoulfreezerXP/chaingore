#pragma once

#include <cstdint>
#include <glm/ext/vector_float3.hpp>
#include <map>
#include <memory>
#include <numbers>
#include <random>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

#include "breakable.h"
#include "combat.h"
#include "engine/game/entity_state.h"
#include "scenery.h"
#include "trigger_context.h"

namespace chaingore
{
  inline constexpr float quarterTurn = std::numbers::pi_v< float > / 2.F;

  enum class Building : std::uint8_t
  {
    Farm,
    Barn,
    Cabin,
    Station
  };

  // Construction only. The level retains the objects and their shared models.
  class District
  {
  public:
    District( engine::game::Level& world,
              engine::game::AssetManagerInterface& manager, Trees& forestTrees,
              EntityId hero, TriggerContexts& registry, Feedback& cues,
              const CameraInput& view, std::mt19937::result_type seed )
        : level{ world },
          assets{ manager },
          trees{ forestTrees },
          player{ hero },
          contexts{ registry },
          feedback{ cues },
          camera{ view },
          random{ seed }
    {
    }

    auto build() -> std::vector< Fire >;

  private:
    class House;
    using Model = std::shared_ptr< const engine::game::Model >;
    using Kind = Breakable::Kind;
    using BoxKey = std::tuple< std::string, float, float, float, float >;

    engine::game::Level& level;
    engine::game::AssetManagerInterface& assets;
    Trees& trees;
    EntityId player;
    TriggerContexts& contexts;
    Feedback& feedback;
    const CameraInput& camera;
    std::map< BoxKey, Model > boxes{};
    std::mt19937 random;
    std::vector< Fire > fires{};

    auto box( std::string_view surface, glm::vec3 size, float repeat = 2.F )
        -> Model;
    auto object( Model model, engine::game::EntityState state, Kind kind,
                 EntityId fade = {} ) -> EntityId;
    auto prop( std::string_view name, glm::vec3 base, float yaw = 0,
               Kind kind = Kind::Planks, std::string_view surface = {},
               EntityId fade = {} ) -> EntityId;
    auto detail( std::string_view name, glm::vec3 base, float yaw,
                 std::string_view surface, EntityId support ) -> void;
    auto light( glm::vec3 source, glm::vec3 color, float intensity,
                float radius, EntityId support = {} ) -> void;
    auto house( Building type, glm::vec3 foundation, float yaw ) -> void;

    auto between( float low, float high ) -> float;
    auto terrain() -> void;
    auto roadside( glm::vec3 centre, bool vertical, bool shortVerge ) -> void;
    auto stone( glm::vec3 base, float yaw ) -> void;
    auto forest( glm::vec3 centre, int density ) -> void;
    auto verge( glm::vec3 base ) -> void;
    auto plant( std::string_view name, glm::vec3 base, float yaw,
                std::string_view bark ) -> void;
    auto tree( glm::vec3 base ) -> void;
    auto pine( glm::vec3 base, float yaw ) -> void;
    auto fence( glm::vec3 start, int sections, float yaw ) -> void;
    auto serviceLamp( glm::vec3 base, float yaw, glm::vec3 color ) -> void;
    auto fire( glm::vec3 base, bool campfire = false ) -> void;
    auto farmyard() -> void;
    auto hamlet( glm::vec3 centre ) -> void;
  };
}  // namespace chaingore
