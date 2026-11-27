#include "image.hh"
#include "src/core/pch.hh"
#include "src/vulkan/command.hh"
#include <algorithm>
#include <bit>
#include <stdexcept>
#include <vulkan/vulkan_core.h>

namespace
{
uint32_t bytesPerPixel(VkFormat f)
{
  switch (f)
  {
    case VK_FORMAT_R32G32B32A32_SFLOAT:
      return 16;
    case VK_FORMAT_R16G16B16A16_SFLOAT:
      return 8;
    case VK_FORMAT_R8G8B8A8_UNORM:
    case VK_FORMAT_R8G8B8A8_SRGB:
    case VK_FORMAT_B8G8R8A8_UNORM:
    case VK_FORMAT_B8G8R8A8_SRGB:
      return 4;
    default:
      throw std::runtime_error("bytesPerPixel: unsupported format!");
  }
}

bool supportsLinearBlit(VkPhysicalDevice gpu, VkFormat fmt)
{
  constexpr VkFormatFeatureFlags need = VK_FORMAT_FEATURE_BLIT_SRC_BIT
                                        | VK_FORMAT_FEATURE_BLIT_DST_BIT
                                        | VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT;
  VkFormatProperties             props;
  vkGetPhysicalDeviceFormatProperties(gpu, fmt, &props);
  return (props.optimalTilingFeatures & need) == need;
}
} // namespace

// -- free function ---------
void transitionImage(VkCommandBuffer    cmd,
                     VkImage            image,
                     VkImageAspectFlags aspect,
                     ImageState         from,
                     ImageState         to,
                     uint32_t           baseMip,
                     uint32_t           levelCount,
                     uint32_t           baseLayer,
                     uint32_t           layerCount)
{
  const StateInfo src = stateInfo(from);
  const StateInfo dst = stateInfo(to);

  VkImageMemoryBarrier2 b{};
  b.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2;
  // From Undefined there is nothing to wait on, but a swapchain image is only
  // free once the acquire semaphore fires at its first use. Chaining to dst.stage
  // keeps the layout change from running before that.
  b.srcStageMask        = (from == ImageState::Undefined) ? dst.stage : src.stage;
  b.srcAccessMask       = src.access;
  b.dstStageMask        = dst.stage;
  b.dstAccessMask       = dst.access;
  b.oldLayout           = src.layout;
  b.newLayout           = dst.layout;
  b.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
  b.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
  b.image               = image;
  b.subresourceRange    = {aspect, baseMip, levelCount, baseLayer, layerCount};

  VkDependencyInfo dep{};
  dep.sType                   = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
  dep.imageMemoryBarrierCount = 1;
  dep.pImageMemoryBarriers    = &b;
  vkCmdPipelineBarrier2(cmd, &dep);
}

// -- Image ---------
void Image::allocate(Context                 &context,
                     uint32_t                 w,
                     uint32_t                 h,
                     uint32_t                 mips,
                     Format                   fmt,
                     Usage                    usage,
                     VmaAllocationCreateFlags flags,
                     Samples                  samples)
{
  // make sure old resources are gone.
  destroy();

  m_device         = context.getDevice();
  m_allocator      = context.getAllocator();
  m_physicalDevice = context.getPhysicalDevice();
  m_format         = toVk(fmt);
  m_aspect         = aspectOf(fmt);
  m_mipLevels      = mips;
  m_samples        = toVk(samples);

  VkImageCreateInfo imageInfo{};
  imageInfo.sType         = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
  imageInfo.imageType     = VK_IMAGE_TYPE_2D;
  imageInfo.extent        = {w, h, 1};
  imageInfo.mipLevels     = m_mipLevels;
  imageInfo.arrayLayers   = 1;
  imageInfo.format        = m_format;
  imageInfo.tiling        = VK_IMAGE_TILING_OPTIMAL;
  imageInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
  imageInfo.usage         = toVk(usage);
  imageInfo.samples       = m_samples;
  imageInfo.sharingMode   = VK_SHARING_MODE_EXCLUSIVE;

  VmaAllocationCreateInfo allocInfo{};
  allocInfo.usage         = VMA_MEMORY_USAGE_AUTO;
  allocInfo.requiredFlags = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
  allocInfo.flags         = flags;

  if (vmaCreateImage(m_allocator, &imageInfo, &allocInfo, &m_image, &m_alloc, nullptr)
      != VK_SUCCESS)
    throw std::runtime_error("failed to create image!");
}

void Image::createView(VkImageAspectFlags aspect)
{
  destroyView();

  VkImageViewCreateInfo viewInfo{};
  viewInfo.sType            = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
  viewInfo.image            = m_image;
  viewInfo.viewType         = VK_IMAGE_VIEW_TYPE_2D;
  viewInfo.format           = m_format;
  viewInfo.subresourceRange = {aspect, 0, m_mipLevels, 0, 1};
  if (vkCreateImageView(m_device, &viewInfo, nullptr, &m_view) != VK_SUCCESS)
    throw std::runtime_error("failed to create image view!");
}

