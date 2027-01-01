#pragma once

#include <cstdint>
#include <glm/ext/vector_float3.hpp>
#include <map>
#include <memory>
#include <numbers>
#include <optional>
#include <random>
#include <string>
#include <string_view>
#include <tuple>
#include <unordered_map>
#include <vector>

#include "breakable.h"
#include "combat.h"
#include "engine/game/entity_state.h"
#include "level_definition.h"
#include "scenery.h"
#include "trigger_context.h"

namespace chaingore
{
  class GameLevel;
  struct Remains;
  class Trees;
  struct CameraInput;
  inline constexpr float quarterTurn = std::numbers::pi_v< float > / 2.F;

  // Construction only. The level retains the objects and their shared models.
  class LevelBuilder
  {
  public:
    LevelBuilder( GameLevel& game, engine::game::Level& world,
                  engine::game::AssetManagerInterface& manager );
    auto build( const LevelDefinition& definition, Remains lost ) -> void;

  private:
    class House;
    using Model = std::shared_ptr< const engine::game::Model >;
    using Kind = Breakable::Kind;
    using BoxKey = std::tuple< std::string, float, float, float, float >;

    GameLevel& game;
    engine::game::Level& level;
    engine::game::AssetManagerInterface& assets;
    Trees& trees;
    EntityId player{};
    TriggerContexts& contexts;
    Feedback& feedback;
    const CameraInput& camera;
    std::map< BoxKey, Model > boxes{};
    std::optional< std::mt19937 > random;
    std::unordered_map< std::string_view, const ObjectDefinition* > definitions;
    std::vector< Fire > fires{};

    auto box( std::string_view surface, glm::vec3 size, float repeat = 2.F )
        -> Model;
    auto addProp( Model model, engine::game::EntityState state, Kind kind,
                  EntityId fade = {}, bool destructible = true,
                  int health = 20 ) -> EntityId;
    auto prop( std::string_view name, glm::vec3 base, float yaw = 0,
               Kind kind = Kind::Planks, std::string_view surface = {},
               EntityId fade = {}, bool destructible = true ) -> EntityId;
    auto detail( std::string_view name, glm::vec3 base, float yaw,
                 EntityId support ) -> void;
    auto light( glm::vec3 source, glm::vec3 color, float intensity,
                float radius, EntityId support = {} ) -> void;
    auto house( Building type, glm::vec3 foundation, float yaw,
                bool legacyFurniture ) -> EntityId;

    auto farmDistrict( bool legacy ) -> void;
    auto place( const PlacementDefinition& root ) -> void;
    [[nodiscard]] auto resolve( const PlacementDefinition& placement ) const
        -> const ObjectDefinition&;
    auto create( const PlacementDefinition& placement,
                 const ObjectDefinition& definition,
                 engine::game::TransformState pose ) -> EntityId;
    auto prop( const PropDefinition& object,
               const PlacementDefinition& placement,
               engine::game::TransformState pose ) -> EntityId;
    auto ground( const FloorDefinition& floor,
                 engine::game::TransformState pose ) -> EntityId;
    auto house( const HouseDefinition& definition, glm::vec3 base, float yaw )
        -> EntityId;
    auto facade( const WallDefinition& wall, glm::vec3 base, float yaw,
                 glm::vec3 centre = {}, glm::vec3 room = {},
                 bool nearSide = false ) -> EntityId;
    auto between( float low, float high ) -> float;
    auto terrain( const TerrainDefinition& terrain, glm::vec3 centre,
                  float yaw ) -> EntityId;
    auto farmSurroundings() -> void;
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
    auto fire( const FireDefinition& definition, glm::vec3 base, float yaw )
        -> EntityId;
    auto animal( const AnimalDefinition& definition, glm::vec3 position,
                 float yaw ) -> EntityId;
    auto farmyard( bool legacy ) -> void;
    auto hamlet( glm::vec3 centre, bool legacy ) -> void;
  };
}  // namespace chaingore
