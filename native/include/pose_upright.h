#pragma once

// ============================================================================
// POSE UPRIGHT -- a pure reading of "is the drawn body standing", taken from the
// bone matrices the product actually skins with.
//
// WHY THIS EXISTS
//   PLAYER-ANIMATION-PIXELS=PASS proved the pose reached the screen; it did not
//   prove the pose was right (the 64161 frame passed while the body stood on its
//   head). The gate needs a number that a wrong pose cannot satisfy. This header
//   computes it from (binding, boneModelMatrices) only -- no device, no entity,
//   no draw -- so the product trace and any probe reach the same reading.
//
// BONES ARE FOUND BY NAME, NEVER BY INDEX
//   The existing `anim: posebones` line reads indices 6/5/13/19/20 and
//   `anim: posecheck pelvis=` reads index 0. Those are not the same bones across
//   the nine classes. Here every key bone is resolved through the animation
//   skeleton's names and binding.animToModel, and a bone that does not resolve
//   is reported by name instead of read from a neighbour.
//
// THE READING
//   up          measured from the BIND (head minus the feet midpoint, bind
//               positions = inverse(poseToBone) origins), not assumed to be +Z.
//   ordered     head > pelvis > lowest foot along `up`, in the animated pose.
//   upDot       dot(normalize(head - pelvis), up). Upright ~1, lying ~0,
//               inverted ~-1.
//   heightRatio (head - lowest foot along up) / bind height.
//   legDevDeg   largest angle between a thigh/shin segment and its bind
//               direction, both expressed in the pelvis frame -- so a whole-body
//               yaw is not motion, and a body frozen in its bind pose reads ~0.
//   nonFinite   bone matrices carrying NaN/Inf.
// Thresholds are the gate's business (pose-invariant-check.sh), not this file's.
// ============================================================================

#include "animation_binding.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstddef>
#include <string>
#include <vector>

