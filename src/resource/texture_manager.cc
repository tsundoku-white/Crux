#include "texture_manager.hh"
#include "src/vulkan/command.hh"
#include "src/vulkan/context.hh"
#include "src/vulkan/image.hh"
#include <bit>
#include <print>
#include <stb_image.h>
#include <stdexcept>
#include <vector>
#include <vulkan/vulkan_core.h>

namespace
{
// float32 -> float16 (round to nearest even). Overflow clamps to the max finite
// half (65504) instead of inf, so a hot HDR pixel cannot poison bloom/blur with NaNs.
uint16_t floatToHalf(float f)
{
  const uint32_t x    = std::bit_cast<uint32_t>(f);
  const uint32_t sign = (x >> 16) & 0x8000u;
  const uint32_t e8   = (x >> 23) & 0xFFu;
  uint32_t       mant = x & 0x7FFFFFu;

  if (e8 == 0xFFu)
    return static_cast<uint16_t>(sign | 0x7C00u | (mant ? 0x200u : 0u));

  const int32_t exp = static_cast<int32_t>(e8) - 127 + 15;
  if (exp >= 31)
    return static_cast<uint16_t>(sign | 0x7BFFu);

  if (exp <= 0)
  {
    if (exp < -10)
      return static_cast<uint16_t>(sign);
    mant |= 0x800000u;
    const uint32_t shift = static_cast<uint32_t>(14 - exp);
    uint32_t       half  = mant >> shift;
    const uint32_t rem   = mant & ((1u << shift) - 1u);
    const uint32_t mid   = 1u << (shift - 1u);
    if (rem > mid || (rem == mid && (half & 1u)))
      ++half;
    return static_cast<uint16_t>(sign | half);
  }

  uint32_t       half = (static_cast<uint32_t>(exp) << 10) | (mant >> 13);
  const uint32_t rem  = mant & 0x1FFFu;
  if (rem > 0x1000u || (rem == 0x1000u && (half & 1u)))
    ++half;
  if (half >= 0x7C00u)
    return static_cast<uint16_t>(sign | 0x7BFFu);
  return static_cast<uint16_t>(sign | half);
}
} // namespace

void TextureManager::init(Context &context, Command &command)
{
  // get device and store private and localy
  m_device = context.getDevice();

  // set the max count of textures
  VkDescriptorSetLayoutBinding binding {};
  binding.binding         = 0;
  binding.descriptorType  = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
  binding.descriptorCount = MAX_TEXTURES;
  binding.stageFlags      = VK_SHADER_STAGE_FRAGMENT_BIT;

  // unused slots may stay unwritten
  VkDescriptorBindingFlags flags = VK_DESCRIPTOR_BINDING_PARTIALLY_BOUND_BIT;

  VkDescriptorSetLayoutBindingFlagsCreateInfo flagsInfo {};
  flagsInfo.sType         = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_BINDING_FLAGS_CREATE_INFO;
  flagsInfo.bindingCount  = 1;
  flagsInfo.pBindingFlags = &flags;

  VkDescriptorSetLayoutCreateInfo layoutInfo {};
  layoutInfo.sType        = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
  layoutInfo.pNext        = &flagsInfo;
  layoutInfo.bindingCount = 1;
  layoutInfo.pBindings    = &binding;
  if (vkCreateDescriptorSetLayout(m_device, &layoutInfo, nullptr, &m_layout) != VK_SUCCESS)
    throw std::runtime_error("failed to create texture set layout!");

  VkDescriptorPoolSize size {VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, MAX_TEXTURES};

  VkDescriptorPoolCreateInfo poolInfo {};
  poolInfo.sType         = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
  poolInfo.maxSets       = 1;
  poolInfo.poolSizeCount = 1;
  poolInfo.pPoolSizes    = &size;
  if (vkCreateDescriptorPool(m_device, &poolInfo, nullptr, &m_pool) != VK_SUCCESS)
    throw std::runtime_error("failed to create texture descriptor pool!");

  // allocation
  VkDescriptorSetAllocateInfo allocInfo {};
  allocInfo.sType              = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
  allocInfo.descriptorPool     = m_pool;
  allocInfo.descriptorSetCount = 1;
  allocInfo.pSetLayouts        = &m_layout;
  if (vkAllocateDescriptorSets(m_device, &allocInfo, &m_set) != VK_SUCCESS)
    throw std::runtime_error("failed to allocate texture descriptor set!");

  // make sure the textures dont move.
  m_images.reserve(MAX_TEXTURES);

  // index 0: white (RGBA byte order, same as stb output).
  const uint8_t white[4] = {255, 255, 255, 255};
  add(context, command, "<white>", white, 1, 1, Format::RGBA8_Srgb);
  // index 1 (FLAT_NORMAL): flat tangent-space normal, linear data.
  const uint8_t flat[4] = {128, 128, 255, 255};
  add(context, command, "<flat_normal>", flat, 1, 1, Format::RGBA8_Unorm);
}

