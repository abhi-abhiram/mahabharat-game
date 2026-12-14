#include "state.h"

#include <cmath>

#include <glm/trigonometric.hpp>
#include <imgui.h>

State start(glm::vec3 sun) {
  const Settings set{.sun_yaw = glm::degrees(std::atan2(sun.x, sun.z)), .sun_pitch = glm::degrees(std::asin(sun.y))};
  return {.cam = {.pos = {0, 4, 22}, .yaw = 0, .pitch = -6}, .set = set};
}

State step(State s, const Input& in, float dt) {
  s.cam = fly(s.cam, in, s.set.speed, dt);
  if (in.toggle_ui) s.set.ui = !s.set.ui;
  return s;
}

glm::vec3 sun(const Settings& s) {
  const float yaw = glm::radians(s.sun_yaw), pitch = glm::radians(s.sun_pitch);
  return {std::cos(pitch) * std::sin(yaw), std::sin(pitch), std::cos(pitch) * std::cos(yaw)};
}

Settings panel(Settings s, const Camera& cam) {
  ImGui::SetNextWindowPos({12, 12}, ImGuiCond_FirstUseEver);
  ImGui::Begin("Debug", nullptr, ImGuiWindowFlags_AlwaysAutoResize);
  const float fps = ImGui::GetIO().Framerate;
  ImGui::Text("%.0f fps  %.2f ms", fps, 1000.0f / fps);
  ImGui::Text("pos %.1f %.1f %.1f", cam.pos.x, cam.pos.y, cam.pos.z);
  ImGui::SliderFloat("speed", &s.speed, 1.0f, 100.0f);
  ImGui::SeparatorText("Light");
  ImGui::SliderFloat("exposure", &s.exposure, -6.0f, 6.0f, "%.1f EV");
  ImGui::SliderFloat("sun yaw", &s.sun_yaw, -180.0f, 180.0f);
  ImGui::SliderFloat("sun pitch", &s.sun_pitch, 2.0f, 89.0f);
  ImGui::SliderFloat("sun power", &s.sun_power, 0.0f, 4.0f);
  ImGui::SliderFloat("sky power", &s.sky_power, 0.0f, 4.0f);
  ImGui::Checkbox("show shadow cascades", &s.cascades);
  ImGui::Separator();
  ImGui::TextDisabled("Right mouse: look   WASD: move   Q/E: down/up");
  ImGui::TextDisabled("Shift: fast   F1: hide panel   F12: screenshot");
  ImGui::End();
  return s;
}
