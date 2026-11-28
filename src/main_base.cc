#include "engine.hh"
#include "src/ecs/components/material.hh"
#include "src/ecs/components/mesh.hh"
#include "src/ecs/components/skybox.hh"

int main()
{
  Engine engine;
  engine.input.visibleCursor(false);
  engine.input.lockCursor(true);

  Entity freeCam =
    engine.registery.create().add(Camera{.fov = 90.f}).add(Transform{.location = {0, 0, 7}});

  Entity Model0 =
    engine.registery.create().add(Transform{.scale = {10, 1, 10}}).add(Mesh{}).add(Material{});
  Entity Model1 =
    engine.registery.create()
      .add(Transform{.location = {0, 1.4, 0},
                     .rotation = glm::angleAxis(glm::radians(45.0f), glm::vec3(0.0f, 1.0f, 0.0f)),
                     .scale    = {1, 1, 1}})
      .add(Mesh{.modelPath = MODEL_DIR "capsule.glb"})
      .add(Material{.base = {TEXTURE_DIR "o_proto.png"}});
  Entity Model2 =
    engine.registery.create()
      .add(Transform{.location = {3, 1, 0},
                     .rotation = glm::angleAxis(glm::radians(45.0f), glm::vec3(0.0f, 1.0f, 0.0f)),
                     .scale    = {1, 1, 1}})
      .add(Mesh{})
      .add(Material{.base = {TEXTURE_DIR "o_proto.png"}});

  Entity Sky = engine.registery.create().add(Skybox{});

  Entity sun = engine.registery.create().add(Light{}).add(
    Transform{.rotation = glm::angleAxis(glm::radians(30.f), glm::vec3(0, 1, 0))
                          * glm::angleAxis(glm::radians(-50.f), glm::vec3(1, 0, 0))});

  constexpr float moveSpeed   = 5.f;
  constexpr float sensitivity = 0.0025f;
  constexpr float maxPitch    = glm::radians(89.f);

  float yaw   = 0.f;
  float pitch = 0.f;

  float i = 0;
  while (engine.running())
  {
    if (engine.input.isKeyHeld(Key::ESCAPE))
    {
      engine.close();
    }

    Transform &cam = freeCam.get<Transform>();

    glm::vec2 mouse_dt = engine.input.getMouseDelta();
    yaw -= mouse_dt.x * sensitivity;
    pitch = glm::clamp(pitch + mouse_dt.y * sensitivity, -maxPitch, maxPitch);
    cam.rotation =
      glm::angleAxis(yaw, glm::vec3(0, 1, 0)) * glm::angleAxis(pitch, glm::vec3(1, 0, 0));

    glm::vec3 dir(0.f);
    if (engine.input.isKeyHeld(Key::I)) dir += cam.forward();
    if (engine.input.isKeyHeld(Key::K)) dir -= cam.forward();
    if (engine.input.isKeyHeld(Key::L)) dir += cam.right();
    if (engine.input.isKeyHeld(Key::J)) dir -= cam.right();
    if (engine.input.isKeyHeld(Key::SPACE)) dir += cam.up();
    if (engine.input.isKeyHeld(Key::SLASH)) dir -= cam.up();

    if (glm::dot(dir, dir) > 0.f)
      cam.location += glm::normalize(dir) * moveSpeed * engine.deltaTime;

    engine.render();
    i += engine.deltaTime;
    if (i >= 2)
    {
      std::print("FPS: {}\n", 1.f / engine.deltaTime);
      i = 0;
    }
  }
}
