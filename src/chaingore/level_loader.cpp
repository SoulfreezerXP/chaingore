#include "level_loader.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <exception>
#include <filesystem>
#include <fstream>
#include <glm/ext/vector_float3.hpp>
#include <initializer_list>
#include <iostream>
#include <istream>
#include <limits>
#include <map>
#include <nlohmann/json.hpp>
#include <nlohmann/json_fwd.hpp>
#include <numbers>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "level_definition.h"

namespace chaingore
{
  namespace
  {
    using Json = nlohmann::ordered_json;
    constexpr std::string_view currentVersion = "1.5";

    void require( bool valid, const std::string& reason )
    {
      if ( !valid )
        throw std::invalid_argument( reason );
    }

    // Reject typos in optional fields too, especially collision settings.
    void fields( const Json& value,
                 std::initializer_list< std::string_view > names )
    {
      require( value.is_object(), "expected an object" );
      for ( const auto& [ key, unused ] : value.items() )
        require( std::ranges::contains( names, key ),
                 "unknown field '" + key + "'" );
    }

    void each( const Json& object, const std::string& key, const auto& visit )
    {
      if ( !object.contains( key ) )
        return;
      const auto& values = object.at( key );
      require( values.is_array(), key + " must be an array" );
      for ( std::size_t i = 0; i < values.size(); ++i )
      {
        try
        {
          visit( values.at( i ) );
        }
        catch ( const std::exception& error )
        {
          throw std::invalid_argument( key + "[" + std::to_string( i ) + "]." +
                                       error.what() );
        }
      }
    }

    auto number( const Json& value ) -> float
    {
      require( value.is_number(), "expected a number" );
      const auto result = value.get< float >();
      require( std::isfinite( result ), "non-finite number" );
      return result;
    }

    auto scalar( const Json& data, const std::string& key, float fallback )
        -> float
    {
      return data.contains( key ) ? number( data.at( key ) ) : fallback;
    }

    constexpr float radians = std::numbers::pi_v< float > / 180.F;

    auto health( const Json& data ) -> int
    {
      const auto& value = data.at( "health" );
      require( value.is_number_integer() && value > 0 &&
                   value <= std::numeric_limits< int >::max(),
               "health must be a positive integer" );
      return value.get< int >();
    }

    auto vector3( const Json& data, const std::string& key ) -> glm::vec3
    {
      const auto& values = data.at( key );
      require( values.is_array() && values.size() == 3,
               key + " needs [x,y,z]" );
      return { number( values.at( 0 ) ), number( values.at( 1 ) ),
               number( values.at( 2 ) ) };
    }

    auto dimensions( const Json& data ) -> glm::vec3
    {
      const auto size = vector3( data, "size" );
      require( size.x > 0 && size.y > 0 && size.z > 0,
               "size must be positive" );
      return size;
    }

    auto asset( const Json& data, const std::string& key ) -> std::string
    {
      auto name = data.at( key ).get< std::string >();
      require( !name.empty(), key + " needs an asset name" );
      return name;
    }

    auto sounds( const Json& data, const ObjectDefinition* actor = nullptr )
        -> SoundMapping
    {
      using enum SoundAction;
      static const std::map< std::string_view, SoundAction > actions{
          { "ravens", Ravens },
          { "pickUp", PickUp },
          { "recover", Recover },
          { "swing", Swing },
          { "impact", Impact },
          { "groundImpact", GroundImpact },
          { "block", Block },
          { "hit", Hit },
          { "kill", Kill },
          { "wood", Wood },
          { "metal", Metal },
          { "crash", Crash },
          { "glass", Glass },
          { "inventoryOpen", InventoryOpen },
          { "inventoryClose", InventoryClose },
          { "defeat", Defeat } };
      require( data.is_object(), "expected a sound mapping" );
      if ( actor )
      {
        const auto* enemy =
            std::get_if< EnemyDefinition >( &actor->m_properties );
        if ( !enemy )
          fields( data,
                  { "swing", "block", "hit", "pickUp", "recover", "impact" } );
        else if ( enemy->m_role == EnemyDefinition::Role::Boss )
          fields( data, { "hit", "kill", "groundImpact" } );
        else
          fields( data, { "hit", "kill" } );
      }

      SoundMapping result;
      for ( const auto& [ name, clips ] : data.items() )
      {
        const auto action = actions.find( name );
        require( action != actions.end(),
                 "unknown sound action '" + name + "'" );
        auto& layers = result[ action->second ];
        if ( clips.is_string() )
          layers.push_back( clips.get< std::string >() );
        else
          layers = clips.get< std::vector< std::string > >();
        require( !layers.empty() && !std::ranges::contains( layers, "" ),
                 "empty sound for '" + name + "'" );
      }
      return result;
    }

