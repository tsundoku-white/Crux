#pragma once

#include "src/core/pch.hh"
#include "src/resource/resource_manager.hh"
#include "src/vulkan/depth_buffer.hh"
#include "src/vulkan/msaa.hh"
#include "src/resource/texture_manager.hh"
#include "src/vulkan/shadow_map.hh"

class Command;
class Context;
class Pipeline;
class Platform;
class Descriptor;

class Render
{
private:
  VkDevice                     m_device              = VK_NULL_HANDLE;
  VkSwapchainKHR               m_swapchain           = VK_NULL_HANDLE;
  VkQueue                      m_graphicsQueue       = VK_NULL_HANDLE;
  VkQueue                      m_presentQueue        = VK_NULL_HANDLE;
  std::vector<VkCommandBuffer> m_commandBuffers      = {};
  uint32_t                     m_frameInFlight       = 3;
  std::vector<VkSemaphore>     m_availableSemaphores = {};
  std::vector<VkSemaphore>     m_finishedSemaphores  = {};
  std::vector<VkFence>         m_inFlight            = {};
  uint32_t                     m_currentFrame        = 0;

  DepthBuffer *m_depthBuffer;
  Msaa        *m_msaa;
  ShadowMap   *m_shadowMap;

  void createFinishedSemaphores(uint32_t count);
  void createSyncObjects(uint32_t imageCount);
  void recreate(Context &context, Command &command, ResourceManager &resourceManger);

public:
  void init(Context     &context,
            Command     &command,
            DepthBuffer &depthBuffer,
            Msaa        &msaa,
            ShadowMap   &shadowMap);
  void destroy();
  void draw(Context         &context,
            Platform        &platform,
            Command         *command,
            Pipeline        &pipeline,
            Descriptor      &descriptor,
            TextureManager  &textures,
            ResourceManager &resourceManager);

  float deltaTime = 0;
};
