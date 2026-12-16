#pragma once

// ============================================================================
// Pure 3P weapon pose-family & action/reload sequence resolver.
// Extracted from main.cpp (architecture modularization) so all 9 classes'
// weapon-to-pose-family mappings, melee predicates, and MDL action/reload
// sequence tables live in one self-contained, testable header.
// ============================================================================

#include "animation_sequence_match.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <string>
#include <string_view>

namespace tf2::native {

inline bool isMeleeWeaponClassName(std::string_view wc) {
  static constexpr std::string_view kMeleeClasses[] = {
    "CTFBat", "CTFBat_Fish", "CTFBat_Giftwrap", "CTFBat_Wood", "CTFBonesaw",
    "CTFBottle", "CTFBreakableMelee", "CTFBreakableSign", "CTFClub",
    "CTFFireAxe", "CTFFists", "CTFKatana", "CTFKnife", "CTFMechanicalArm",
    "CTFRobotArm", "CTFShovel", "CTFSlap", "CTFStickBomb", "CTFSword",
    "CTFWeaponBaseMelee", "CTFWrench"
  };
  return std::find(std::begin(kMeleeClasses), std::end(kMeleeClasses), wc)
      != std::end(kMeleeClasses);
}

inline std::string resolveWeaponPoseFamily(std::string_view modelPath,
                                           std::string_view weaponClassName,
                                           std::string_view schemaAnimationSlot) {
  std::string family(schemaAnimationSlot);
  if (weaponClassName == "CWeaponMedigun") return "secondary";
  if (weaponClassName == "CTFBat") return "melee";
  if (modelPath == "models/player/demo.mdl") {
    if (weaponClassName == "CTFGrenadeLauncher" || weaponClassName == "CTFCannon") {
      return "secondary";
    }
    if (weaponClassName == "CTFPipebombLauncher") {
      return "primary";
    }
  }
  if (modelPath == "models/player/sniper.mdl") {
    if (weaponClassName == "CTFCompoundBow") return "item2";
    if (weaponClassName == "CTFJar") return "item1";
  }
  if (modelPath == "models/player/spy.mdl" && weaponClassName == "CTFWeaponSapper") {
    return "sapper";
  }
  if (!family.empty() || weaponClassName.empty()) return family;

  const auto startsWith = [](std::string_view s, std::string_view prefix) {
    return s.size() >= prefix.size() && s.substr(0, prefix.size()) == prefix;
  };
  if (startsWith(weaponClassName, "CTFRocketLauncher") || weaponClassName == "CTFParticleCannon"
      || weaponClassName == "CTFScatterGun" || weaponClassName == "CTFSodaPopper"
      || weaponClassName == "CTFPEPBrawlerBlaster"
      || startsWith(weaponClassName, "CTFSniperRifle") || weaponClassName == "CTFMinigun"
      || weaponClassName == "CTFFlameThrower" || weaponClassName == "CTFSyringeGun"
      || weaponClassName == "CTFCrossbow" || weaponClassName == "CTFShotgun_Primary"
      || weaponClassName == "CTFShotgunBuildingRescue" || weaponClassName == "CTFDRGPomson"
      || weaponClassName == "CTFSentryRevenge") {
    return "primary";
  }
  if (startsWith(weaponClassName, "CTFShotgun") || startsWith(weaponClassName, "CTFPistol")
      || weaponClassName == "CTFSMG" || weaponClassName == "CTFChargedSMG"
      || weaponClassName == "CTFRevolver" || weaponClassName == "CTFRaygun"
      || weaponClassName == "CTFLaserPointer") {
    return (modelPath == "models/player/engineer.mdl"
        && startsWith(weaponClassName, "CTFShotgun")) ? "primary" : "secondary";
  }
  if (startsWith(weaponClassName, "CTFFlareGun") || weaponClassName == "CTFSword"
      || weaponClassName == "CTFKatana" || weaponClassName == "CTFJarMilk"
      || weaponClassName == "CTFLunchBox_Drink" || weaponClassName == "CTFBuffItem"
      || weaponClassName == "CTFJar") {
    return "item1";
  }
  if (weaponClassName == "CTFCompoundBow" || weaponClassName == "CTFCleaver"
      || weaponClassName == "CTFRobotArm") {
    return "item2";
  }
  if (startsWith(weaponClassName, "CTFWeaponPDA") || weaponClassName == "CTFWeaponBuilder"
      || weaponClassName == "CTFWeaponSapper") {
    return "pda";
  }
  if (isMeleeWeaponClassName(weaponClassName)) {
    return "melee";
  }
  return family;
}

template <typename LabelAt, typename FrameCountAt, typename UsableAt>
inline std::int32_t pickFamilyAttackSequence(std::size_t sequenceCount,
                                             const LabelAt& labelAt,
                                             const FrameCountAt& frameCountAt,
                                             const UsableAt& usableActionAt,
                                             std::string_view weaponPoseFamily,
                                             bool crouched,
                                             std::string& selectedLabel) {
  if (weaponPoseFamily.empty()) return -1;
  const auto tryName = [&](const std::string& wanted) -> std::int32_t {
    const auto seq = chooseExactPlayerSequence(sequenceCount, labelAt, frameCountAt, wanted, nullptr);
    if (seq >= 0 && usableActionAt(static_cast<std::size_t>(seq))) {
      selectedLabel = labelAt(static_cast<std::size_t>(seq));
      return seq;
    }
    return -1;
  };
  const std::string f(weaponPoseFamily);
  if (f == "sapper") {
    for (const std::string& n : {std::string("SAPPER_placeSapper"), std::string("SECONDARY_placeSapper"),
                                 std::string("PRIMARY_placeSapper")}) {
      const auto s = tryName(n);
      if (s >= 0) return s;
    }
  }
  const std::initializer_list<std::string> standCandidates = {
    "AttackStand_" + f, "Attack_Stand_" + f, f + "_fire", f + "_swing",
    "attackStand_" + f + "_L", "AttackStand_" + f + "_R",
    "armslayer_" + f + "_swing", "armslayer_" + f + "_fire"
  };
  const std::initializer_list<std::string> crouchCandidates = {
    "AttackCrouch_" + f, "Attack_Crouch_" + f, f + "_crouch_fire", f + "_crouch_swing",
    "attackCrouch_" + f + "_L", "AttackCrouch_" + f + "_R"
  };
  if (crouched) {
    for (const auto& name : crouchCandidates) {
      const auto seq = tryName(name);
      if (seq >= 0) return seq;
    }
  }
  for (const auto& name : standCandidates) {
    const auto seq = tryName(name);
    if (seq >= 0) return seq;
  }
  return -1;
}

struct FamilyReloadPick {
  std::int32_t standStart = -1;
  std::int32_t standLoop = -1;
  std::int32_t standEnd = -1;
  std::string standStartLabel;
  std::string standLoopLabel;
  std::string standEndLabel;
  std::int32_t crouchStart = -1;
  std::int32_t crouchLoop = -1;
  std::int32_t crouchEnd = -1;
  std::string crouchStartLabel;
  std::string crouchLoopLabel;
  std::string crouchEndLabel;
  std::int32_t swimStart = -1;
  std::int32_t swimLoop = -1;
  std::int32_t swimEnd = -1;
};

template <typename LabelAt, typename FrameCountAt, typename UsableAt>
inline FamilyReloadPick pickFamilyReloadSequences(std::size_t sequenceCount,
                                                  const LabelAt& labelAt,
                                                  const FrameCountAt& frameCountAt,
                                                  const UsableAt& usableActionAt,
                                                  std::string_view weaponPoseFamily) {
  FamilyReloadPick out;
  if (weaponPoseFamily.empty()) return out;
  const auto pickOne = [&](const std::string& wanted, std::string* labelOut) -> std::int32_t {
    const auto seq = chooseExactPlayerSequence(sequenceCount, labelAt, frameCountAt, wanted, nullptr);
    if (seq >= 0 && usableActionAt(static_cast<std::size_t>(seq))) {
      if (labelOut) *labelOut = labelAt(static_cast<std::size_t>(seq));
      return seq;
    }
    return -1;
  };
  const auto firstOf = [&](std::initializer_list<std::string> names, std::string* labelOut) -> std::int32_t {
    for (const auto& name : names) {
      const auto seq = pickOne(name, labelOut);
      if (seq >= 0) return seq;
    }
    return -1;
  };
  const std::string f(weaponPoseFamily);
  out.standStart = firstOf({
    "ReloadStand_" + f,
    "layer_reload_standing_" + f + "_arms",
    "layer_reload_standing_arms_" + f,
    f + "_reload_start",
    f + "_reload",
    "a_" + f + "_reload",
    "layer_reload_flaregun_arms_" + f
  }, &out.standStartLabel);
  out.standLoop = firstOf({
    "ReloadStand_" + f + "_loop",
    "layer_reload_standing_" + f + "_arms_loop",
    "layer_reload_standing_arms_" + f + "_loop",
    f + "_reload_loop",
    "a_" + f + "_reload_loop"
  }, &out.standLoopLabel);
  out.standEnd = firstOf({
    "ReloadStand_" + f + "_end",
    "layer_reload_standing_" + f + "_arms_end",
    "layer_reload_standing_arms_" + f + "_end",
    f + "_reload_end",
    "a_" + f + "_reload_end"
  }, &out.standEndLabel);

  out.crouchStart = firstOf({
    "ReloadCrouch_" + f,
    "layer_reload_crouching_arms_" + f,
    f + "_crouch_reload_start",
    f + "_crouch_reload",
    "a_" + f + "crouch_reload",
    f + "_reloadcrouch"
  }, &out.crouchStartLabel);
  out.crouchLoop = firstOf({
    "ReloadCrouch_" + f + "_loop",
    f + "_crouch_reload_loop",
    "a_" + f + "_crouch_reload_loop",
    "a_" + f + "_reloadcrouch_loop"
  }, &out.crouchLoopLabel);
  out.crouchEnd = firstOf({
    "ReloadCrouch_" + f + "_end",
    f + "_crouch_reload_end",
    "a_" + f + "_crouch_reload_end",
    "reloadcrouch_" + f + "_end"
  }, &out.crouchEndLabel);

  out.swimStart = firstOf({
    "ReloadSwim_" + f,
    "layer_reload_swimming_arms_" + f,
    "layer_reload_arms_" + f + "_swim",
    f + "_reload_swim",
    "a_" + f + "_reload_swim"
  }, nullptr);
  out.swimLoop = firstOf({
    "ReloadSwim_" + f + "_loop",
    "layer_reload_arms_" + f + "_loop_swim",
    "a_" + f + "_swim_reload_loop"
  }, nullptr);
  out.swimEnd = firstOf({
    "ReloadSwim_" + f + "_end",
    "layer_reload_arms_" + f + "_end_swim",
    "a_" + f + "_swim_reload_end"
  }, nullptr);
  return out;
}

}  // namespace tf2::native