    // Files written before audio was configurable retain their original mix.
    auto legacyAudio() -> AudioDefinition
    {
      using enum SoundAction;
      const std::vector< std::string > hit{ "chainsaw-swing", "gore-contact",
                                            "gore-bones", "gore-splatter" };
      return { .m_music = "d-trance",
               .m_sawIdle = "chainsaw-idle-loop",
               .m_sounds = { { Ravens, { "ravens" } },
                             { PickUp, { "item-pickup" } },
                             { Recover, { "item-pickup" } },
                             { Swing, { "chainsaw-swing-accent" } },
                             { Impact, { "chainsaw-stone-impact" } },
                             { GroundImpact, { "chainsaw-stone-impact" } },
                             { Metal, { "chainsaw-stone-impact" } },
                             { Block, { "guard-impact" } },
                             { Hit, hit },
                             { Kill, hit },
                             { Wood, { "chainsaw-contact-wall" } },
                             { Crash, { "wall-break" } },
                             { Glass, { "glass-break" } },
                             { InventoryOpen, { "pack-open" } },
                             { InventoryClose, { "pack-close" } },
                             { Defeat, { "defeat" } } } };
    }

    auto light( const Json& data ) -> LightDefinition
    {
      using enum LightDefinition::Type;
      fields( data, { "type", "variant", "color", "intensity", "radius", "cone",
                      "shadows" } );
      LightDefinition result;
      const auto variant = data.value( "variant", "point" );
      if ( variant == "ambient" )
        result.m_type = Ambient;
      else if ( variant == "directional" )
        result.m_type = Directional;
      else if ( variant == "spot" )
        result.m_type = Spot;
      else
        require( variant == "point", "unknown light '" + variant + "'" );
      if ( result.m_type == Point || result.m_type == Spot )
      {
        result.m_radius = number( data.at( "radius" ) );
        require( result.m_radius > 0, "light radius must be positive" );
      }
      if ( data.contains( "color" ) )
        result.m_color = vector3( data, "color" );
      result.m_intensity = scalar( data, "intensity", 1 );
      require( result.m_intensity >= 0, "negative intensity" );
      result.m_shadows = data.value( "shadows", true );
      result.m_cone = scalar( data, "cone", 45 ) * radians;
      require(
          result.m_cone > 0 && result.m_cone <= std::numbers::pi_v< float >,
          "invalid spot cone" );
      return result;
    }

    auto prop( const Json& data ) -> PropDefinition
    {
      fields( data, { "type", "model", "variant", "material", "mass", "solid",
                      "destructible", "health" } );
      PropDefinition result;
      using enum PropDefinition::MaterialKind;
      const auto variant = data.value( "variant", "wood" );
      if ( variant == "metal" )
        result.m_kind = Metal;
      else if ( variant == "glass" )
        result.m_kind = Glass;
      else if ( variant == "foliage" )
        result.m_kind = Foliage;
      else
        require( variant == "wood", "unknown prop variant '" + variant + "'" );
      result.m_model = asset( data, "model" );
      if ( data.contains( "material" ) )
        result.m_material = asset( data, "material" );
      result.m_solid = data.value( "solid", result.m_kind != Foliage );
      result.m_destructible = data.value( "destructible", false );
      if ( data.contains( "health" ) )
        result.m_health = health( data );
      result.m_mass = scalar( data, "mass", 0 );
      require( result.m_mass >= 0, "mass must be non-negative" );
      return result;
    }

