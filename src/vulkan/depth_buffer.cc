#include "depth_buffer.hh"
#include "src/vulkan/context.hh"
#include "src/vulkan/image.hh"
#include "src/vulkan/msaa.hh"
#include <vulkan/vulkan_core.h>
void DepthBuffer::init(Context &context, Command &command, Msaa &msaa)
{
  m_format = Format::D32;
  m_image.allocate(context, context.getExtent2D().width, context.getExtent2D().height, 1, m_format,
                   Usage::DepthTarget, 0, msaa.getSamples());

  const VkImageAspectFlags aspect = aspectOf(Format::D32);

  VkCommandBuffer cmd = command.onceStart();
  m_image.transition(cmd, ImageState::Undefined, ImageState::DepthAttachment);
  command.onceEnd(cmd);

  m_image.createView(aspect);
}

void DepthBuffer::destroy()
{
  m_image.destroy();
}
