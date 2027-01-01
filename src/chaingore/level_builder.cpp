#include "level_builder.h"

#include <glm/ext/quaternion_trigonometric.hpp>
#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <ranges>
#include <stdexcept>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "boss.h"
#include "breakable.h"
#include "enemy.h"
#include "engine/game/asset_manager_interface.h"
#include "engine/game/entity_state.h"
#include "engine/game/level.h"
#include "engine/game/light.h"
#include "engine/game/model_entity.h"
#include "game_level.h"
#include "level_definition.h"
#include "pickup.h"
#include "player.h"
#include "player_camera.h"
#include "player_controls.h"
#include "shambler.h"
#include "trees.h"
#include "trigger_context.h"
#include "weapon.h"

namespace chaingore
{
  using namespace engine::game;
  namespace
  {
    constexpr glm::vec3 up{ 0, 1, 0 };

    auto fragment( PropDefinition::MaterialKind kind ) -> Breakable::Kind
    {
      using enum PropDefinition::MaterialKind;
      switch ( kind )
      {
        case Metal:
          return Breakable::Kind::Metal;
        case Glass:
          return Breakable::Kind::Glass;
        case Foliage:
          return Breakable::Kind::Foliage;
        case Wood:
          return Breakable::Kind::Planks;
      }
      std::unreachable();
    }

    auto lightType( LightDefinition::Type type ) -> LightType
    {
      using enum LightDefinition::Type;
      switch ( type )
      {
        case Point:
          return LightType::Point;
        case Spot:
          return LightType::Spot;
        case Ambient:
          return LightType::Ambient;
        case Directional:
          return LightType::Directional;
      }
      std::unreachable();
    }
    auto validatePlacement( const ObjectDefinition& definition,
                            const PlacementDefinition& placement,
                            EntityId parent ) -> void
    {
      const auto& properties = definition.m_properties;
      const auto* lamp = std::get_if< LightDefinition >( &properties );
      const bool isProp =
          std::holds_alternative< PropDefinition >( properties );
      const bool enemy =
          std::holds_alternative< EnemyDefinition >( properties );
      const auto angles = placement.m_rotation;
      const auto fail = [ & ]( const std::string& reason ) -> void
      {
        throw std::invalid_argument( definition.m_name + ": " + reason );
      };
      if ( parent && !isProp && !lamp )
        fail( "children must be props or lights" );
      if ( parent && lamp &&
           ( lamp->m_type == LightDefinition::Type::Ambient ||
             lamp->m_type == LightDefinition::Type::Directional ) )
        fail( "only point and spot lights can follow a parent" );
      if ( !isProp && ( placement.m_mass || placement.m_solid ||
                        placement.m_destructible ) )
        fail( "prop attributes on incompatible type" );
      if ( !isProp && placement.m_health &&
           !std::holds_alternative< TreeDefinition >( properties ) )
        fail( "invalid health override" );
      if ( ( placement.m_patrolEnd || placement.m_pace ) && !enemy )
        fail( "patrol requires an enemy" );
      if ( !isProp && !lamp && ( angles.x != 0.F || angles.z != 0.F ) )
        fail( "only yaw is supported" );
      if ( angles.y != 0.F &&
           ( enemy ||
             std::holds_alternative< PlayerDefinition >( properties ) ||
             std::holds_alternative< WeaponDefinition >( properties ) ) )
        fail( "character and pickup orientation is set by gameplay" );
      if ( !placement.m_children.empty() &&
           ( std::holds_alternative< DistrictDefinition >( properties ) ||
             std::holds_alternative< WallDefinition >( properties ) ||
             std::holds_alternative< HouseDefinition >( properties ) ) )
        fail( "composite buildings use local placements" );
    }
  }  // namespace

  LevelBuilder::LevelBuilder( GameLevel& session, Level& world,
                              AssetManagerInterface& manager )
      : game{ session },
        level{ world },
        assets{ manager },
        trees{ session.m_trees },
        contexts{ session.m_contexts },
        feedback{ session.m_feedback },
        camera{ session.m_camera }
  {
  }

