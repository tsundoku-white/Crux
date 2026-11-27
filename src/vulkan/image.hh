#pragma once

#include "src/core/pch.hh"
#include "src/vulkan/buffer.hh"
#include "src/vulkan/command.hh"
#include "src/vulkan/context.hh"
#include <cstdint>
#include <utility>
#include <vulkan/vulkan_core.h>

enum class Samples : uint32_t
{
  X1  = VK_SAMPLE_COUNT_1_BIT,
  X2  = VK_SAMPLE_COUNT_2_BIT,
  X4  = VK_SAMPLE_COUNT_4_BIT,
  X8  = VK_SAMPLE_COUNT_8_BIT,
  X16 = VK_SAMPLE_COUNT_16_BIT,
};

enum class Format : int32_t
{
  Undefined = VK_FORMAT_UNDEFINED,

  R8_Unorm    = VK_FORMAT_R8_UNORM,
  RG8_Snorm   = VK_FORMAT_R8G8_SNORM,
  RGBA8_Unorm = VK_FORMAT_R8G8B8A8_UNORM,
  RGBA8_Srgb  = VK_FORMAT_R8G8B8A8_SRGB,
  BGRA8_Unorm = VK_FORMAT_B8G8R8A8_UNORM,
  BGRA8_Srgb  = VK_FORMAT_B8G8R8A8_SRGB,

  RGB10A2_Unorm  = VK_FORMAT_A2B10G10R10_UNORM_PACK32,
  RG11B10_Ufloat = VK_FORMAT_B10G11R11_UFLOAT_PACK32,

  R32_Float    = VK_FORMAT_R32_SFLOAT,
  RG16_Float   = VK_FORMAT_R16G16_SFLOAT,
  RG32_Float   = VK_FORMAT_R32G32_SFLOAT,
  RGBA16_Float = VK_FORMAT_R16G16B16A16_SFLOAT,
  RGBA32_Float = VK_FORMAT_R32G32B32A32_SFLOAT,

  R32_Uint = VK_FORMAT_R32_UINT,

  D16    = VK_FORMAT_D16_UNORM,
  D32    = VK_FORMAT_D32_SFLOAT,
  D24_S8 = VK_FORMAT_D24_UNORM_S8_UINT,
  D32_S8 = VK_FORMAT_D32_SFLOAT_S8_UINT,
};

enum class Usage : uint32_t
{
  None        = 0,
  Sampled     = VK_IMAGE_USAGE_SAMPLED_BIT,
  Storage     = VK_IMAGE_USAGE_STORAGE_BIT,
  ColorTarget = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT,
  DepthTarget = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT,
  TransferSrc = VK_IMAGE_USAGE_TRANSFER_SRC_BIT,
  TransferDst = VK_IMAGE_USAGE_TRANSFER_DST_BIT,
};

enum class ImageState : uint8_t
{
  Undefined,
  TransferDst,
  TransferSrc,
  ShaderRead,
  ColorAttachment,
  DepthAttachment,
  DepthRead,
  Storage,
  Present,
};

constexpr Usage operator|(Usage a, Usage b)
{
  return static_cast<Usage>(static_cast<uint32_t>(a) | static_cast<uint32_t>(b));
}

constexpr Usage operator&(Usage a, Usage b)
{
  return static_cast<Usage>(static_cast<uint32_t>(a) & static_cast<uint32_t>(b));
}

constexpr VkFormat toVk(Format f)
{
  return static_cast<VkFormat>(f);
}
constexpr VkSampleCountFlagBits toVk(Samples s)
{
  return static_cast<VkSampleCountFlagBits>(s);
}
constexpr VkImageUsageFlags toVk(Usage u)
{
  return static_cast<VkImageUsageFlags>(u);
}

constexpr bool hasStencil(Format f)
{
  return f == Format::D24_S8 || f == Format::D32_S8;
}

constexpr bool isDepth(Format f)
{
  return f == Format::D16 || f == Format::D32 || hasStencil(f);
}

constexpr VkImageAspectFlags aspectOf(Format f)
{
  if (hasStencil(f)) return VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT;
  if (isDepth(f)) return VK_IMAGE_ASPECT_DEPTH_BIT;
  return VK_IMAGE_ASPECT_COLOR_BIT;
}

struct StateInfo
{
  VkImageLayout         layout;
  VkPipelineStageFlags2 stage;
  VkAccessFlags2        access;
};

