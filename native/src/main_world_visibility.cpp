#include "main_world_visibility.h"

#include "bsp_map.h"
#include "native_renderer.h"
#include "world_material.h"

namespace tf2::native::main_internal {

void updateWorldVisibility(Renderer& renderer, const BspMap& map,
    bool enabled, float (&eye)[3], int& appliedCluster,
    std::vector<std::size_t>& keptTriangles) {
  renderer.setWorldVisClipEnabled(enabled);
  if (!enabled) return;

  float x = eye[0], y = eye[1], z = eye[2];
  if (renderer.cameraEyeMapWorld(x, y, z)) {
    eye[0] = x;
    eye[1] = y;
    eye[2] = z;
  }
  const int cluster = BspParser::clusterAt(map, x, y, z);
  if (cluster == appliedCluster) return;

  WorldVisClipRequest request;
  request.enabled = true;
  request.cameraCluster = cluster;
  // A valid PVS leaf can still erase the buildings during camera handover.
  // Snakewater cluster 1677 retains 32 of 34,517 clustered triangles.
  request.minimumKeptRatio = 0.05f;
  const auto reading = clipWorldTrianglesByVis(map, map.triangles, request, nullptr, &keptTriangles);
  if (renderer.setWorldVisDrawList(reading, keptTriangles)) appliedCluster = cluster;
}

}  // namespace tf2::native::main_internal
