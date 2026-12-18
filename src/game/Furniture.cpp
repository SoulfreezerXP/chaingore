
#include <cstddef>
#include <memory>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>
#include <utility>

#include "engine/CollisionHandler.h"
#include "engine/GameObject.h"
#include "engine/Model3D.h"
#include "game/Game.h"
#include "game/Models.h"
namespace game
{
auto Game::addFurniture( engine::ObjectId id, glm::vec2 pos, Model model,
                         float yaw ) -> void
{
  engine::GameObject body;
  DamageRules rules;
  body.setId( id );
  body.setPosition( { pos, 0 } );
  if ( model == Model::Cabinet ) rules.dependentStart = 0;
  if ( model == Model::Bed ) rules.dependentStart = 7;
  body.setRotation( { yaw, 0, 0 } );
  body.setModel( m_models[ static_cast<std::size_t>( model ) ] );
  body.setTint( { .87F, .81F, .71F, 0 } );
  glm::vec3 bounds{};
  engine::FragmentLayout layout;
  const bool needsLayout = !m_furnitureLayouts.contains( model );
  if ( needsLayout ) layout.reserve( 12 );
  const auto add = [ & ]( Model fragment, glm::vec3 center, glm::vec3 half,
                          engine::MaterialID material ) -> void
  {
    if ( needsLayout )
      layout.push_back(
          { .collider = { .offset = center, .halfExtent = half },
            .model = m_models[ static_cast<std::size_t>( fragment ) ],
            .debrisMaterial = material } );
  };
  if ( model == Model::Table )
  {
    bounds = { 1.04F, .74F, .785F };
    add( Model::TableFragmentTop, { 0, 0, .605F }, { .52F, .37F, .18F }, 14 );
    add( Model::TableFragmentLeg0, { -.39F, .26F, .30F }, { .05F, .05F, .30F },
         14 );
    add( Model::TableFragmentLeg1, { -.39F, -.26F, .30F }, { .05F, .05F, .30F },
         14 );
    add( Model::TableFragmentLeg2, { .39F, .26F, .30F }, { .05F, .05F, .30F },
         14 );
    add( Model::TableFragmentLeg3, { .39F, -.26F, .30F }, { .05F, .05F, .30F },
         14 );
  }
  else if ( model == Model::Bed )
  {
    bounds = { 2.4F, 1.33F, 1.385F };
    body.setTint( { .87F, .83F, .75F, 0 } );
    add( Model::BedFragment0_0, { 0.0F, 0.0F, 0.24F }, { 1.2F, 0.625F, 0.16F },
         14 );
    add( Model::BedFragment0_1, { -1.03F, 0.5F, 0.1F },
         { 0.065F, 0.065F, 0.1F }, 14 );
    add( Model::BedFragment0_2, { -1.03F, -0.5F, 0.1F },
         { 0.065F, 0.065F, 0.1F }, 14 );
    add( Model::BedFragment0_3, { 1.03F, 0.5F, 0.1F }, { 0.065F, 0.065F, 0.1F },
         14 );
    add( Model::BedFragment0_4, { 1.03F, -0.5F, 0.1F },
         { 0.065F, 0.065F, 0.1F }, 14 );
    add( Model::BedFragment0_5, { -1.1F, 0.0F, 0.76F },
         { 0.085F, 0.665F, 0.625F }, 14 );
    add( Model::BedFragment0_6, { 1.12F, 0.0F, 0.4F }, { 0.065F, 0.63F, 0.34F },
         14 );
    add( Model::BedFragment1_0, { 0.0F, 0.0F, 0.53F }, { 1.09F, 0.58F, 0.16F },
         21 );
    add( Model::BedFragment2_0, { -0.67F, 0.28F, 0.76F },
         { 0.24F, 0.25F, 0.07F }, 4 );
    add( Model::BedFragment2_1, { -0.67F, -0.28F, 0.76F },
         { 0.24F, 0.25F, 0.07F }, 4 );
  }
  else if ( model == Model::Cabinet )
  {
    bounds = { 0.99F, 0.884F, 2.015F };
    body.setTint( { .85F, .78F, .66F, 0 } );
    add( Model::CabinetFragment0_0, { 0.0F, 0.0F, 1.0F },
         { 0.475F, 0.36F, 0.965F }, 14 );
    add( Model::CabinetFragment0_1, { 0.0F, 0.0F, 1.97F },
         { 0.495F, 0.375F, 0.045F }, 14 );
    add( Model::CabinetFragment0_2, { 0.0F, 0.0F, 0.08F },
         { 0.49F, 0.375F, 0.065F }, 14 );
    add( Model::CabinetFragment0_3, { 0.0F, -0.38F, 0.24F },
         { 0.43F, 0.025F, 0.12F }, 14 );
    add( Model::CabinetFragment1_0, { -0.23F, -0.37F, 1.12F },
         { 0.215F, 0.028F, 0.785F }, 22 );
    add( Model::CabinetFragment1_1, { 0.23F, -0.37F, 1.12F },
         { 0.215F, 0.028F, 0.785F }, 22 );
    add( Model::CabinetFragment2_0, { -0.041F, -0.42F, 1.03F },
         { 0.017F, 0.022F, 0.09F }, 3 );
    add( Model::CabinetFragment2_1, { 0.041F, -0.42F, 1.03F },
         { 0.017F, 0.022F, 0.09F }, 3 );
  }
  else if ( model == Model::Stool )
  {
    bounds = { 0.8F, 0.7F, 0.7F };
    body.setTint( { .73F, .59F, .43F, 0 } );
    add( Model::StoolFragment0_0, { 0.0F, 0.0F, 0.64F }, { 0.4F, 0.35F, 0.06F },
         14 );
    add( Model::StoolFragment0_1, { -0.29F, 0.24F, 0.28F },
         { 0.05F, 0.05F, 0.28F }, 14 );
    add( Model::StoolFragment0_2, { -0.29F, -0.24F, 0.28F },
         { 0.05F, 0.05F, 0.28F }, 14 );
    add( Model::StoolFragment0_3, { 0.29F, 0.24F, 0.28F },
         { 0.05F, 0.05F, 0.28F }, 14 );
    add( Model::StoolFragment0_4, { 0.29F, -0.24F, 0.28F },
         { 0.05F, 0.05F, 0.28F }, 14 );
    add( Model::StoolFragment0_5, { 0.0F, 0.24F, 0.21F },
         { 0.29F, 0.033F, 0.033F }, 14 );
    add( Model::StoolFragment0_6, { 0.0F, -0.24F, 0.21F },
         { 0.29F, 0.033F, 0.033F }, 14 );
  }
  else
  {
    bounds = { 2.22F, 1.0F, 1.24F };
    add( Model::CouchFragment0_0, { -.90F, .32F, .09F }, { .07F, .07F, .09F },
         14 );
    add( Model::CouchFragment0_1, { -.90F, -.32F, .09F }, { .07F, .07F, .09F },
         14 );
    add( Model::CouchFragment0_2, { .90F, .32F, .09F }, { .07F, .07F, .09F },
         14 );
    add( Model::CouchFragment0_3, { .90F, -.32F, .09F }, { .07F, .07F, .09F },
         14 );
    add( Model::CouchFragment1_0, { 0, 0, .28F }, { 1.1F, .48F, .20F }, 23 );
    add( Model::CouchFragment2_0, { -.53F, -.04F, .54F }, { .49F, .38F, .125F },
         19 );
    add( Model::CouchFragment2_1, { .53F, -.04F, .54F }, { .49F, .38F, .125F },
         19 );
    add( Model::CouchFragment3_0, { -.53F, .36F, .88F }, { .51F, .14F, .36F },
         18 );
    add( Model::CouchFragment3_1, { .53F, .36F, .88F }, { .51F, .14F, .36F },
         18 );
    add( Model::CouchFragment4_0, { -.99F, 0, .67F }, { .12F, .48F, .27F },
         20 );
    add( Model::CouchFragment4_1, { .99F, 0, .67F }, { .12F, .48F, .27F }, 20 );
  }
  if ( needsLayout )
    m_furnitureLayouts.emplace(
        model, std::make_shared<const engine::FragmentLayout>( std::move( layout ) ) );
  body.setFragmentLayout( m_furnitureLayouts.at( model ) );
  if ( model != Model::Table )
    body.setCollision( { { .offset = { 0, 0, bounds.z * .5F },
                           .halfExtent = bounds * .5F } } );
  addDamageObject( std::move( body ), rules, { 0, 0, 1.F },
                   { 1.80F, 1.80F, 1.55F } );
}

}  // namespace game