  auto LevelBuilder::build( const LevelDefinition& definition, Remains lost )
      -> void
  {
    for ( const auto& item : definition.m_objects )
      if ( !definitions.emplace( item.m_name, &item ).second )
        throw std::invalid_argument( "Duplicate object " + item.m_name );

    // Every camera and encounter needs the player's real ID, independent of
    // file order.
    const PlacementDefinition* spawn = nullptr;
    for ( const auto& placement : definition.m_placements )
    {
      if ( std::holds_alternative< PlayerDefinition >(
               resolve( placement ).m_properties ) )
      {
        if ( spawn )
          throw std::invalid_argument( "Only one player can spawn" );
        spawn = &placement;
      }
    }
    if ( !spawn )
      throw std::invalid_argument( "Missing player placement" );
    place( *spawn );
    const auto centre = level.state( player ).m_transform.m_position;
    game.m_camera.m_playerHeight =
        level.state( player ).m_geometry.m_dimensions.y;
    game.m_camera.m_yaw = quarterTurn - .28F;
    for ( const auto view :
          { View::Close, View::Perspective, View::Telephoto, View::Isometric } )
    {
      auto lens =
          std::make_unique< PlayerCamera >( player, centre, view, camera );
      game.m_views.at( std::to_underlying( view ) ) = lens.get();
      level.add( std::move( lens ) );
    }
    game.m_use.m_actor = player;
    if ( lost.m_gore )
    {
      lost.m_position.y = .17F;
      auto drop =
          std::make_unique< Pickup >( assets.loadModel( "gore-fragment" ),
                                      lost.m_position, game.m_use, contexts,
                                      Reward{ .m_gore = lost.m_gore,
                                              .m_recovered = true,
                                              .m_origin = lost.m_position } );
      game.m_remains = drop.get();
      level.add( std::move( drop ) );
    }
    for ( const auto& placement : definition.m_placements )
      if ( &placement != spawn )
        place( placement );
    game.m_fires = std::move( fires );
  }

  auto LevelBuilder::resolve( const PlacementDefinition& placement ) const
      -> const ObjectDefinition&
  {
    const auto item = definitions.find( placement.m_objectName );
    if ( item == definitions.end() )
      throw std::invalid_argument( "Unknown object " + placement.m_objectName );
    return *item->second;
  }

  auto LevelBuilder::place( const PlacementDefinition& root ) -> void
  {
    // Local house coordinates are baked in once. Children follow a live entity.
    struct Pending
    {
      const PlacementDefinition& placement;
      EntityId parent{};
      glm::vec3 origin{};
      float heading{};
    };
    std::vector< Pending > pending{ { .placement = root } };
    while ( !pending.empty() )
    {
      const auto [ placement, parent, origin, heading ] = pending.back();
      pending.pop_back();
      const auto& definition = resolve( placement );
      const auto& properties = definition.m_properties;
      validatePlacement( definition, placement, parent );
      const auto angles = placement.m_rotation;
      const auto yaw = heading + angles.y;
      const TransformState pose{
          .m_position =
              origin + glm::angleAxis( heading, up ) * placement.m_position,
          .m_rotation = glm::angleAxis( yaw, up ) *
                        glm::angleAxis( angles.x, glm::vec3{ 1, 0, 0 } ) *
                        glm::angleAxis( angles.z, glm::vec3{ 0, 0, 1 } ) };
      EntityId id{};
      if ( const auto* building =
               std::get_if< HouseDefinition >( &properties ) )
      {
        id = house( *building, pose.m_position, yaw );
        for ( const auto& local : building->m_placements | std::views::reverse )
        {
          const auto& content = resolve( local ).m_properties;
          if ( !std::holds_alternative< PropDefinition >( content ) &&
               !std::holds_alternative< LightDefinition >( content ) &&
               !std::holds_alternative< FireDefinition >( content ) &&
               !std::holds_alternative< AnimalDefinition >( content ) &&
               !std::holds_alternative< WallDefinition >( content ) )
            throw std::invalid_argument( definition.m_name +
                                         ": house placements accept props, "
                                         "lights, fires, animals and walls" );
          pending.push_back( { .placement = local,
                               .origin = pose.m_position,
                               .heading = yaw } );
        }
      }
      else if ( const auto* creature =
                    std::get_if< AnimalDefinition >( &properties ) )
        id = animal( *creature, pose.m_position, yaw );
      else if ( const auto* hearth =
                    std::get_if< FireDefinition >( &properties ) )
        id = fire( *hearth, pose.m_position, yaw );
      else if ( const auto* land =
                    std::get_if< TerrainDefinition >( &properties ) )
        id = terrain( *land, pose.m_position, yaw );
      else if ( const auto* section =
                    std::get_if< WallDefinition >( &properties ) )
        id = facade( *section, pose.m_position, yaw );
      else if ( const auto* wood =
                    std::get_if< TreeDefinition >( &properties ) )
        id = trees.plant(
            level, assets.loadModel( wood->m_model ), pose.m_position, yaw,
            wood->m_bark.empty() ? nullptr
                                 : assets.loadMaterial( wood->m_bark ),
            placement.m_health.value_or( wood->m_health ) );
      else
        id = create( placement, definition, pose );
      if ( id )
        game.m_objectIds[ definition.m_name ].push_back( id );
      // A prop is positioned at its base. Bind its actual centre, including the
      // model height.
      if ( parent )
        level.addChild( parent, id, level.state( id ).m_transform );
      for ( const auto& child : placement.m_children | std::views::reverse )
        pending.push_back( { .placement = child, .parent = id } );
    }
  }

