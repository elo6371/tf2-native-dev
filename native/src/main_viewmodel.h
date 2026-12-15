#pragma once

#include <array>
#include <cstddef>
#include <future>
#include <optional>
#include <string>
#include <vector>

#include "native_renderer.h"
#include "viewmodel.h"

namespace tf2::native::main_internal {

bool viewModelBoneRestModelMatrix(const ModelBone& bone, std::array<float, 12>& out);

ViewModelDrawState buildViewModelDrawState(const ViewModelRequest& request, bool leftHand,
    bool attachToBone, bool preferMatchingGrip);

std::vector<ViewModelDrawRange> viewModelDrawRangesFor(const ViewModelRequest& request,
    bool flatColor, std::int32_t slotOverride, std::uint32_t body = 0);

// T6.2: resolve the first-person skin family for a draw. `vmEntity` carries the
// CTFViewModel's own m_nSkin, `weaponEntity` the mounted weapon's (either may be
// null), and `ownerTeam` is the observed player's team (3 = BLU). A non-zero
// in-range m_nSkin on either entity wins; otherwise the team picks the family
// (BLU = 1, everyone else = 0); the answer is then clamped to the family count
// the model actually declares, so a single-family generic model never asks for
// a family it does not have. Called once per frame at the draw state and read
// by every pass that draws a viewmodel (arms, weapon body, offhand).
std::uint32_t resolveViewModelSkin(const EntityState* vmEntity,
    const EntityState* weaponEntity, std::uint32_t ownerTeam,
    std::uint32_t skinFamilyCount);

// The resolved skin and whether it came from a recorded m_nSkin rather than the
// team rule, for the trace line that reports the draw.
struct ViewModelSkinResolution {
  std::uint32_t skinFamily = 0;
  bool explicitSkin = false;
};
ViewModelSkinResolution resolveViewModelSkinDetailed(const EntityState* vmEntity,
    const EntityState* weaponEntity, std::uint32_t ownerTeam,
    std::uint32_t skinFamilyCount);

class ObservedViewModelCache {
 public:
  enum class Slot : std::size_t { Arms, Weapon };

  std::optional<ViewModelRequest> request(Slot slot, const AssetRoot& assets,
      const std::string& path, ViewModelHand hand, float fov,
      bool interactive);
  bool collectReady();
  void prewarm(const AssetRoot& assets, const DemoNetworkSummary& summary,
      const std::vector<EntityState>& states, std::int32_t tick,
      ViewModelHand hand, float fov, bool withWeapon);

 private:
  struct Pending {
    std::string path;
    ViewModelHand hand = ViewModelHand::Right;
    float fov = 0.0f;
    std::future<ViewModelRequest> work;
    std::optional<ViewModelRequest> ready;
  };

  struct Entry {
    ViewModelRequest request;
    std::size_t bytes = 0;
  };

  bool start(Pending& job, const AssetRoot& assets,
      const std::string& path, ViewModelHand hand, float fov);
  void remember(const ViewModelRequest& request);

  std::array<Pending, 2> pending_;
  Pending prewarm_;
  std::vector<std::string> prewarmPaths_;
  std::size_t nextPrewarm_ = 0;
  std::int32_t lastPrewarmTick_ = -1;
  std::vector<Entry> entries_;
  std::size_t bytes_ = 0;
};

ViewModelMaterialDecodeSummary uploadViewModelMaterials(Renderer& renderer,
    ViewModelMaterialTable& materials, bool flatColor, bool reuseTextures);

}  // namespace tf2::native::main_internal
