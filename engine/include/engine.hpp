#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace ascii {
struct Vec3 { float x{}, y{}, z{}; Vec3 operator+(Vec3 b) const; Vec3 operator-(Vec3 b) const; Vec3 operator*(float s) const; };
struct Vertex { Vec3 position; Vec3 normal; float r, g, b; float opacity=1.0f; float density=1.0f; };
struct Triangle { Vertex a, b, c; };
struct Settings { int width=120, height=68; float angle=0, light=1.0f, density=1.0f, opacity=1.0f, dissolve=0.0f, time=0.0f; std::string charset=" .:-=+*#%@"; };
class Renderer {
 public:
  std::string renderMesh(Settings settings, const std::vector<Triangle>& mesh) const;
  std::string renderShowcase(Settings settings, float time) const;
  // Each cell is packed as 0x00RRGGBB with the ASCII code in the high byte.
  std::vector<uint32_t> renderShowcaseCells(Settings settings, float time) const;
 private:
  void rasterize(const Triangle&, const Settings&, std::vector<float>&, std::vector<float>&, std::vector<float>&, std::vector<float>&, std::vector<char>&) const;
};
std::vector<Triangle> makeButterfly(float time, float x, float z, float scale);
std::vector<Triangle> makeBetta(float time, float x, float z, float scale);
}