uint32_t
TextureManager::load(Context &context, Command &command, const std::string &path, TextureKind kind)
{
  // Only Color data is sRGB. Normal and Data maps are linear.
  const bool        srgb     = kind == TextureKind::Color;
  const uint32_t    fallback = kind == TextureKind::Normal ? FLAT_NORMAL : 0u;
  const std::string key      = srgb ? path : path + "|linear";

  // make sure the texture does not exist already (same key used for lookup and store).
  if (auto it = m_cache.find(key); it != m_cache.end())
    return it->second;

  // load the file pixel data.
  int      w = 0, h = 0, channels = 0;
  stbi_uc *pixels = stbi_load(path.c_str(), &w, &h, &channels, STBI_rgb_alpha);

  // if not found, cache and return the fallback so we only warn once.
  if (!pixels)
  {
    std::print("texture not found: {}\n", path);
    m_cache[key] = fallback;
    return fallback;
  }

  // stb returns R,G,B,A byte order, so the Vulkan format must be RGBA too.
  const Format format = srgb ? Format::RGBA8_Srgb : Format::RGBA8_Unorm;

  uint32_t index = 0;
  try
  {
    index = add(context, command, key, pixels, static_cast<uint32_t>(w), static_cast<uint32_t>(h),
                format);
  }
  catch (...)
  {
    stbi_image_free(pixels);
    throw;
  }
  stbi_image_free(pixels);
  return index;
}

uint32_t TextureManager::loadHDR(Context &context, Command &command, const std::string &path)
{
  // make sure the texture does not exist already.
  if (auto it = m_cache.find(path); it != m_cache.end())
    return it->second;

  // load the file pixel data.
  int w = 0, h = 0, channels = 0;
  stbi_set_flip_vertically_on_load(true);
  float *pixels = stbi_loadf(path.c_str(), &w, &h, &channels, 4);
  stbi_set_flip_vertically_on_load(false);

  // if not found, cache and return white so we only warn once.
  if (!pixels)
  {
    std::print("hdr not found, using white: {}\n", path);
    m_cache[path] = 0;
    return 0;
  }

  // RGBA32F is not guaranteed to be linear filterable, RGBA16F is. Convert on the CPU.
  const size_t          count = static_cast<size_t>(w) * static_cast<size_t>(h) * 4;
  std::vector<uint16_t> half(count);
  for (size_t i = 0; i < count; ++i)
    half[i] = floatToHalf(pixels[i]);
  stbi_image_free(pixels);

  // equirect maps wrap horizontally but must not wrap over the poles.
  return add(context, command, path, half.data(), static_cast<uint32_t>(w),
             static_cast<uint32_t>(h), Format::RGBA16_Float, VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE);
}

uint32_t TextureManager::add(Context             &context,
                             Command             &command,
                             const std::string   &key,
                             const void          *rgba,
                             uint32_t             w,
                             uint32_t             h,
                             Format               format,
                             VkSamplerAddressMode addressMode)
{
  // check if the texture thats being created does not exeed the max count.
  if (m_images.size() >= MAX_TEXTURES)
    throw std::runtime_error("texture array is full");

  // build the image locally first, so a failure never leaves a half-built entry in m_images.
  Image img;
  img.createFromPixels(context, command, rgba, w, h, format, addressMode);

  const uint32_t index = static_cast<uint32_t>(m_images.size());

  // set up the descriptor.
  VkDescriptorImageInfo info {img.getSampler(), img.getView(),
                              VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};

  // write it to memory.
  VkWriteDescriptorSet write {};
  write.sType           = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
  write.dstSet          = m_set;
  write.dstBinding      = 0;
  write.dstArrayElement = index;
  write.descriptorCount = 1;
  write.descriptorType  = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
  write.pImageInfo      = &info;
  vkUpdateDescriptorSets(m_device, 1, &write, 0, nullptr);

  // commit: handles stay the same after the move, so the descriptor stays valid.
  m_images.push_back(std::move(img));

  // cache it to its index.
  m_cache[key] = index;
  return index;
}

// clear resources
void TextureManager::destroy()
{
  for (Image &img : m_images)
    img.destroy();
  m_images.clear();
  m_cache.clear();

  if (m_pool != VK_NULL_HANDLE)
    vkDestroyDescriptorPool(m_device, m_pool, nullptr);
  if (m_layout != VK_NULL_HANDLE)
    vkDestroyDescriptorSetLayout(m_device, m_layout, nullptr);

  m_pool   = VK_NULL_HANDLE;
  m_layout = VK_NULL_HANDLE;
  m_set    = VK_NULL_HANDLE;
}
