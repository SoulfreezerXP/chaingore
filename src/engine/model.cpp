#include "engine/model.h"

#include <string>
#include <utility>

namespace engine
{
  Model::Model( std::string id ) : m_id{ std::move( id ) }
  {
  }

  auto Model::id() const -> const std::string&
  {
    return m_id;
  }
}  // namespace engine