constexpr StateInfo stateInfo(ImageState s)
{
  switch (s)
  {
    case ImageState::Undefined:
      return {VK_IMAGE_LAYOUT_UNDEFINED, VK_PIPELINE_STAGE_2_NONE, VK_ACCESS_2_NONE};

    case ImageState::TransferDst:
      return {VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,
              VK_ACCESS_2_TRANSFER_WRITE_BIT};

    case ImageState::TransferSrc:
      return {VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,
              VK_ACCESS_2_TRANSFER_READ_BIT};

    case ImageState::ShaderRead:
      return {VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
              VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
              VK_ACCESS_2_SHADER_SAMPLED_READ_BIT};

    case ImageState::ColorAttachment:
      return {VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
              VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
              VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT};

    case ImageState::DepthAttachment:
      return {VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,
              VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT
                | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT,
              VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT
                | VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT};

    case ImageState::DepthRead:
      return {VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL,
              VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
              VK_ACCESS_2_SHADER_SAMPLED_READ_BIT};

    case ImageState::Storage:
      return {VK_IMAGE_LAYOUT_GENERAL, VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
              VK_ACCESS_2_SHADER_STORAGE_READ_BIT | VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT};

    case ImageState::Present:
      return {VK_IMAGE_LAYOUT_PRESENT_SRC_KHR, VK_PIPELINE_STAGE_2_NONE, VK_ACCESS_2_NONE};
  }
  return {VK_IMAGE_LAYOUT_UNDEFINED, VK_PIPELINE_STAGE_2_NONE, VK_ACCESS_2_NONE};
}

// Barrier for any VkImage (swapchain images, or anything not owned by Image).
// Image::transition() forwards to this using its own handle and aspect.
void transitionImage(VkCommandBuffer    cmd,
                     VkImage            image,
                     VkImageAspectFlags aspect,
                     ImageState         from,
                     ImageState         to,
                     uint32_t           baseMip    = 0,
                     uint32_t           levelCount = VK_REMAINING_MIP_LEVELS,
                     uint32_t           baseLayer  = 0,
                     uint32_t           layerCount = 1);

class Image
{
public:
  Image() = default;
  ~Image() { destroy(); }

  Image(const Image &)            = delete;
  Image &operator=(const Image &) = delete;

  Image(Image &&other) noexcept { swap(other); }
  Image &operator=(Image &&other) noexcept
  {
    if (this != &other)
    {
      destroy();
      swap(other);
    }
    return *this;
  }

  void createFromPixels(Context             &context,
                        Command             &command,
                        const void          *rgba,
                        uint32_t             width,
                        uint32_t             height,
                        Format               format,
                        VkSamplerAddressMode addressMode = VK_SAMPLER_ADDRESS_MODE_REPEAT);

  void allocate(Context                 &ctx,
                uint32_t                 w,
                uint32_t                 h,
                uint32_t                 mips,
                Format                   fmt,
                Usage                    usage,
                VmaAllocationCreateFlags flags   = 0,
                Samples                  samples = Samples::X1);

  void createView(VkImageAspectFlags aspect);
  void createSampler(VkSamplerAddressMode addressMode = VK_SAMPLER_ADDRESS_MODE_REPEAT);

  // Transition this image's own handle.
  void transition(VkCommandBuffer cmd,
                  ImageState      from,
                  ImageState      to,
                  uint32_t        baseMip    = 0,
                  uint32_t        levelCount = VK_REMAINING_MIP_LEVELS,
                  uint32_t        baseLayer  = 0,
                  uint32_t        layerCount = 1);

  void destroy();

  VkImage               getImage() const { return m_image; }
  VkImageView           getView() const { return m_view; }
  VkSampler             getSampler() const { return m_sampler; }
  VkFormat              getFormat() const { return m_format; }
  uint32_t              getMipLevels() const { return m_mipLevels; }
  VkSampleCountFlagBits getSamples() const { return m_samples; }
  VkImageAspectFlags    getAspect() const { return m_aspect; }

private:
  void swap(Image &o) noexcept
  {
    std::swap(m_device, o.m_device);
    std::swap(m_physicalDevice, o.m_physicalDevice);
    std::swap(m_allocator, o.m_allocator);
    std::swap(m_alloc, o.m_alloc);
    std::swap(m_image, o.m_image);
    std::swap(m_view, o.m_view);
    std::swap(m_sampler, o.m_sampler);
    std::swap(m_format, o.m_format);
    std::swap(m_mipLevels, o.m_mipLevels);
    std::swap(m_samples, o.m_samples);
    std::swap(m_aspect, o.m_aspect);
  }

  void destroyView();
  void destroySampler();
  void recordMipChain(VkCommandBuffer cmd, uint32_t width, uint32_t height, uint32_t mips);

  VkDevice              m_device         = VK_NULL_HANDLE;
  VkPhysicalDevice      m_physicalDevice = VK_NULL_HANDLE;
  VmaAllocator          m_allocator      = VK_NULL_HANDLE;
  VmaAllocation         m_alloc          = VK_NULL_HANDLE;
  VkImage               m_image          = VK_NULL_HANDLE;
  VkImageView           m_view           = VK_NULL_HANDLE;
  VkSampler             m_sampler        = VK_NULL_HANDLE;
  VkFormat              m_format         = VK_FORMAT_UNDEFINED;
  uint32_t              m_mipLevels      = 0;
  VkSampleCountFlagBits m_samples        = VK_SAMPLE_COUNT_1_BIT;
  VkImageAspectFlags    m_aspect         = VK_IMAGE_ASPECT_COLOR_BIT;
};
