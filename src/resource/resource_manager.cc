#include "resource_manager.hh"
#include "src/ecs/components/material.hh"
#include "src/ecs/components/skybox.hh"
#include "src/vulkan/buffer.hh"
#include "src/vulkan/context.hh"
#include "src/vulkan/descriptor.hh"
#include "src/resource/texture_manager.hh"
#include <cgltf.h>
#include <stb_image.h>

void ResourceManager::updateCamera()
{
  auto &cameras    = m_registry->pool<Camera>();
  auto &transforms = m_registry->pool<Transform>();

  for (EntityID id : cameras.entities())
  {
    const Camera    *camera    = cameras.get(id);
    const Transform *transform = transforms.get(id);

    if (!camera || !transform) continue;

    if (m_prespectiveUpdate)
    {
      m_aspectRatio = static_cast<float>(m_context->getExtent2D().width)
                      / static_cast<float>(m_context->getExtent2D().height);
      m_ubo.projectionMatrix =
        glm::perspective(glm::radians(camera->fov), m_aspectRatio, camera->near, camera->far);
      m_ubo.projectionMatrix[1][1] *= -1.f;
      m_ubo.cameraPos = glm::vec4(transform->location, 1.f);
      m_ubo.debugView = 0;
    }
    m_ubo.viewMatrix =
      glm::lookAt(transform->location, transform->location + transform->forward(), transform->up());
    m_descriptor->uploadToGPU(m_currentFrame, &m_ubo, sizeof(UBO), 0);
    break;
  }
}

void ResourceManager::updateTransform()
{
  auto &transforms = m_registry->pool<Transform>();
  for (Transform &t : transforms.data())
    t.rotation = glm::normalize(t.rotation);
}

bool ResourceManager::uploadMesh(Mesh &mesh)
{
  if (mesh.modelPath.empty() || mesh.indexBuffer.valid())
    return false; // nothing to load, or already uploaded

  if (!loadMeshData(mesh.vertexData, mesh.indexData, mesh.modelPath) || mesh.vertexData.empty()
      || mesh.indexData.empty())
  {
    std::print("Failed to load Mesh: {}\n", mesh.modelPath);
    mesh.modelPath.clear(); // don't retry every frame
    return false;
  }

  mesh.indexCount = static_cast<uint32_t>(mesh.indexData.size());
  mesh.vertexBuffer.createStatic(m_context, m_command, BufferKind::Vertex, mesh.vertexData.data(),
                                 std::span{mesh.vertexData}.size_bytes());
  mesh.indexBuffer.createStatic(m_context, m_command, BufferKind::Index, mesh.indexData.data(),
                                std::span{mesh.indexData}.size_bytes());
  return true;
}

void ResourceManager::updateLight()
{
  auto &lights     = m_registry->pool<Light>();
  auto &transforms = m_registry->pool<Transform>();

  m_ubo.lightViewProj = glm::mat4(1.f);
  m_ubo.lightDir      = glm::vec4(0.f, -1.f, 0.f, 0.f);
  m_ubo.lightColor    = glm::vec4(1.f);

  for (EntityID id : lights.entities())
  {
    const Light     *light = lights.get(id);
    const Transform *t     = transforms.get(id);
    if (!light || !t) continue;

    const glm::vec3 travelDir = glm::normalize(t->forward());

    const glm::vec3 eye  = t->location - travelDir * light->shadowDistance;
    const glm::vec3 up   = std::abs(travelDir.y) > 0.99f ? glm::vec3(0, 0, 1) : glm::vec3(0, 1, 0);
    const glm::mat4 view = glm::lookAt(eye, light->shadowCenter, up);

    const float h    = light->shadowExtent;
    glm::mat4   proj = glm::orthoRH_ZO(-h, h, -h, h, 0.1f, light->shadowDistance * 2.f);
    proj[1][1] *= -1.f;

    m_ubo.lightViewProj = proj * view;
    m_ubo.lightDir      = glm::vec4(travelDir, 0.f);
    m_ubo.lightColor    = glm::vec4(light->color * light->intensity, 1.f);
    break;
  }
}
void ResourceManager::createModels()
{
  auto &meshs = m_registry->pool<Mesh>();
  for (EntityID id : meshs.entities())
  {
    Mesh *mesh = meshs.get(id);
    uploadMesh(*mesh);
  }
}