  auto LevelBuilder::create( const PlacementDefinition& placement,
                             const ObjectDefinition& definition,
                             TransformState pose ) -> EntityId
  {
    const auto& properties = definition.m_properties;
    if ( const auto* item = std::get_if< PropDefinition >( &properties ) )
      return prop( *item, placement, pose );
    if ( const auto* floor = std::get_if< FloorDefinition >( &properties ) )
      return ground( *floor, pose );
    if ( const auto* lamp = std::get_if< LightDefinition >( &properties ) )
    {
      const LightSettings settings{
          .m_type = lightType( lamp->m_type ),
          .m_color = lamp->m_color,
          .m_intensity = lamp->m_intensity,
          .m_radius = lamp->m_radius,
          .m_openingAngle = lamp->m_cone,
          .m_considersLightBlocking = lamp->m_shadows };
      auto source =
          std::make_unique< Light >( settings, pose, UpdatePolicy::Never );
      const auto id = source->id();
      level.add( std::move( source ) );
      return id;
    }
    if ( const auto* hero = std::get_if< PlayerDefinition >( &properties ) )
    {
      auto actor = std::make_unique< Player >( assets.loadModel( hero->m_body ),
                                               pose.m_position, game.m_input,
                                               contexts, feedback );
      game.m_player = actor.get();
      player = actor->id();
      level.add( std::move( actor ) );
      return player;
    }
    if ( const auto* saw = std::get_if< WeaponDefinition >( &properties ) )
    {
      if ( saw->m_variant != "saw" )
        throw std::invalid_argument( "Unknown weapon variant " +
                                     saw->m_variant );
      if ( game.m_saw )
        throw std::invalid_argument( "Only one saw pickup is supported" );
      auto pickup = std::make_unique< WeaponEntity >(
          assets.loadModel( saw->m_model ), Weapon::Saw, contexts, feedback,
          pose.m_position, &game.m_use );
      game.m_saw = pickup.get();
      level.add( std::move( pickup ) );
      return game.m_saw->id();
    }
    if ( const auto* district =
             std::get_if< DistrictDefinition >( &properties ) )
    {
      if ( district->m_variant != "farmland" &&
           district->m_variant != "farmSurroundings" )
        throw std::invalid_argument( "Unknown district variant " +
                                     district->m_variant );
      if ( pose.m_position != glm::vec3{} ||
           placement.m_rotation != glm::vec3{} )
        throw std::invalid_argument( "Farmland uses world coordinates" );
      if ( random )
        throw std::invalid_argument( "Duplicate farm district" );
      random.emplace( district->m_seed );
      // Older levels bundled the buildings, wildlife and fires into farmland.
      farmDistrict( district->m_variant == "farmland" );
      return {};
    }
    const Encounter encounter{
        .m_contexts = contexts, .m_feedback = feedback, .m_player = player };
    const Patrol patrol{
        .m_home = pose.m_position,
        .m_end = placement.m_patrolEnd.value_or( pose.m_position ),
        .m_pace = placement.m_pace.value_or( 1.F ) };
    const auto* enemy = std::get_if< EnemyDefinition >( &properties );
    if ( !enemy )
      throw std::logic_error( "Unsupported object " + definition.m_name );
    if ( enemy->m_role == EnemyDefinition::Role::Boss )
    {
      if ( enemy->m_variant != "butcher" )
        throw std::invalid_argument( "Unknown boss variant " +
                                     enemy->m_variant );
      if ( game.m_boss )
        throw std::invalid_argument( "Only one boss is supported" );
      auto actor = std::make_unique< Boss >( assets.loadModel( enemy->m_body ),
                                             encounter, patrol );
      auto& butcher = *actor;
      game.m_boss = actor.get();
      game.m_enemies.push_back( actor.get() );
      level.add( std::move( actor ) );
      auto weapon = std::make_unique< WeaponEntity >(
          assets.loadModel( enemy->m_weapon ), Weapon::Cleaver, contexts,
          feedback );
      auto& cleaver = *weapon;
      level.add( std::move( weapon ) );
      butcher.equip( level, cleaver );
      return butcher.id();
    }
    if ( enemy->m_variant != "shambler" )
      throw std::invalid_argument( "Unknown regular enemy variant " +
                                   enemy->m_variant );
    auto actor = std::make_unique< Shambler >(
        assets.loadModel( enemy->m_body ), encounter, patrol );
    game.m_enemies.push_back( actor.get() );
    level.add( std::move( actor ) );
    return game.m_enemies.back()->id();
  }

