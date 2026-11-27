#pragma once

#include "src/core/pch.hh"
#include <glm/fwd.hpp>

struct Transform
{
  glm::vec3 location = {0, 0, 0};
  glm::quat rotation = {1, 0, 0, 0};
  glm::vec3 scale    = {1, 1, 1};

  glm::vec3 forward() const { return rotation * glm::vec3(0, 0, -1); }
  glm::vec3 right() const { return rotation * glm::vec3(1, 0, 0); }
  glm::vec3 up() const { return rotation * glm::vec3(0, 1, 0); }
};
