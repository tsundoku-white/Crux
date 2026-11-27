#pragma once

#include "src/vulkan/command.hh"
#include "src/vulkan/context.hh"
#include "src/vulkan/image.hh"

class Msaa
{
private:
  Image   m_image;
  Samples m_samples = Samples::X1;

public:
  static VkSampleCountFlagBits getMaxUsableSampleCount(Context &context);

  void init(Context &context, Command &command, Samples samples);
  void destroy() { m_image.destroy(); }

  bool enabled() const { return m_samples != Samples::X1; }
  VkImageView getView() const { return m_image.getView(); }
  VkImage getImage() const { return m_image.getImage(); }
  Samples getSamples() const { return m_samples; }
};
