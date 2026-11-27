#include "msaa.hh"
#include "src/vulkan/command.hh"
#include "src/vulkan/context.hh"
#include "src/vulkan/image.hh"
#include <algorithm>
#include <bit>

VkSampleCountFlagBits Msaa::getMaxUsableSampleCount(Context &context)
{
  VkPhysicalDeviceProperties props;
  vkGetPhysicalDeviceProperties(context.getPhysicalDevice(), &props);

  const VkSampleCountFlags counts =
    props.limits.framebufferColorSampleCounts & props.limits.framebufferDepthSampleCounts;

  return static_cast<VkSampleCountFlagBits>(std::bit_floor(counts));
}

void Msaa::init(Context &context, Command &command, Samples samples)
{
  const uint32_t maxSamples = getMaxUsableSampleCount(context);
  m_samples                 = static_cast<Samples>(
    std::bit_floor(std::clamp(static_cast<uint32_t>(samples), 1u, maxSamples)));
  m_image.destroy();

  if (m_samples == Samples::X1)
    return;

  const VkExtent2D extent = context.getExtent2D();

  m_image.allocate(context, extent.width, extent.height, 1, Format::BGRA8_Srgb, Usage::ColorTarget,
                   0, m_samples);

  m_image.createView(VK_IMAGE_ASPECT_COLOR_BIT);
  VkCommandBuffer cmd = command.onceStart();
  m_image.transition(cmd, ImageState::Undefined, ImageState::ColorAttachment, 0, 1);
  command.onceEnd(cmd);
}
