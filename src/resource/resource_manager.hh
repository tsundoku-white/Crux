#pragma once

#include "src/ecs/register.hh"
#include "src/vulkan/UBO.hh"
#include "src/vulkan/draw_call.hh"
#include "src/core/pch.hh"

class Command;
class Context;
class Descriptor;
class TextureManager;

class ResourceManager
{
private:
  Registry       *m_registry;
  Descriptor     *m_descriptor;
  Context        *m_context;
  Command        *m_command;
  TextureManager *m_textures = nullptr;
  UBO             m_ubo;
  uint32_t        m_currentFrame = 0;

  // camera
  bool  m_prespectiveUpdate = true;
  float m_aspectRatio       = 16.f / 9.f;

  std::optional<DrawCall> m_skyDraw   = std::nullopt;
  std::vector<EntityID>   m_entities  = {};
  std::vector<DrawCall>   m_drawCalls = {};
  std::vector<ObjectData> m_objects   = {};

  // -- functions ---------
  void cachedModels();
  void createModels();
  void createMaterials();
  void cacheSkybox();
  // componets
  void updateCamera();
  void updateTransform();
  void updateModel();
  void updateLight();

  bool
  loadMeshData(std::vector<Vertex> &vertex, std::vector<uint32_t> &index, const std::string &path);

  void buildDrawCalls();
  bool uploadMesh(Mesh &mesh);

public:
  // -- functions ---------
  void init(Registry       &registry,
            Context        &context,
            Descriptor     &descriptor,
            Command        &command,
            TextureManager &textures);
  void update(uint32_t currentFrame);
  void destroy();

  void setProjectionUpdate(bool value) { m_prespectiveUpdate = value; }

  std::span<const DrawCall> drawCalls() const { return m_drawCalls; }
  const std::optional<DrawCall> skyDraw() const { return m_skyDraw; }
};
