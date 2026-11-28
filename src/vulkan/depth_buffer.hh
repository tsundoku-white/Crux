#pragma once

#include "src/vulkan/context.hh"
#include "src/vulkan/image.hh"

class Command;
class Msaa;

class DepthBuffer
{
private:
  Format m_format;
  Image  m_image;

public:
  void init(Context &context, Command &command, Msaa &msaa);
  void destroy();

  VkImageView getView() { return m_image.getView(); }
  VkImage getImage() { return m_image.getImage(); }
};
