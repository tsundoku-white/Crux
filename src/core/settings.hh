#pragma once

#include "src/vulkan/image.hh"
#include <cstdint>

struct Settings
{
  uint32_t framesInFlight = 3;
  Samples  msaaSamples    = Samples::X4;
  bool     vSync          = true;

  uint32_t fov            = 90;
  uint32_t renderDistance = 9999;
};