void ResourceManager::cacheSkybox()
{
  auto &skyboxes = m_registry->pool<Skybox>();
  for (EntityID id : skyboxes.entities())
  {
    Skybox *sky = skyboxes.get(id);
    if (!sky || sky->mesh.indexBuffer.valid()) continue; // already uploaded

    uploadMesh(sky->mesh);
    sky->textureIndex = m_textures->loadHDR(*m_context, *m_command, sky->texturePath);
  }
}

void ResourceManager::createMaterials()
{
  auto &materials = m_registry->pool<Material>();
  for (EntityID id : materials.entities())
  {
    Material *material  = materials.get(id);
    material->baseIndex = m_textures->load(*m_context, *m_command, material->base);
    material->normalIndex =
      m_textures->load(*m_context, *m_command, material->normal, TextureKind::Normal);
    material->roughnessIndex =
      m_textures->load(*m_context, *m_command, material->roughness, TextureKind::Data);
  }
}

void ResourceManager::buildDrawCalls()
{
  m_drawCalls.clear();
  m_objects.clear();
  m_skyDraw.reset();
  auto &meshes     = m_registry->pool<Mesh>();
  auto &transforms = m_registry->pool<Transform>();

  for (EntityID id : meshes.entities())
  {
    const Mesh      *mesh      = meshes.get(id);
    const Transform *transform = transforms.get(id);
    ObjectData       obj{};
    if (!mesh || !transform || !mesh->indexBuffer.valid()) continue;
    if (m_objects.size() >= MAX_OBJECTS) break;
    auto &materials = m_registry->pool<Material>();
    if (const Material *mat = materials.get(id))
    {
      obj.textureIndex   = mat->baseIndex;
      obj.normalIndex    = mat->normalIndex;
      obj.roughnessIndex = mat->roughnessIndex;
      obj.baseColor      = glm::vec4(mat->baseColor / 255.f, 1.f);
    }

    obj.model = glm::translate(glm::mat4(1.f), transform->location)
                * glm::mat4_cast(transform->rotation)
                * glm::scale(glm::mat4(1.f), transform->scale);

    DrawCall d;
    d.vertexBuffer  = mesh->vertexBuffer.handle();
    d.indexBuffer   = mesh->indexBuffer.handle();
    d.indexCount    = mesh->indexCount;
    d.instanceCount = 1;
    d.firstInstance = static_cast<uint32_t>(m_objects.size());

    m_objects.push_back(obj);
    m_drawCalls.push_back(d);
  }

  // sky: one extra object in the SSBO so the shader can read its textureIndex
  auto &skyboxes = m_registry->pool<Skybox>();
  for (EntityID id : skyboxes.entities())
  {
    const Skybox *sky = skyboxes.get(id);
    if (!sky || !sky->mesh.indexBuffer.valid() || m_objects.size() >= MAX_OBJECTS) continue;

    ObjectData obj{};
    obj.model        = glm::mat4(1.f); // unused by the sky shader
    obj.textureIndex = sky->textureIndex;

    DrawCall d;
    d.vertexBuffer  = sky->mesh.vertexBuffer.handle();
    d.indexBuffer   = sky->mesh.indexBuffer.handle();
    d.indexCount    = sky->mesh.indexCount;
    d.firstInstance = static_cast<uint32_t>(m_objects.size());

    m_objects.push_back(obj);
    m_skyDraw = d;
    break;
  }

  // one upload for everything: meshes + sky
  if (!m_objects.empty())
    m_descriptor->uploadObjects(m_currentFrame, m_objects.data(),
                                static_cast<uint32_t>(m_objects.size() * sizeof(ObjectData)));
}

void ResourceManager::init(Registry       &registry,
                           Context        &context,
                           Descriptor     &descriptor,
                           Command        &command,
                           TextureManager &textures)
{
  m_textures   = &textures;
  m_registry   = &registry;
  m_context    = &context;
  m_descriptor = &descriptor;
  m_command    = &command;
  m_entities   = registry.getEntityView();

  createModels();
  createMaterials();
  cacheSkybox();
}

