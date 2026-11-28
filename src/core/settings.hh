#pragma once

#include "src/vulkan/image.hh"
#include <cstdint>

struct Settings
{
  uint32_t framesInFlight = 3;
  Samples  msaaSamples    = Samples::X4;
  bool     vSync          = false;
};
