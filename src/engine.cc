#include "engine.hh"
#include "src/vulkan/msaa.hh"

Engine::Engine()
{
  m_window.init();
  m_context.init(m_window, settings.vSync);
  m_descriptor.init(m_context, settings.framesInFlight);
  m_command.init(m_context, settings.framesInFlight);
  m_textures.init(m_context, m_command);
  m_msaa.init(m_context, m_command, settings.msaaSamples);
  m_shadowMap.init(m_context, m_command);
  m_descriptor.setShadowMap(m_shadowMap.getView(), m_shadowMap.getSampler());
  m_pipeline.init(m_context, m_descriptor, m_textures.getLayout(), m_msaa);
  m_resourceManager.init(registery, m_context, m_descriptor, m_command, m_textures);
  m_depthBuffer.init(m_context, m_command, m_msaa);
  m_render.init(m_context, m_command, m_depthBuffer, m_msaa, m_shadowMap);

  input.init(m_window);
}

bool Engine::running()
{
  return !m_window.shouldClose();
}
void Engine::close()
{
  m_window.setShouldClose(true);
}

void Engine::render()
{
  m_window.pollEvents();
  input.update();
  m_render.draw(m_context, m_window, &m_command, m_pipeline, m_descriptor, m_textures,
                m_resourceManager);
  deltaTime = m_render.deltaTime;
}

Engine::~Engine()
{
  m_context.deviceWait();

  m_depthBuffer.destroy();
  m_resourceManager.destroy();
  m_textures.destroy();
  m_shadowMap.destroy();
  m_msaa.destroy();
  m_render.destroy();
  m_command.destroy();
  m_pipeline.destroy();
  m_descriptor.destroy();
  m_context.destroy();
  m_window.destroy();
}