void Image::createSampler(VkSamplerAddressMode addressMode)
{
  destroySampler();

  VkPhysicalDeviceFeatures supportedFeatures;
  vkGetPhysicalDeviceFeatures(m_physicalDevice, &supportedFeatures);

  VkPhysicalDeviceProperties properties{};
  vkGetPhysicalDeviceProperties(m_physicalDevice, &properties);

  const bool     aniso    = supportedFeatures.samplerAnisotropy == VK_TRUE;
  const float    maxAniso = std::min(properties.limits.maxSamplerAnisotropy, 16.0f);
  const VkFilter filter   = VK_FILTER_LINEAR;

  VkSamplerCreateInfo s{};
  s.sType        = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
  s.magFilter    = filter;
  s.minFilter    = filter;
  s.mipmapMode   = VK_SAMPLER_MIPMAP_MODE_LINEAR;
  s.addressModeU = s.addressModeV = s.addressModeW = addressMode;
  s.borderColor                                    = VK_BORDER_COLOR_INT_OPAQUE_BLACK;
  s.mipLodBias                                     = 0.0f;
  s.minLod                                         = 0.0f;
  s.maxLod                                         = VK_LOD_CLAMP_NONE;
  s.anisotropyEnable                               = aniso ? VK_TRUE : VK_FALSE;
  s.maxAnisotropy                                  = aniso ? maxAniso : 1.0f;
  s.compareEnable                                  = VK_TRUE;
  s.compareOp                                      = VK_COMPARE_OP_LESS_OR_EQUAL;
  if (vkCreateSampler(m_device, &s, nullptr, &m_sampler) != VK_SUCCESS)
    throw std::runtime_error("failed to create sampler!");
}

void Image::transition(VkCommandBuffer cmd,
                       ImageState      from,
                       ImageState      to,
                       uint32_t        baseMip,
                       uint32_t        levelCount,
                       uint32_t        baseLayer,
                       uint32_t        layerCount)
{
  transitionImage(cmd, m_image, m_aspect, from, to, baseMip, levelCount, baseLayer, layerCount);
}

void Image::recordMipChain(VkCommandBuffer cmd, uint32_t width, uint32_t height, uint32_t mips)
{
  int32_t mipW = static_cast<int32_t>(width);
  int32_t mipH = static_cast<int32_t>(height);

  for (uint32_t i = 1; i < mips; ++i)
  {
    transition(cmd, ImageState::TransferDst, ImageState::TransferSrc, i - 1, 1);

    const int32_t nextW = mipW > 1 ? mipW / 2 : 1;
    const int32_t nextH = mipH > 1 ? mipH / 2 : 1;

    VkImageBlit blit{};
    blit.srcSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, i - 1, 0, 1};
    blit.srcOffsets[1]  = {mipW, mipH, 1};
    blit.dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, i, 0, 1};
    blit.dstOffsets[1]  = {nextW, nextH, 1};
    vkCmdBlitImage(cmd, m_image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, m_image,
                   VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &blit, VK_FILTER_LINEAR);
    transition(cmd, ImageState::TransferSrc, ImageState::ShaderRead, i - 1, 1);

    mipW = nextW;
    mipH = nextH;
  }

  transition(cmd, ImageState::TransferDst, ImageState::ShaderRead, mips - 1, 1);
}

void Image::createFromPixels(Context             &context,
                             Command             &command,
                             const void          *rgba,
                             uint32_t             width,
                             uint32_t             height,
                             Format               format,
                             VkSamplerAddressMode addressMode)
{
  const VkDeviceSize imageSize =
    static_cast<VkDeviceSize>(width) * height * bytesPerPixel(toVk(format));

  const bool     canMip = supportsLinearBlit(context.getPhysicalDevice(), toVk(format));
  const uint32_t mips = canMip ? static_cast<uint32_t>(std::bit_width(std::max(width, height))) : 1;

  allocate(context, width, height, mips, format,
           Usage::TransferSrc | Usage::TransferDst | Usage::Sampled);

  Buffer staging;
  staging.createDynamic(context, BufferKind::Texture, imageSize);
  staging.update(rgba, imageSize);

  VkCommandBuffer cmd = command.onceStart();

  transition(cmd, ImageState::Undefined, ImageState::TransferDst, 0, mips);

  VkBufferImageCopy region{};
  region.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
  region.imageExtent      = {width, height, 1};
  vkCmdCopyBufferToImage(cmd, staging.handle(), m_image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1,
                         &region);

  recordMipChain(cmd, width, height, mips);

  command.onceEnd(cmd);

  createView(VK_IMAGE_ASPECT_COLOR_BIT);
  createSampler(addressMode);
}

void Image::destroyView()
{
  if (m_view != VK_NULL_HANDLE) vkDestroyImageView(m_device, m_view, nullptr);
  m_view = VK_NULL_HANDLE;
}

void Image::destroySampler()
{
  if (m_sampler != VK_NULL_HANDLE) vkDestroySampler(m_device, m_sampler, nullptr);
  m_sampler = VK_NULL_HANDLE;
}

// free resources.
void Image::destroy()
{
  destroySampler();
  destroyView();
  if (m_image != VK_NULL_HANDLE) vmaDestroyImage(m_allocator, m_image, m_alloc);

  m_image          = VK_NULL_HANDLE;
  m_alloc          = VK_NULL_HANDLE;
  m_device         = VK_NULL_HANDLE;
  m_physicalDevice = VK_NULL_HANDLE;
  m_allocator      = VK_NULL_HANDLE;
  m_format         = VK_FORMAT_UNDEFINED;
  m_mipLevels      = 0;
  m_samples        = VK_SAMPLE_COUNT_1_BIT;
  m_aspect         = VK_IMAGE_ASPECT_COLOR_BIT;
}