    auto placement( const std::string& name, const Json& data )
        -> PlacementDefinition
    {
      fields( data, { "position", "rotation", "health", "mass", "solid",
                      "destructible", "patrolEnd", "pace", "children" } );
      PlacementDefinition item;
      item.m_objectName = name;
      item.m_position = vector3( data, "position" );
      if ( data.contains( "rotation" ) )
        item.m_rotation = vector3( data, "rotation" ) * radians;
      if ( data.contains( "health" ) )
        item.m_health = health( data );
      if ( data.contains( "mass" ) )
        item.m_mass = number( data.at( "mass" ) );
      if ( data.contains( "solid" ) )
        item.m_solid = data.at( "solid" ).get< bool >();
      if ( data.contains( "destructible" ) )
        item.m_destructible = data.at( "destructible" ).get< bool >();
      if ( data.contains( "patrolEnd" ) )
        item.m_patrolEnd = vector3( data, "patrolEnd" );
      if ( data.contains( "pace" ) )
      {
        item.m_pace = number( data.at( "pace" ) );
        require( *item.m_pace > 0, "pace must be positive" );
      }
      return item;
    }

    auto placements( const Json& groups ) -> std::vector< PlacementDefinition >
    {
      struct Group
      {
        const Json& source;
        std::vector< PlacementDefinition >& entries;
      };
      std::vector< PlacementDefinition > result;
      std::vector< Group > pending{ { .source = groups, .entries = result } };
      while ( !pending.empty() )
      {
        const auto [ source, entries ] = pending.back();
        pending.pop_back();
        require( source.is_object(), "expected placements grouped by name" );
        // Finish allocating the siblings before referencing a child's vector.
        std::size_t count = 0;
        for ( const auto& values : source ) count += values.size();
        entries.reserve( count );
        for ( const auto& [ name, unused ] : source.items() )
          each( source, name,
                [ & ]( const Json& data ) -> void
                {
                  auto& item = entries.emplace_back( placement( name, data ) );
                  if ( data.contains( "children" ) )
                    pending.push_back( { .source = data.at( "children" ),
                                         .entries = item.m_children } );
                } );
      }
      return result;
    }

    auto opening( const Json& data ) -> OpeningDefinition
    {
      OpeningDefinition result;
      result.m_at = number( data.at( "at" ) );
      if ( data.at( "type" ) == "door" )
      {
        fields( data, { "type", "at", "width", "height" } );
        result.m_width = scalar( data, "width", 1.8F );
        result.m_height = scalar( data, "height", 2.31F );
        require( result.m_width > 0 && result.m_height > 0,
                 "invalid door size" );
      }
      else
      {
        fields( data, { "type", "at", "sill" } );
        require( data.at( "type" ) == "window", "expected door or window" );
        result.m_type = OpeningDefinition::Type::Window;
        result.m_sill = scalar( data, "sill", .8F );
        require( result.m_sill >= 0, "negative window sill" );
      }
      return result;
    }

    auto wall( const Json& data, WallDefinition result ) -> WallDefinition
    {
      if ( data.contains( "outside" ) )
        result.m_outside = asset( data, "outside" );
      if ( data.contains( "inside" ) )
        result.m_inside = asset( data, "inside" );
      require( !result.m_outside.empty() && !result.m_inside.empty(),
               "missing wall material" );
      result.m_destructible =
          data.value( "destructible", result.m_destructible );
      each( data, "openings",
            [ & ]( const Json& item ) -> void
            {
              result.m_openings.push_back( opening( item ) );
            } );
      std::ranges::sort( result.m_openings, {}, &OpeningDefinition::m_at );
      return result;
    }

    auto house( const Json& data ) -> HouseDefinition
    {
      HouseDefinition result;
      if ( data.contains( "placements" ) )
        result.m_placements = placements( data.at( "placements" ) );
      if ( data.contains( "variant" ) )
      {
        fields( data, { "type", "variant", "placements" } );
        const auto variant = data.at( "variant" ).get< std::string >();
        if ( variant == "farmhouse" )
          result.m_variant = Building::Farm;
        else if ( variant == "barn" )
          result.m_variant = Building::Barn;
        else if ( variant == "cabin" )
          result.m_variant = Building::Cabin;
        else if ( variant == "station" )
          result.m_variant = Building::Station;
        else
          throw std::invalid_argument( "unknown house variant '" + variant +
                                       "'" );
        return result;
      }
      fields( data, { "type", "size", "materials", "rise", "walls",
                      "destructible", "placements" } );
      const auto size = dimensions( data );
      result.m_size = size;
      result.m_rise = scalar( data, "rise", 0 );
      require( result.m_rise >= 0 && size.z > .24F,
               "invalid roof rise or house depth" );
      const auto& materials = data.at( "materials" );
      fields( materials, { "outside", "inside", "roof", "floor" } );
      result.m_floor = asset( materials, "floor" );
      result.m_roof = asset( materials, "roof" );
      WallDefinition base{
          .m_size = { size.x + .24F, size.y, .24F },
          .m_outside = asset( materials, "outside" ),
          .m_inside = asset( materials, "inside" ),
          .m_destructible = data.value( "destructible", true ) };
      const auto walls = data.value( "walls", Json::object() );
      fields( walls, { "front", "back", "left", "right" } );
      constexpr std::array names{ "front", "back", "left", "right" };
      for ( std::size_t i = 0; i < names.size(); ++i )
      {
        if ( i == 2 )
          base.m_size.x = size.z - .24F;
        const auto face = walls.value( names.at( i ), Json::object() );
        fields( face, { "outside", "inside", "destructible", "openings" } );
        result.m_walls.at( i ) = wall( face, base );
      }
      return result;
    }