void ResourceManager::update(uint32_t currentFrame)
{
  m_currentFrame = currentFrame;
  createModels();
  createMaterials();
  cacheSkybox();
  updateTransform();
  buildDrawCalls();
  updateLight();
  updateCamera();

  if (m_prespectiveUpdate) m_prespectiveUpdate = false;
}

void ResourceManager::destroy()
{
  if (m_registry)
  {
    auto &meshes = m_registry->pool<Mesh>();
    for (EntityID id : meshes.entities())
    {
      if (Mesh *mesh = meshes.get(id))
      {
        mesh->vertexBuffer.destroy();
        mesh->indexBuffer.destroy();
      }
    }
  }

  auto &skyboxes = m_registry->pool<Skybox>();
  for (EntityID id : skyboxes.entities())
    if (Skybox *s = skyboxes.get(id))
    {
      s->mesh.vertexBuffer.destroy();
      s->mesh.indexBuffer.destroy();
    }

  m_entities.clear();
  m_drawCalls.clear();
}

bool ResourceManager::loadMeshData(std::vector<Vertex>   &vertices,
                                   std::vector<uint32_t> &indices,
                                   const std::string     &path)
{
  cgltf_options options = {};
  cgltf_data   *data    = nullptr;

  if (cgltf_parse_file(&options, path.c_str(), &data) != cgltf_result_success) return false;

  if (cgltf_load_buffers(&options, data, path.c_str()) != cgltf_result_success
      || cgltf_validate(data) != cgltf_result_success)
  {
    cgltf_free(data);
    return false;
  }

  for (size_t m = 0; m < data->meshes_count; ++m)
  {
    const cgltf_mesh &mesh = data->meshes[m];

    for (size_t p = 0; p < mesh.primitives_count; ++p)
    {
      const cgltf_primitive &prim = mesh.primitives[p];
      if (prim.type != cgltf_primitive_type_triangles) continue;

      // Position accessor decides the vertex count
      const cgltf_accessor *posAcc = nullptr;
      for (size_t a = 0; a < prim.attributes_count; ++a)
        if (prim.attributes[a].type == cgltf_attribute_type_position)
          posAcc = prim.attributes[a].data;
      if (!posAcc) continue;

      const uint32_t baseVertex = static_cast<uint32_t>(vertices.size());
      vertices.resize(baseVertex + posAcc->count);

      for (size_t i = 0; i < posAcc->count; ++i)
        vertices[baseVertex + i].color = glm::vec3{1, 1, 1};

      for (size_t a = 0; a < prim.attributes_count; ++a)
      {
        const cgltf_attribute &attr = prim.attributes[a];
        const cgltf_accessor  *acc  = attr.data;

        for (size_t i = 0; i < acc->count; ++i)
        {
          Vertex &v    = vertices[baseVertex + i];
          float   f[4] = {0, 0, 0, 1};
          if (!cgltf_accessor_read_float(acc, i, f, 4)) continue;

          switch (attr.type)
          {
            case cgltf_attribute_type_position:
              v.pos = {f[0], f[1], f[2]};
              break;
            case cgltf_attribute_type_normal:
              v.normal = {f[0], f[1], f[2]};
              break;
            case cgltf_attribute_type_texcoord:
              if (attr.index == 0) v.uv = {f[0], f[1]};
              break;
            case cgltf_attribute_type_color:
              if (attr.index == 0) v.color = glm::vec3{1, 1, 1} * glm::vec3(f[0], f[1], f[2]);
              break;
            default:
              break;
          }
        }
      }

      if (prim.indices)
      {
        for (size_t i = 0; i < prim.indices->count; ++i)
          indices.push_back(baseVertex
                            + static_cast<uint32_t>(cgltf_accessor_read_index(prim.indices, i)));
      }
      else // non-indexed primitive
      {
        for (size_t i = 0; i < posAcc->count; ++i)
          indices.push_back(baseVertex + static_cast<uint32_t>(i));
      }
    }
  }

  cgltf_free(data);
  return true;
}
