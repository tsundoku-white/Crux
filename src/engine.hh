#pragma once

#include "src/ecs/register.hh"
#include "src/platform/platform.hh"
#include "src/platform/input.hh"
#include "src/vulkan/context.hh"
#include "src/vulkan/descriptor.hh"
#include "src/core/settings.hh"
#include "src/vulkan/msaa.hh"
#include "src/vulkan/pipeline.hh"
#include "src/vulkan/command.hh"
#include "src/vulkan/buffer.hh"
#include "src/resource/texture_manager.hh"
#include "src/vulkan/render.hh"
#include "src/vulkan/depth_buffer.hh"
#include "src/resource/resource_manager.hh"
#include "src/vulkan/shadow_map.hh"

class Engine
{
private:
  // rendering
  Platform        m_platform;
  Context         m_context;
  Pipeline        m_pipeline;
  Command         m_command;
  Descriptor      m_descriptor;
  TextureManager  m_textures;
  ResourceManager m_resourceManager;
  DepthBuffer     m_depthBuffer;
  Msaa            m_msaa;
  ShadowMap       m_shadowMap;
  Render          m_render;

public:
  // -- setup ----------
  Engine();
  ~Engine();
  bool running();
  void close();
  void render();
  // -- models ------------
  Input    input;
  Registry registery;

  float    deltaTime = 0;
  Settings settings;
};
