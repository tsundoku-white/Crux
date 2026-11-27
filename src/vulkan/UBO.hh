#pragma once
#include "src/core/pch.hh"

// the Uniform Buffer Object
struct UBO
{
  glm::mat4 projectionMatrix = {1.f};
  glm::mat4 viewMatrix       = {1.f};
  glm::mat4 lightViewProj    = {1.f};
  glm::vec4 cameraPos        = {};
  glm::vec4 lightDir         = {0.f, -1.f, 0.f, 0.f};
  glm::vec4 lightColor       = {};
  uint32_t  debugView        = 0;
  uint32_t  _pad[3];
};
