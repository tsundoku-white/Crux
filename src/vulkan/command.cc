#include "command.hh"
#include "src/vulkan/context.hh"
#include "src/vulkan/depth_buffer.hh"
#include "src/vulkan/descriptor.hh"
#include "src/vulkan/buffer.hh"
#include "src/vulkan/msaa.hh"
#include "src/vulkan/pipeline.hh"
#include <vulkan/vulkan_core.h>
#include "src/vulkan/image.hh"
#include "src/vulkan/shadow_map.hh"
#include <stdexcept>

// -- functions ---------
void Command::init(Context &context, uint32_t framesInFlight)
{
  m_device = context.getDevice();
  m_queue  = context.getGraphicsQueue();

  VkCommandPoolCreateInfo poolInfo{};
  poolInfo.sType            = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
  poolInfo.flags            = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
  poolInfo.queueFamilyIndex = context.getGraphicsFamily();

  if (vkCreateCommandPool(m_device, &poolInfo, nullptr, &m_pool) != VK_SUCCESS)
    throw std::runtime_error("failed to create command pool!");

  m_buffers.resize(framesInFlight);

  VkCommandBufferAllocateInfo allocInfo{};
  allocInfo.sType              = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
  allocInfo.commandPool        = m_pool;
  allocInfo.level              = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
  allocInfo.commandBufferCount = static_cast<uint32_t>(m_buffers.size());

  if (vkAllocateCommandBuffers(m_device, &allocInfo, m_buffers.data()) != VK_SUCCESS)
    throw std::runtime_error("failed to allocate command buffers!");
}

void Command::destroy()
{
  if (m_pool != VK_NULL_HANDLE)
  {
    vkDestroyCommandPool(m_device, m_pool, nullptr);
    m_pool = VK_NULL_HANDLE;
  }
}

VkCommandBuffer Command::onceStart()
{
  VkCommandBufferAllocateInfo allocInfo{};
  allocInfo.sType              = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
  allocInfo.level              = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
  allocInfo.commandPool        = m_pool;
  allocInfo.commandBufferCount = 1;

  VkCommandBuffer commandBuffer;
  if (vkAllocateCommandBuffers(m_device, &allocInfo, &commandBuffer) != VK_SUCCESS)
    throw std::runtime_error("failed to allocate one-shot command buffer!");

  VkCommandBufferBeginInfo beginInfo{};
  beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
  beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;

  if (vkBeginCommandBuffer(commandBuffer, &beginInfo) != VK_SUCCESS)
    throw std::runtime_error("failed to begin one-shot command buffer!");

  return commandBuffer;
}

void Command::onceEnd(VkCommandBuffer commandBuffer)
{
  if (vkEndCommandBuffer(commandBuffer) != VK_SUCCESS)
    throw std::runtime_error("failed to end one-shot command buffer!");

  VkSubmitInfo submitInfo{};
  submitInfo.sType              = VK_STRUCTURE_TYPE_SUBMIT_INFO;
  submitInfo.commandBufferCount = 1;
  submitInfo.pCommandBuffers    = &commandBuffer;

  if (vkQueueSubmit(m_queue, 1, &submitInfo, VK_NULL_HANDLE) != VK_SUCCESS)
    throw std::runtime_error("failed to submit one-shot command buffer!");

  vkQueueWaitIdle(m_queue);
  vkFreeCommandBuffers(m_device, m_pool, 1, &commandBuffer);
}

