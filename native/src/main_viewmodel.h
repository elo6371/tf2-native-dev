#pragma once

#include <array>
#include <cstddef>
#include <string>
#include <vector>

#include "native_renderer.h"
#include "viewmodel.h"

namespace tf2::native::main_internal {

bool viewModelBoneRestModelMatrix(const ModelBone& bone, std::array<float, 12>& out);

ViewModelDrawState buildViewModelDrawState(const ViewModelRequest& request, bool leftHand,
    bool attachToBone, bool preferMatchingGrip);

std::vector<ViewModelDrawRange> viewModelDrawRangesFor(const ViewModelRequest& request,
    bool flatColor, std::int32_t slotOverride);

class ObservedViewModelCache {
 public:
  ViewModelRequest request(const AssetRoot& assets, const std::string& path,
      ViewModelHand hand, float fov, bool interactive);

 private:
  struct Entry {
    ViewModelRequest request;
    std::size_t bytes = 0;
  };

  std::vector<Entry> entries_;
  std::size_t bytes_ = 0;
};

ViewModelMaterialDecodeSummary uploadViewModelMaterials(Renderer& renderer,
    ViewModelMaterialTable& materials, bool flatColor, bool reuseTextures);

}  // namespace tf2::native::main_internal
