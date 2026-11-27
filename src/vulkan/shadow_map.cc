#include "shadow_map.hh"
#include "src/vulkan/command.hh"
#include "src/vulkan/context.hh"

void ShadowMap::init(Context &context, Command &command)
{
  m_device = context.getDevice();

  m_image.allocate(context, SIZE, SIZE, 1, Format::D32, Usage::DepthTarget | Usage::Sampled);
  m_image.createView(VK_IMAGE_ASPECT_DEPTH_BIT);

  // start in the "sampled" layout: every frame's shadow pass transitions DepthRead ->
  // DepthAttachment
  VkCommandBuffer cmd = command.onceStart();
  m_image.transition(cmd, ImageState::Undefined, ImageState::DepthRead);
  command.onceEnd(cmd);

  VkSamplerCreateInfo s{};
  s.sType        = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
  s.magFilter    = VK_FILTER_LINEAR; // hardware 2x2 PCF
  s.minFilter    = VK_FILTER_LINEAR;
  s.mipmapMode   = VK_SAMPLER_MIPMAP_MODE_NEAREST;
  s.addressModeU = s.addressModeV = s.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER;
  s.borderColor   = VK_BORDER_COLOR_FLOAT_OPAQUE_WHITE; // outside the map = lit
  s.compareEnable = VK_TRUE;
  s.compareOp     = VK_COMPARE_OP_LESS_OR_EQUAL;
  s.maxLod        = 0.f;
  if (vkCreateSampler(m_device, &s, nullptr, &m_sampler) != VK_SUCCESS)
    throw std::runtime_error("failed to create shadow sampler");
}

void ShadowMap::destroy()
{
  if (m_sampler != VK_NULL_HANDLE) vkDestroySampler(m_device, m_sampler, nullptr);
  m_sampler = VK_NULL_HANDLE;
  m_image.destroy();
}