void Command::record(uint32_t                       currentFrame,
                     uint32_t                       imageIndex,
                     Context                       &context,
                     Pipeline                      &pipeline,
                     Descriptor                    &descriptor,
                     VkDescriptorSet                textureSet,
                     DepthBuffer                   &depthBuffer,
                     Msaa                          &msaa,
                     ShadowMap                     &shadow,
                     std::span<const DrawCall>      drawCalls,
                     const std::optional<DrawCall> &skyDraw)
{
  VkCommandBuffer cmd      = m_buffers[currentFrame];
  VkImage         image    = context.getImages()[imageIndex];
  VkImageView     swapView = context.getImageViews()[imageIndex];
  VkExtent2D      extent   = context.getExtent2D();

  VkCommandBufferBeginInfo begin{};
  begin.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
  begin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
  if (vkBeginCommandBuffer(cmd, &begin) != VK_SUCCESS)
    throw std::runtime_error("failed to begin command buffer!");

  // ---------------------------------------------------------------------------
  // FIX: shadow pass first, using its own pipeline layout (set 0 only).
  // Transition the shadow image DepthRead -> DepthAttachment, render, then
  // transition back to DepthRead so the main pass can sample it.
  // ---------------------------------------------------------------------------
  shadow.image().transition(cmd, ImageState::DepthRead, ImageState::DepthAttachment);

  VkRenderingAttachmentInfo sd{};
  sd.sType                   = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
  sd.imageView               = shadow.getView();
  sd.imageLayout             = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
  sd.loadOp                  = VK_ATTACHMENT_LOAD_OP_CLEAR;
  sd.storeOp                 = VK_ATTACHMENT_STORE_OP_STORE;
  sd.clearValue.depthStencil = {1.0f, 0};

  const VkExtent2D se = shadow.getExtent();
  VkRenderingInfo  sri{};
  sri.sType            = VK_STRUCTURE_TYPE_RENDERING_INFO;
  sri.renderArea       = {{0, 0}, se};
  sri.layerCount       = 1;
  sri.pDepthAttachment = &sd;

  vkCmdBeginRendering(cmd, &sri);
  vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline.getShadowPipeline());

  // CHECK
  VkDescriptorSet set0 = descriptor.getSets()[currentFrame];
  vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline.getShadowLayout(), 0, 1,
                          &set0, 0, nullptr);

  VkViewport svp{0.f, 0.f, static_cast<float>(se.width), static_cast<float>(se.height), 0.f, 1.f};
  VkRect2D   ssc{{0, 0}, se};
  vkCmdSetViewport(cmd, 0, 1, &svp);
  vkCmdSetScissor(cmd, 0, 1, &ssc);

  for (const DrawCall &d : drawCalls)
  {
    VkDeviceSize offset = 0;
    vkCmdBindVertexBuffers(cmd, 0, 1, &d.vertexBuffer, &offset);
    vkCmdBindIndexBuffer(cmd, d.indexBuffer, 0, VK_INDEX_TYPE_UINT32);
    vkCmdDrawIndexed(cmd, d.indexCount, d.instanceCount, d.firstIndex, d.vertexOffset,
                     d.firstInstance);
  }
  vkCmdEndRendering(cmd);

  shadow.image().transition(cmd, ImageState::DepthAttachment, ImageState::DepthRead);

  transitionImage(cmd, image, VK_IMAGE_ASPECT_COLOR_BIT, ImageState::Undefined,
                  ImageState::ColorAttachment);

  if (msaa.enabled())
  {
    // FIX: on frame 0 the MSAA image may still be UNDEFINED; DepthAttachment ->
    // DepthAttachment is a no-op that won't transition from UNDEFINED. Let
    // transitionImage handle UNDEFINED -> ColorAttachment on first use.
    transitionImage(cmd, msaa.getImage(), VK_IMAGE_ASPECT_COLOR_BIT, ImageState::Undefined,
                    ImageState::ColorAttachment);
  }
  transitionImage(cmd, depthBuffer.getImage(), VK_IMAGE_ASPECT_DEPTH_BIT, ImageState::Undefined,
                  ImageState::DepthAttachment);

  VkRenderingAttachmentInfo color{};
  color.sType            = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
  color.loadOp           = VK_ATTACHMENT_LOAD_OP_CLEAR;
  color.clearValue.color = {{0.1f, 0.2f, 0.4f, 1.0f}};
  if (msaa.enabled())
  {
    color.imageView          = msaa.getView();
    color.imageLayout        = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    color.resolveMode        = VK_RESOLVE_MODE_AVERAGE_BIT;
    color.resolveImageView   = swapView;
    color.resolveImageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    color.storeOp            = VK_ATTACHMENT_STORE_OP_DONT_CARE;
  }
  else
  {
    color.imageView   = swapView;
    color.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    color.resolveMode = VK_RESOLVE_MODE_NONE;
    color.storeOp     = VK_ATTACHMENT_STORE_OP_STORE;
  }

  VkRenderingAttachmentInfo depth{};
  depth.sType                   = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
  depth.imageView               = depthBuffer.getView();
  depth.imageLayout             = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
  depth.loadOp                  = VK_ATTACHMENT_LOAD_OP_CLEAR;
  depth.storeOp                 = VK_ATTACHMENT_STORE_OP_DONT_CARE;
  depth.clearValue.depthStencil = {1.0f, 0};

  VkRenderingInfo ri{};
  ri.sType                = VK_STRUCTURE_TYPE_RENDERING_INFO;
  ri.renderArea           = {{0, 0}, extent};
  ri.layerCount           = 1;
  ri.colorAttachmentCount = 1;
  ri.pColorAttachments    = &color;
  ri.pDepthAttachment     = &depth;

  vkCmdBeginRendering(cmd, &ri);
  vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline.getPipeline());

  VkDescriptorSet sets[] = {descriptor.getSets()[currentFrame], textureSet};
  vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline.getLayout(), 0, 2, sets, 0,
                          nullptr);

  VkViewport vp{0.0f, 0.0f, static_cast<float>(extent.width), static_cast<float>(extent.height),
                0.0f, 1.0f};
  VkRect2D   sc{{0, 0}, extent};
  vkCmdSetViewport(cmd, 0, 1, &vp);
  vkCmdSetScissor(cmd, 0, 1, &sc);

  for (const DrawCall &d : drawCalls)
  {
    VkDeviceSize offset = 0;
    vkCmdBindVertexBuffers(cmd, 0, 1, &d.vertexBuffer, &offset);
    vkCmdBindIndexBuffer(cmd, d.indexBuffer, 0, VK_INDEX_TYPE_UINT32);
    vkCmdDrawIndexed(cmd, d.indexCount, d.instanceCount, d.firstIndex, d.vertexOffset,
                     d.firstInstance);
  }

  if (skyDraw)
  {
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline.getSkyboxPipeline());

    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline.getLayout(), 0, 2, sets,
                            0, nullptr);

    VkDeviceSize offset = 0;
    vkCmdBindVertexBuffers(cmd, 0, 1, &skyDraw->vertexBuffer, &offset);
    vkCmdBindIndexBuffer(cmd, skyDraw->indexBuffer, 0, VK_INDEX_TYPE_UINT32);
    vkCmdDrawIndexed(cmd, skyDraw->indexCount, 1, 0, 0, skyDraw->firstInstance);
  }

  vkCmdEndRendering(cmd);

  transitionImage(cmd, image, VK_IMAGE_ASPECT_COLOR_BIT, ImageState::ColorAttachment,
                  ImageState::Present);

  if (vkEndCommandBuffer(cmd) != VK_SUCCESS)
    throw std::runtime_error("failed to end command buffer!");
}