    auto terrain( const Json& data ) -> TerrainDefinition
    {
      fields( data, { "type", "tileSize", "tiles", "rows" } );
      TerrainDefinition result;
      result.m_tileSize = number( data.at( "tileSize" ) );
      require( result.m_tileSize > 0, "tileSize must be positive" );
      const auto& tiles = data.at( "tiles" );
      require( tiles.is_object(), "expected named terrain tiles" );
      for ( const auto& [ name, tile ] : tiles.items() )
      {
        fields( tile, { "material", "rotation" } );
        require( !name.empty(), "empty tile name" );
        auto& entry = result.m_tiles[ name ];
        entry.m_material = asset( tile, "material" );
        if ( tile.contains( "rotation" ) )
        {
          const auto rotation = vector3( tile, "rotation" );
          require( rotation.x == 0 && rotation.z == 0 &&
                       std::fmod( rotation.y, 90.F ) == 0,
                   "tiles rotate around Y in 90 degree steps" );
          entry.m_yaw = rotation.y * radians;
        }
      }
      each( data, "rows",
            [ & ]( const Json& row ) -> void
            {
              require( row.is_array() && !row.empty(),
                       "expected a row of tile names" );
              require( result.m_rows.empty() ||
                           row.size() == result.m_rows.front().size(),
                       "inconsistent terrain width" );
              auto& entries = result.m_rows.emplace_back(
                  row.get< std::vector< std::string > >() );
              for ( const auto& name : entries )
                require( result.m_tiles.contains( name ),
                         "unknown terrain tile '" + name + "'" );
            } );
      require( !result.m_rows.empty(), "missing terrain rows" );
      return result;
    }