namespace tf2::native {

struct PoseUprightReading {
  bool found = false;          // head, pelvis, a foot and the bind height resolved
  std::string missing = "-";   // first key bone that did not resolve
  bool ordered = false;
  float upDot = 0.0f;
  float heightRatio = 0.0f;
  bool legsFound = false;
  float legDevDeg = 0.0f;
  std::size_t nonFinite = 0;
  std::array<float, 3> up{};
  float bindHeight = 0.0f;
};

namespace pose_upright_detail {

using V3 = std::array<double, 3>;

inline bool sameName(const std::string& a, const char* b) {
  std::size_t i = 0;
  for (; i < a.size() && b[i] != '\0'; ++i) {
    if (std::tolower(static_cast<unsigned char>(a[i])) != std::tolower(static_cast<unsigned char>(b[i]))) return false;
  }
  return i == a.size() && b[i] == '\0';
}

// Render-skeleton index of an animated bone, by name; -1 when absent.
inline int renderBone(const AnimationBinding& binding, const char* name) {
  for (std::size_t a = 0; a < binding.anims.bones.size(); ++a) {
    if (!sameName(binding.anims.bones[a].name, name)) continue;
    if (a >= binding.animToModel.size()) return -1;
    return binding.animToModel[a];
  }
  return -1;
}

inline V3 sub(const V3& a, const V3& b) { return {{a[0] - b[0], a[1] - b[1], a[2] - b[2]}}; }
inline double dot(const V3& a, const V3& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
inline double len(const V3& a) { return std::sqrt(dot(a, a)); }
inline V3 scale(const V3& a, double s) { return {{a[0] * s, a[1] * s, a[2] * s}}; }

// Animated model-space origin of a bone (row-major 3x4, translation in 3/7/11).
inline V3 animatedPos(const std::array<float, 12>& m) {
  return {{static_cast<double>(m[3]), static_cast<double>(m[7]), static_cast<double>(m[11])}};
}
// poseToBone maps model -> bone: v_b = R v_m + t, so the bone origin in model
// space is -R^T t.
inline V3 bindPos(const std::array<float, 12>& p2b) {
  V3 out{};
  for (int c = 0; c < 3; ++c) {
    out[static_cast<std::size_t>(c)] = -(static_cast<double>(p2b[0 * 4 + c]) * p2b[3]
      + static_cast<double>(p2b[1 * 4 + c]) * p2b[7]
      + static_cast<double>(p2b[2 * 4 + c]) * p2b[11]);
  }
  return out;
}
// A model-space vector expressed in the animated bone's frame: R_a^T v.
inline V3 intoAnimatedFrame(const std::array<float, 12>& m, const V3& v) {
  V3 out{};
  for (int c = 0; c < 3; ++c) {
    out[static_cast<std::size_t>(c)] = static_cast<double>(m[0 * 4 + c]) * v[0]
      + static_cast<double>(m[1 * 4 + c]) * v[1] + static_cast<double>(m[2 * 4 + c]) * v[2];
  }
  return out;
}
// The same vector expressed in the BIND bone frame: bone->model is R^T, so its
// inverse is R itself.
inline V3 intoBindFrame(const std::array<float, 12>& p2b, const V3& v) {
  V3 out{};
  for (int r = 0; r < 3; ++r) {
    out[static_cast<std::size_t>(r)] = static_cast<double>(p2b[r * 4 + 0]) * v[0]
      + static_cast<double>(p2b[r * 4 + 1]) * v[1] + static_cast<double>(p2b[r * 4 + 2]) * v[2];
  }
  return out;
}
inline double angleDeg(const V3& a, const V3& b) {
  const double la = len(a), lb = len(b);
  if (!(la > 1e-9) || !(lb > 1e-9)) return 0.0;
  double c = dot(a, b) / (la * lb);
  if (c > 1.0) c = 1.0;
  if (c < -1.0) c = -1.0;
  return std::acos(c) * 57.29577951308232;
}

} // namespace pose_upright_detail

inline PoseUprightReading measurePoseUpright(const AnimationBinding& binding,
    const std::vector<std::array<float, 12>>& boneModel) {
  using namespace pose_upright_detail;
  PoseUprightReading r;
  for (const auto& m : boneModel) {
    for (const float v : m) {
      if (!std::isfinite(v)) { ++r.nonFinite; break; }
    }
  }
  const std::size_t n = boneModel.size();
  const auto usable = [&](int i) {
    return i >= 0 && static_cast<std::size_t>(i) < n
      && static_cast<std::size_t>(i) < binding.poseToBone.size()
      && static_cast<std::size_t>(i) < binding.poseToBoneValid.size()
      && binding.poseToBoneValid[static_cast<std::size_t>(i)] != 0;
  };
  const auto need = [&](const char* name) {
    const int i = renderBone(binding, name);
    if (!usable(i) && r.missing == "-") r.missing = name;
    return usable(i) ? i : -1;
  };
  const int head = need("bip_head");
  const int pelvis = need("bip_pelvis");
  const int footL = renderBone(binding, "bip_foot_L");
  const int footR = renderBone(binding, "bip_foot_R");
  const bool haveL = usable(footL), haveR = usable(footR);
  if (!haveL && !haveR && r.missing == "-") r.missing = "bip_foot_L/R";
  if (head < 0 || pelvis < 0 || (!haveL && !haveR) || r.nonFinite != 0) return r;

  const auto bp = [&](int i) { return bindPos(binding.poseToBone[static_cast<std::size_t>(i)]); };
  const auto ap = [&](int i) { return animatedPos(boneModel[static_cast<std::size_t>(i)]); };

  V3 bindFeet{};
  if (haveL && haveR) {
    const V3 l = bp(footL), rr = bp(footR);
    bindFeet = {{(l[0] + rr[0]) * 0.5, (l[1] + rr[1]) * 0.5, (l[2] + rr[2]) * 0.5}};
  }
  else {
    bindFeet = bp(haveL ? footL : footR);
  }
  const V3 bindSpan = sub(bp(head), bindFeet);
  const double bindHeight = len(bindSpan);
  if (!(bindHeight > 1.0)) { r.missing = "bind-height"; return r; }
  const V3 up = scale(bindSpan, 1.0 / bindHeight);

  double footH = 0.0;
  if (haveL && haveR) footH = (std::min)(dot(ap(footL), up), dot(ap(footR), up));
  else footH = dot(ap(haveL ? footL : footR), up);
  const double headH = dot(ap(head), up);
  const double pelvisH = dot(ap(pelvis), up);
  const V3 torso = sub(ap(head), ap(pelvis));
  const double torsoLen = len(torso);

  r.found = true;
  r.ordered = headH > pelvisH && pelvisH > footH;
  r.upDot = torsoLen > 1e-9 ? static_cast<float>(dot(torso, up) / torsoLen) : 0.0f;
  r.heightRatio = static_cast<float>((headH - footH) / bindHeight);
  r.up = {{static_cast<float>(up[0]), static_cast<float>(up[1]), static_cast<float>(up[2])}};
  r.bindHeight = static_cast<float>(bindHeight);

  const char* const chain[2][3] = {{"bip_hip_L", "bip_knee_L", "bip_foot_L"},
                                   {"bip_hip_R", "bip_knee_R", "bip_foot_R"}};
  const auto& pelvisAnim = boneModel[static_cast<std::size_t>(pelvis)];
  const auto& pelvisBind = binding.poseToBone[static_cast<std::size_t>(pelvis)];
  double worst = 0.0;
  std::size_t segments = 0;
  for (const auto& side : chain) {
    const int idx[3] = {renderBone(binding, side[0]), renderBone(binding, side[1]), renderBone(binding, side[2])};
    for (int s = 0; s < 2; ++s) {
      if (!usable(idx[s]) || !usable(idx[s + 1])) continue;
      const V3 va = intoAnimatedFrame(pelvisAnim, sub(ap(idx[s + 1]), ap(idx[s])));
      const V3 vb = intoBindFrame(pelvisBind, sub(bp(idx[s + 1]), bp(idx[s])));
      const double a = angleDeg(va, vb);
      if (a > worst) worst = a;
      ++segments;
    }
  }
  r.legsFound = segments == 4;
  r.legDevDeg = static_cast<float>(worst);
  return r;
}

} // namespace tf2::native
