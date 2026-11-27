#pragma once
#include "src/core/pch.hh"

struct Light
{
  glm::vec3 color     = {1.f, 0.96f, 0.9f};
  float     intensity = 1.f;

  glm::vec3 shadowCenter   = {0, 0, 0};
  float     shadowExtent   = 15.f; // half-width of the box
  float     shadowDistance = 30.f; // light sits this far back along its direction
};