    auto properties( const Json& data, bool legacyEnemyTypes )
        -> decltype( ObjectDefinition::m_properties )
    {
      const auto type = data.at( "type" ).get< std::string >();
      if ( type == "prop" )
        return prop( data );
      if ( type == "light" )
        return light( data );
      if ( type == "house" )
        return house( data );
      if ( type == "wall" )
      {
        fields( data, { "type", "size", "outside", "inside", "destructible",
                        "openings" } );
        WallDefinition section;
        section.m_size = dimensions( data );
        return wall( data, std::move( section ) );
      }
      if ( type == "terrain" )
        return terrain( data );
      if ( type == "floor" )
      {
        fields( data, { "type", "size", "materials" } );
        fields( data.at( "materials" ), { "surface" } );
        return FloorDefinition{
            .m_surface = asset( data.at( "materials" ), "surface" ),
            .m_size = dimensions( data ) };
      }
      if ( type == "tree" )
      {
        fields( data, { "type", "model", "material", "health" } );
        TreeDefinition tree{ .m_model = asset( data, "model" ),
                             .m_bark = data.value( "material", "" ) };
        if ( data.contains( "health" ) )
          tree.m_health = health( data );
        return tree;
      }
      if ( type == "animal" )
      {
        fields( data, { "type", "variant", "model" } );
        const auto variant = data.at( "variant" ).get< std::string >();
        require( variant == "bat" || variant == "raven",
                 "unknown animal variant '" + variant + "'" );
        using enum AnimalDefinition::Type;
        return AnimalDefinition{ .m_type = variant == "bat" ? Bat : Raven,
                                 .m_model = asset( data, "model" ) };
      }
      if ( type == "fire" )
      {
        fields( data, { "type", "variant", "model" } );
        const auto variant = data.at( "variant" ).get< std::string >();
        require( variant == "campfire" || variant == "barrel",
                 "unknown fire variant '" + variant + "'" );
        using enum FireDefinition::Type;
        return FireDefinition{
            .m_type = variant == "campfire" ? Campfire : Barrel,
            .m_model = asset( data, "model" ) };
      }
      if ( type == "district" )
      {
        fields( data, { "type", "variant" } );
        return DistrictDefinition{
            .m_variant = data.at( "variant" ).get< std::string >() };
      }
      if ( type == "weapon" )
      {
        fields( data, { "type", "variant", "model" } );
        return WeaponDefinition{
            .m_variant = data.at( "variant" ).get< std::string >(),
            .m_model = asset( data, "model" ) };
      }
      if ( type == "player" )
      {
        fields( data, { "type", "models", "sounds" } );
        const auto& models = data.at( "models" );
        fields( models, { "body" } );
        return PlayerDefinition{ asset( models, "body" ) };
      }
      if ( legacyEnemyTypes ? ( type == "npc" || type == "boss" )
                            : type == "enemy" )
      {
        EnemyDefinition enemy;
        if ( legacyEnemyTypes )
        {
          fields( data, { "type", "variant", "models", "sounds" } );
          if ( type == "boss" )
            enemy.m_role = EnemyDefinition::Role::Boss;
        }
        else
        {
          fields( data, { "type", "role", "variant", "models", "sounds" } );
          const auto role = data.value( "role", "" );
          require( role == "regular" || role == "boss",
                   "enemy role must be regular or boss" );
          if ( role == "boss" )
            enemy.m_role = EnemyDefinition::Role::Boss;
        }
        enemy.m_variant = data.at( "variant" ).get< std::string >();
        const auto& models = data.at( "models" );
        enemy.m_body = asset( models, "body" );
        if ( enemy.m_role == EnemyDefinition::Role::Boss )
        {
          fields( models, { "body", "weapon" } );
          enemy.m_weapon = asset( models, "weapon" );
        }
        else
          fields( models, { "body" } );
        return enemy;
      }
      throw std::invalid_argument( "unknown type '" + type + "'" );
    }

    auto label( const Json& root, const std::string& field ) -> std::string
    {
      auto text = root.at( field ).get< std::string >();
      require( text.find_first_not_of( " \t\r\n" ) != std::string::npos,
               "missing level " + field );
      return text;
    }

    auto validLevelPath( std::string_view path ) -> bool
    {
      constexpr std::string_view allowed =
          "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_/";
      return !path.empty() && path.front() != '/' && path.back() != '/' &&
             !path.contains( "//" ) &&
             path.find_first_not_of( allowed ) == std::string_view::npos;
    }
  }  // namespace

  auto availableLevels() -> std::vector< LevelEntry >
  {
    std::vector< LevelEntry > levels;
    const std::filesystem::path root{ "levels" };
    for ( const auto& file :
          std::filesystem::recursive_directory_iterator( root ) )
    {
      const auto& path = file.path();
      if ( path.filename() != "level.json" || !file.is_regular_file() )
        continue;
      const auto name =
          path.parent_path().lexically_relative( root ).generic_string();
      if ( !validLevelPath( name ) )
        continue;
      try
      {
        std::ifstream source{ path };
        // Keep only the menu labels. Build the selected level after Start.
        const auto header = Json::parse(
            source,
            []( int, Json::parse_event_t event, const Json& value ) -> bool
            {
              return event != Json::parse_event_t::key || value == "name" ||
                     value == "type" || value == "version";
            } );
        if ( header.at( "version" ) == "1.1" )
          levels.push_back(
              { .m_folder = name, .m_name = name, .m_type = {} } );
        else
        {
          require( header.at( "version" ) == "1.2" ||
                       header.at( "version" ) == "1.4" ||
                       header.at( "version" ) == currentVersion,
                   "unsupported level version" );
          levels.push_back( { .m_folder = name,
                              .m_name = label( header, "name" ),
                              .m_type = label( header, "type" ) } );
        }
      }
      catch ( const std::exception& error )
      {
        std::cerr << path << ": " << error.what() << '\n';
      }
    }
    require( !levels.empty(), "no levels found" );
    std::ranges::sort( levels, {}, &LevelEntry::m_folder );
    return levels;
  }

