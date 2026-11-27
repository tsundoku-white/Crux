#pragma once
#include "src/vulkan/image.hh"

class Context;
class Command;

class ShadowMap
{
public:
  static constexpr uint32_t SIZE = 2048;

  void init(Context &context, Command &command);
  void destroy();

  Image &image() { return m_image; }
  VkImageView getView() const { return m_image.getView(); }
  VkSampler getSampler() const { return m_sampler; }
  VkExtent2D getExtent() const { return {SIZE, SIZE}; }

private:
  Image     m_image;
  VkSampler m_sampler = VK_NULL_HANDLE;
  VkDevice  m_device  = VK_NULL_HANDLE;
};
