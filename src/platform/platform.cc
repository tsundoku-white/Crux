#include "platform.hh"
#include "GLFW/glfw3.h"

void Platform::framebuffer_size_callback(GLFWwindow *window, int width, int height)
{
  Platform *win = static_cast<Platform *>(glfwGetWindowUserPointer(window));
  if (win)
  {
    win->m_width      = width;
    win->m_height     = height;
    win->frameResized = true;
  }
}

void Platform::init()
{
  glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_X11);
  // init glfw.
  if (!glfwInit())
  {
    throw std::runtime_error("failed to init glfw\n");
  }

  // glfw dont load opengl.
  glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);

  // creating a window.
  m_window = glfwCreateWindow(m_width, m_height, m_title.c_str(), nullptr, nullptr);

  // check if window is create.
  if (!m_window)
  {
    throw std::runtime_error("failed to create window context");
  }

  // add class in glfw frame callback.
  glfwSetWindowUserPointer(m_window, this);
  glfwSetFramebufferSizeCallback(m_window, framebuffer_size_callback);

  std::print("pass: platform\n");
}

void Platform::destroy()
{
  // check if m_window is valid before destroying it.
  if (m_window) glfwDestroyWindow(m_window);
  // clear resources
  glfwTerminate();
}

// glfw pass throught functions
bool Platform::shouldClose()
{
  return glfwWindowShouldClose(m_window);
}
void Platform::setShouldClose(bool value)
{
  glfwSetWindowShouldClose(m_window, value);
}
void Platform::pollEvents()
{
  glfwPollEvents();
}