  auto LevelBuilder::prop( const PropDefinition& item,
                           const PlacementDefinition& placement,
                           TransformState pose ) -> EntityId
  {
    const auto model = assets.loadModel( item.m_model );
    auto state = ModelEntity::initialState( *model );
    pose.m_position.y += .5F * state.m_geometry.m_dimensions.y;
    state.m_transform = pose;
    const auto solid = placement.m_solid.value_or( item.m_solid );
    state.m_physics.m_mass = placement.m_mass.value_or( item.m_mass );
    if ( state.m_physics.m_mass < 0 ||
         ( state.m_physics.m_mass > 0 && !solid ) )
      throw std::invalid_argument( "Invalid mass for " +
                                   placement.m_objectName );
    const auto kind = fragment( item.m_kind );
    state.m_appearance.m_castsShadow =
        kind != Kind::Glass && kind != Kind::Foliage;
    if ( !item.m_material.empty() )
      state.m_appearance.m_materialOverride =
          assets.loadMaterial( item.m_material );
    setAllCollisionShapesAttribute( state.m_geometry,
                                    CollisionShapeAttribute::Solid, solid );
    return addProp( model, std::move( state ), kind, {},
                    placement.m_destructible.value_or( item.m_destructible ),
                    placement.m_health.value_or( item.m_health ) );
  }

  auto LevelBuilder::ground( const FloorDefinition& floor, TransformState pose )
      -> EntityId
  {
    const auto model = box( floor.m_surface, floor.m_size, 2.1F );
    auto state = ModelEntity::initialState( *model );
    pose.m_position.y -= .5F * floor.m_size.y;
    state.m_transform = pose;
    state.m_geometry.m_collisionMesh.push_back(
        { .m_dimensions = floor.m_size } );
    state.m_appearance.m_decalSurface = DecalSurface::CollisionMesh;
    state.m_updatePolicy = UpdatePolicy::Never;
    auto slab = std::make_unique< ModelEntity >( model, std::move( state ) );
    const auto id = slab->id();
    level.add( std::move( slab ) );
    return id;
  }
}  // namespace chaingore
