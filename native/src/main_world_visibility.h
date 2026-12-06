#pragma once

#include <cstddef>
#include <vector>

namespace tf2::native {
struct BspMap;
class Renderer;

namespace main_internal {

void updateWorldVisibility(Renderer& renderer, const BspMap& map,
    bool enabled, float (&eye)[3], int& appliedCluster,
    std::vector<std::size_t>& keptTriangles);

}  // namespace main_internal
}  // namespace tf2::native
