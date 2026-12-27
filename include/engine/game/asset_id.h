#pragma once

#include <cstdint>

namespace engine::game
{
  // Runtime identity within one asset manager. Never persisted or reused.
  // A scoped type keeps asset keys distinct from EntityId and GPU names.
  enum class AssetId : std::uint64_t
  {
    None = 0,
    Max = UINT64_MAX
  };

  enum class AssetType : std::uint8_t
  {
    Model,
    Material,
    Texture,
    Sound
  };
}  // namespace engine::game
