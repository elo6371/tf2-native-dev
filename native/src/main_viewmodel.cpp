#include "main_viewmodel.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "main_internal.h"

namespace tf2::native::main_internal {

// The inverse bind maps model space to the bone; transpose its rotation to
// recover the rest transform used by weapon attachments.
bool viewModelBoneRestModelMatrix(const tf2::native::ModelBone& bone,
    std::array<float, 12>& out) {
  if (!bone.poseToBoneValid) return false;
  const auto& m = bone.poseToBone;
  out = {
    m[0], m[4], m[8],
    -(m[0] * m[3] + m[4] * m[7] + m[8] * m[11]),
    m[1], m[5], m[9],
    -(m[1] * m[3] + m[5] * m[7] + m[9] * m[11]),
    m[2], m[6], m[10],
    -(m[2] * m[3] + m[6] * m[7] + m[10] * m[11]),
  };
  for (const float value : out) {
    if (!std::isfinite(value)) return false;
  }
  return true;
}

ViewModelDrawState buildViewModelDrawState(const tf2::native::ViewModelRequest& request,
    bool leftHand, bool attachToBone, bool preferMatchingGrip) {
  tf2::native::ViewModelDrawState state;
  state.fov = request.fov;
  state.leftHand = leftHand;
  state.handTransform = request.handTransform;
  // N18 P2: the placement choice travels with the state. The body pass runs
  // after the state it was built from and reads its own copy, so the command
  // line is asked exactly once, here, and never again at draw time.
  state.weaponAttachBone = attachToBone;
  state.weaponPreferMatchingGrip = preferMatchingGrip;
  state.attachmentValid = request.alignmentIndex >= 0
    && static_cast<std::size_t>(request.alignmentIndex) < request.attachments.size();
  if (state.attachmentValid) {
    const auto& attachment = request.attachments[static_cast<std::size_t>(request.alignmentIndex)];
    state.attachmentName = attachment.name;
    state.attachmentTransform = {
      attachment.axisX[0], attachment.axisY[0], attachment.axisZ[0], attachment.origin[0],
      attachment.axisX[1], attachment.axisY[1], attachment.axisZ[1], attachment.origin[1],
      attachment.axisX[2], attachment.axisY[2], attachment.axisZ[2], attachment.origin[2],
    };
  }
  // N18 P2: the arms' grip frame, in ARMS model space, and the hand frame the
  // upstream `GRIP_DISTANCE` check measures against. The name comes from the
  // same preference table the attachment alignment uses, so the bone and the
  // attachment name the same grip; a model with neither leaves the state
  // invalid and the pass keeps the attachment placement.
  if ((attachToBone || preferMatchingGrip)) {
    const auto hand = leftHand
      ? tf2::native::ViewModelHand::Left : tf2::native::ViewModelHand::Right;
    for (const auto& name : tf2::native::defaultViewModelAlignmentPreferences(hand)) {
      for (const auto& bone : request.bones) {
        if (bone.name != name) continue;
        if (viewModelBoneRestModelMatrix(bone, state.gripBoneWorld)) {
          state.gripBoneValid = true;
          state.gripBoneName = name;
          state.gripBoneInverseBind = bone.poseToBone;
        }
        break;
      }
      if (state.gripBoneValid) break;
    }
    const std::string handBoneName = leftHand ? "bip_hand_L" : "bip_hand_R";
    for (const auto& bone : request.bones) {
      if (bone.name != handBoneName) continue;
      state.gripHandValid = viewModelBoneRestModelMatrix(bone, state.gripHandWorld);
      break;
    }
  }
  return state;
}

std::vector<ViewModelDrawRange> viewModelDrawRangesFor(const tf2::native::ViewModelRequest& request,
    bool flatColor, std::int32_t slotOverride) {
  std::vector<tf2::native::ViewModelDrawRange> ranges;
  if (!request.resources.meshReady || request.mesh.vertices.size() < 3) return ranges;
  for (const auto& source : request.mesh.ranges) {
    tf2::native::ViewModelDrawRange range;
    range.firstVertex = source.firstVertex;
    range.vertexCount = source.vertexCount;
    const std::int32_t slot = slotOverride >= 0
      ? slotOverride : source.materialSlot;
    if (!flatColor && slot >= 0
        && static_cast<std::size_t>(slot) < request.materials.slots.size()) {
      const auto& materialSlot = request.materials.slots[static_cast<std::size_t>(slot)];
      if (materialSlot.pixelsDecoded && !materialSlot.vtfPath.empty()) {
        range.slot = slot;
        range.materialKey = materialSlot.vtfPath;
        range.translucent = materialSlot.translucent;
        range.alphaTest = materialSlot.alphaTest;
      }
    }
    const auto bluSlot = request.skinFamilies.textureSlotFor(1u, source.materialSlot);
    if (!flatColor && slotOverride < 0 && bluSlot >= 0 && bluSlot != slot
        && static_cast<std::size_t>(bluSlot) < request.materials.slots.size()) {
      const auto& materialSlot = request.materials.slots[static_cast<std::size_t>(bluSlot)];
      if (materialSlot.pixelsDecoded && !materialSlot.vtfPath.empty()) {
        range.bluSlot = bluSlot;
        range.bluMaterialKey = materialSlot.vtfPath;
        range.bluTranslucent = materialSlot.translucent;
        range.bluAlphaTest = materialSlot.alphaTest;
      }
    }
    ranges.push_back(std::move(range));
  }
  return ranges;
}

// Keep undecoded requests for recent weapon changes and device recovery.
ViewModelRequest ObservedViewModelCache::request(const AssetRoot& assets,
    const std::string& path, ViewModelHand hand, float fov, bool interactive) {
  if (interactive) {
    for (auto entry = entries_.begin(); entry != entries_.end(); ++entry) {
      if (entry->request.path != path || entry->request.hand != hand || entry->request.fov != fov) continue;
      std::rotate(entry, entry + 1, entries_.end());
      traceFmt("viewmodel: request-cache hit path=%s", path.c_str());
      return entries_.back().request;
    }
  }
  auto loaded = tf2::native::buildViewModelCompanionRequest(assets, path,
    hand, fov);
  if (interactive && loaded.resources.meshReady) {
    std::size_t bytes = loaded.mesh.vertices.size() * sizeof(tf2::native::ModelDrawVertex)
      + loaded.mesh.indices.size() * sizeof(std::uint32_t);
    for (const auto& slot : loaded.materials.slots) bytes += slot.vtfBytesData.size();
    constexpr std::size_t budget = 12u * 1024u * 1024u;
    if (bytes <= budget) {
      while (!entries_.empty()
          && (entries_.size() >= 8 || bytes_ + bytes > budget)) {
        bytes_ -= entries_.front().bytes;
        entries_.erase(entries_.begin());
      }
      entries_.push_back({loaded, bytes});
      bytes_ += bytes;
    }
  }
  return loaded;
}

ViewModelMaterialDecodeSummary uploadViewModelMaterials(Renderer& renderer,
    ViewModelMaterialTable& materials, bool flatColor, bool reuseTextures) {
  // Keep more detail in close-up weapons than the low-memory world model pass.
  const std::uint32_t maxExtent = renderer.settings().preset == QualityPreset::LowMemory ? 512u : 0u;
  std::size_t uploadedBytes = 0;
  unsigned maxUploadedExtent = 0;
  const auto uploader = [&](const std::string& key, std::uint32_t width, std::uint32_t height,
      const std::vector<std::uint8_t>& rgba) {
    if (!renderer.uploadViewModelMaterialTexture(key, rgba, width, height)) return false;
    uploadedBytes += rgba.size();
    maxUploadedExtent = (std::max)(maxUploadedExtent, (std::max)(width, height));
    return true;
  };
  std::size_t reused = 0;
  std::function<bool(const std::string&)> hasTexture;
  if (reuseTextures) {
    hasTexture = [&](const std::string& key) {
      if (!renderer.hasViewModelMaterialTexture(key)) return false;
      ++reused;
      return true;
    };
  }
  const auto summary = decodeViewModelMaterialSlots(materials, flatColor ? -1 : -2,
    uploader, maxExtent, hasTexture);
  if (summary.decoded > 0) {
    traceFmt("viewmodel: material-memory mipTarget=%u decodedBytes=%zu uploadedBytes=%zu maxUploadedExtent=%u reused=%zu",
      maxExtent, summary.decodedBytes, uploadedBytes, maxUploadedExtent, reused);
  }
  return summary;
}

}  // namespace tf2::native::main_internal