  auto readLevel( std::istream& source ) -> LevelDefinition
  {
    // Default JSON parsing silently replaces earlier definitions with the same
    // name.
    std::vector< std::set< std::string > > keys;
    const auto uniqueKeys = [ &keys ]( int, Json::parse_event_t event,
                                       const Json& value ) -> bool
    {
      using Event = Json::parse_event_t;
      if ( event == Event::object_start )
        keys.emplace_back();
      else if ( event == Event::object_end )
        keys.pop_back();
      else if ( event == Event::key )
      {
        const auto& name = value.get_ref< const std::string& >();
        require( keys.back().insert( name ).second,
                 "duplicate key '" + name + "'" );
      }
      return true;
    };
    const auto root = Json::parse( source, uniqueKeys );
    LevelDefinition result;
    result.m_version = root.at( "version" ).get< std::string >();
    const bool legacy = result.m_version == "1.1";
    const bool hasPool =
        result.m_version == "1.4" || result.m_version == currentVersion;
    if ( legacy )
    {
      fields( root, { "version", "assets", "objects", "placements", "map" } );
      result.m_audio = legacyAudio();
    }
    else
    {
      require( result.m_version == "1.2" || hasPool,
               "unsupported level version (expected 1.1, 1.2, 1.4 or 1.5)" );
      if ( hasPool )
      {
        const auto* poolKey =
            result.m_version == "1.4" ? "megapoolVersion" : "poolVersion";
        fields( root, { "version", poolKey, "name", "type", "audio", "assets",
                        "dynamicAssets", "objects", "placements", "map" } );
        result.m_poolVersion = label( root, poolKey );
        each( root, "dynamicAssets",
              [ & ]( const Json& path ) -> void
              {
                result.m_dynamicAssets.push_back( path.get< std::string >() );
              } );
      }
      else
        fields( root, { "version", "name", "type", "audio", "assets", "objects",
                        "placements", "map" } );
      result.m_name = label( root, "name" );
      result.m_type = label( root, "type" );
      if ( root.contains( "audio" ) )
      {
        const auto& audio = root.at( "audio" );
        fields( audio, { "music", "sawIdle", "sounds" } );
        if ( audio.contains( "music" ) )
          result.m_audio.m_music = asset( audio, "music" );
        if ( audio.contains( "sawIdle" ) )
          result.m_audio.m_sawIdle = asset( audio, "sawIdle" );
        if ( audio.contains( "sounds" ) )
          result.m_audio.m_sounds = sounds( audio.at( "sounds" ) );
      }
    }
    each( root, "assets",
          [ & ]( const Json& path ) -> void
          {
            result.m_assets.push_back( path.get< std::string >() );
          } );
    if ( root.contains( "map" ) )
    {
      const auto& map = root.at( "map" );
      fields( map, { "center", "width" } );
      const auto& center = map.at( "center" );
      require( center.is_array() && center.size() == 2,
               "map.center needs [x,z]" );
      result.m_mapCentre = { number( center.at( 0 ) ),
                             number( center.at( 1 ) ) };
      result.m_mapWidth = number( map.at( "width" ) );
      require( result.m_mapWidth > 0, "map width must be positive" );
    }
    const auto& objects = root.at( "objects" );
    require( objects.is_object(), "expected named objects" );
    for ( const auto& [ name, data ] : objects.items() )
    {
      require( !name.empty(), "empty object name" );
      try
      {
        result.m_objects.push_back(
            { .m_name = name, .m_properties = properties( data, !hasPool ) } );
        auto& object = result.m_objects.back();
        if ( data.contains( "sounds" ) )
        {
          require( !legacy, "sounds require level version 1.2" );
          object.m_sounds = sounds( data.at( "sounds" ), &object );
        }
        else if ( legacy && std::holds_alternative< PlayerDefinition >(
                                object.m_properties ) )
          object.m_sounds[ SoundAction::Hit ] = { "gore-contact" };
      }
      catch ( const std::exception& error )
      {
        throw std::invalid_argument( "objects." + name + ": " + error.what() );
      }
    }
    result.m_placements = placements( root.at( "placements" ) );
    return result;
  }

  auto loadLevel( std::string_view name ) -> LevelDefinition
  {
    require( validLevelPath( name ), "invalid level name" );
    const auto path = "levels/" + std::string{ name } + "/level.json";
    std::ifstream source{ path };
    if ( !source )
      throw std::runtime_error( "Cannot open " + path );
    try
    {
      return readLevel( source );
    }
    catch ( const std::exception& error )
    {
      throw std::runtime_error( path + ": " + error.what() );
    }
  }
}  // namespace chaingore
