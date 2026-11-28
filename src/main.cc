#include "engine.hh"

int main()
{
  Engine engine;
  engine.input.visibleCursor(false);
  engine.input.lockCursor(true);

  Entity freeCam =
    engine.registery.create().add(Camera{.fov = 70.f}).add(Transform{.location = {0, 3, 14}});

  // ---- scene -----------------------------------------------------------
  // Assumes Mesh{} is a unit cube centred on its origin.
  std::vector<Entity> scene;

  // 'base' is the centre of the box's bottom face, so things sit on what's below.
  auto spawn = [&](glm::vec3 base, glm::vec3 size, float yawDeg = 0.f, bool accent = false) {
    Material mat{};
    if (accent) mat.base = TEXTURE_DIR "o_proto.png";

    scene.push_back(
      engine.registery.create()
        .add(Transform{.location = {base.x, base.y + size.y * 0.5f, base.z},
                       .rotation = glm::angleAxis(glm::radians(yawDeg), glm::vec3(0, 1, 0)),
                       .scale    = size})
        .add(Mesh{})
        .add(Material{mat}));
  };

  // ground (top surface at y = 0)
  spawn({0, -1, 0}, {28, 1, 28});

  // stepped pyramid
  constexpr float tierH = 0.6f;
  for (int t = 0; t < 3; ++t)
  {
    float s = 8.f - 2.5f * t;
    spawn({0, tierH * t, 0}, {s, tierH, s}, 0.f, t % 2 == 1);
  }

  // capsule on top (~0.9 from its centre to its base, taken from your old placement)
  scene.push_back(
    engine.registery.create()
      .add(Transform{.location = {0, tierH * 3 + 0.9f, 0},
                     .rotation = glm::angleAxis(glm::radians(45.f), glm::vec3(0, 1, 0))})
      .add(Mesh{.modelPath = MODEL_DIR "capsule.glb"})
      .add(Material{.base = {TEXTURE_DIR "o_proto.png"}}));

  // ring of pillars with caps
  constexpr int   pillars = 8;
  constexpr float radius  = 10.f;
  for (int k = 0; k < pillars; ++k)
  {
    float a   = 2.f * std::numbers::pi_v<float> * k / pillars;
    float h   = (k % 2 == 0) ? 4.f : 3.f;
    float x   = radius * std::cos(a);
    float z   = radius * std::sin(a);
    float yaw = -glm::degrees(a);

    spawn({x, 0, z}, {1.2f, h, 1.2f}, yaw);
    spawn({x, h, z}, {1.8f, 0.3f, 1.8f}, yaw, true);
  }

  // crates
  spawn({6.0f, 0, 5.0f}, {1.2f, 1.2f, 1.2f}, 20.f, true);
  spawn({6.1f, 1.2f, 5.0f}, {0.9f, 0.9f, 0.9f}, 50.f);
  spawn({-6.0f, 0, 6.0f}, {1.5f, 1.5f, 1.5f}, -15.f, true);
  spawn({-4.3f, 0, 7.2f}, {1.0f, 1.0f, 1.0f}, 35.f);
  spawn({-7.0f, 0, -5.0f}, {1.3f, 1.3f, 1.3f}, 10.f);
  spawn({-7.2f, 1.3f, -5.1f}, {0.8f, 0.8f, 0.8f}, 60.f, true);
  spawn({5.5f, 0, -6.5f}, {1.6f, 0.8f, 1.6f}, -30.f, true);
  // ----------------------------------------------------------------------

  Entity Sky = engine.registery.create().add(Skybox{});

  Entity sun = engine.registery.create().add(Light{}).add(
    Transform{.rotation = glm::angleAxis(glm::radians(30.f), glm::vec3(0, 1, 0))
                          * glm::angleAxis(glm::radians(-50.f), glm::vec3(1, 0, 0))});

  constexpr float moveSpeed   = 8.f;
  constexpr float sensitivity = 0.0025f;
  constexpr float maxPitch    = glm::radians(90.f);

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
