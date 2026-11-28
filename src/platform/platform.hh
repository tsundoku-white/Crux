#pragma once

#include "src/core/pch.hh"
#include <cstdint>

class Platform
{
private:
  GLFWwindow *m_window = nullptr;
  uint32_t    m_width  = 900;
  uint32_t    m_height = 900;
  std::string m_title  = "Crux";

  static void framebuffer_size_callback(GLFWwindow *window, int width, int height);

public:
  // -- functions ----------
  void init();
  void destroy();
  bool shouldClose();
  void setShouldClose(bool value);
  void pollEvents();

  // -- public exposed varables ----------
  bool frameResized = false;

  // -- getters ----------
  GLFWwindow *getWindow() const { return m_window; }
};
