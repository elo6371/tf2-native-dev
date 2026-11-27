// native/src/cli_options.cpp
// G0-1a cut 1 (2026-11-27, off 14748034). The switch table and its lookups.
//
// SCOPE: the 129 long switches that main.cpp itself dispatches.
// The further 51 names that already live in main_cli.h's kFeatureFlagTable /
// kValueLessFlagTable are NOT copied here: they keep their own table until cut 2,
// so there is still exactly one owner per name.
//
// NOTHING CALLS THIS YET. main.cpp, main_cli.h and the dispatch chain are
// untouched in this cut, so the product's behaviour cannot change.
//
// arity is derived by brace-matching each arm in main.cpp and asking whether the
// arm consumes the next argv slot (arguments[++i] / arguments[i + 1] / ++i).
// Derived: 81 take a value, 48 do not.
// G0-1-DESIGN.md section 0.3 states 84 / 48 for the same 132 names, so this
// derivation is NOT yet authoritative: cut 2 re-checks it against
// G0-1-OPTION-INVENTORY.md before any handler reads it. valueType and refusal are
// the chain's defaults for the same reason.

#include "cli_options.h"

#include <cwchar>

namespace tf2::native::cli {
namespace {

const OptionSpec kOptions[] = {
    {L"--analysis-scan", Arity::kZero, ValueType::kSwitch, Refusal::kFatalAfter},
    {L"--animation-drive", Arity::kOne, ValueType::kText, Refusal::kFatalAfter},
    {L"--audio-device", Arity::kOne, ValueType::kText, Refusal::kFatalAfter},
    {L"--audio-disabled", Arity::kZero, ValueType::kSwitch, Refusal::kFatalAfter},
    {L"--audio-spatial", Arity::kOne, ValueType::kText, Refusal::kFatalAfter},
    {L"--capture-depth", Arity::kOne, ValueType::kText, Refusal::kFatalAfter},
    {L"--capture-frame", Arity::kOne, ValueType::kText, Refusal::kFatalAfter},
    {L"--capture-pass-depth", Arity::kOne, ValueType::kText, Refusal::kFatalAfter},
    {L"--capture-range-depth", Arity::kOne, ValueType::kText, Refusal::kFatalAfter},
    {L"--capture-range-skip", Arity::kOne, ValueType::kText, Refusal::kFatalAfter},
    {L"--capture-range-window", Arity::kOne, ValueType::kText, Refusal::kFatalAfter},
    {L"--capture-sequence", Arity::kZero, ValueType::kSwitch, Refusal::kFatalAfter},
    {L"--capture-tick", Arity::kZero, ValueType::kSwitch, Refusal::kFatalAfter},
    {L"--cosmetics", Arity::kOne, ValueType::kText, Refusal::kFatalAfter},
    {L"--debug-camera", Arity::kOne, ValueType::kText, Refusal::kFatalAfter},
    {L"--demo", Arity::kOne, ValueType::kText, Refusal::kFatalAfter},
    {L"--dump-entity-materials", Arity::kOne, ValueType::kText, Refusal::kFatalAfter},
    {L"--fog-end", Arity::kOne, ValueType::kText, Refusal::kFatalAfter},
    {L"--fog-start", Arity::kOne, ValueType::kText, Refusal::kFatalAfter},
    {L"--follow-action", Arity::kOne, ValueType::kText, Refusal::kFatalAfter},
    {L"--follow-sticky", Arity::kZero, ValueType::kSwitch, Refusal::kFatalAfter},
    {L"--follow-target", Arity::kOne, ValueType::kText, Refusal::kFatalAfter},
    {L"--hidden-window", Arity::kZero, ValueType::kSwitch, Refusal::kFatalAfter},
    {L"--lighting", Arity::kOne, ValueType::kText, Refusal::kFatalAfter},
    {L"--lighting-trace", Arity::kZero, ValueType::kSwitch, Refusal::kFatalAfter},
    {L"--metrics-file", Arity::kOne, ValueType::kText, Refusal::kFatalAfter},
    {L"--model", Arity::kOne, ValueType::kText, Refusal::kFatalAfter},
    {L"--model-sequence", Arity::kOne, ValueType::kText, Refusal::kFatalAfter},
    {L"--model-skinning", Arity::kOne, ValueType::kText, Refusal::kFatalAfter},
    {L"--model-tick", Arity::kOne, ValueType::kText, Refusal::kFatalAfter},
    {L"--no-projectile-trajectory", Arity::kZero, ValueType::kSwitch, Refusal::kFatalAfter},
    {L"--no-vsync", Arity::kZero, ValueType::kSwitch, Refusal::kFatalAfter},
    {L"--no-world-cull", Arity::kZero, ValueType::kSwitch, Refusal::kFatalAfter},
    {L"--no-world-sky", Arity::kZero, ValueType::kSwitch, Refusal::kFatalAfter},
    {L"--no-world-vis-clip", Arity::kZero, ValueType::kSwitch, Refusal::kFatalAfter},
    {L"--pane-activate", Arity::kOne, ValueType::kText, Refusal::kFatalAfter},
    {L"--pane-click", Arity::kOne, ValueType::kText, Refusal::kFatalAfter},
    {L"--pane-cycle", Arity::kZero, ValueType::kSwitch, Refusal::kFatalAfter},
    {L"--pane-follow", Arity::kOne, ValueType::kText, Refusal::kFatalAfter},
    {L"--pane-layout", Arity::kOne, ValueType::kText, Refusal::kFatalAfter},
    {L"--pane-mode", Arity::kOne, ValueType::kText, Refusal::kFatalAfter},
    {L"--pane-split", Arity::kZero, ValueType::kSwitch, Refusal::kFatalAfter},
    {L"--pane1-orbit", Arity::kOne, ValueType::kText, Refusal::kFatalAfter},
    {L"--player-animation", Arity::kOne, ValueType::kText, Refusal::kFatalAfter},
    {L"--player-weapon-attach", Arity::kOne, ValueType::kText, Refusal::kFatalAfter},
    {L"--quality", Arity::kOne, ValueType::kText, Refusal::kFatalAfter},
    {L"--renderer-fault", Arity::kOne, ValueType::kText, Refusal::kFatalAfter},
    {L"--renderer-resize-selftest", Arity::kZero, ValueType::kSwitch, Refusal::kFatalAfter},
    {L"--results-select", Arity::kOne, ValueType::kText, Refusal::kFatalAfter},
    {L"--settings-file", Arity::kOne, ValueType::kText, Refusal::kFatalParse},
    {L"--spectate-pause-at", Arity::kOne, ValueType::kText, Refusal::kFatalAfter},
    {L"--spectate-pause-seconds", Arity::kOne, ValueType::kText, Refusal::kFatalAfter},
    {L"--spectate-show-corpses", Arity::kZero, ValueType::kSwitch, Refusal::kFatalAfter},
    {L"--spectate-target", Arity::kOne, ValueType::kText, Refusal::kFatalAfter},
    {L"--start-paused", Arity::kZero, ValueType::kSwitch, Refusal::kFatalAfter},
    {L"--strict-args", Arity::kZero, ValueType::kSwitch, Refusal::kFatalAfter},
    {L"--texture-atlas-max", Arity::kOne, ValueType::kText, Refusal::kFatalParse},
    {L"--texture-budget-mib", Arity::kOne, ValueType::kText, Refusal::kFatalParse},
    {L"--texture-mip-bias", Arity::kOne, ValueType::kText, Refusal::kFatalParse},
    {L"--tf-root", Arity::kOne, ValueType::kText, Refusal::kFatalAfter},
    {L"--tick-audit", Arity::kZero, ValueType::kSwitch, Refusal::kFatalAfter},
    {L"--ui-list-click", Arity::kOne, ValueType::kText, Refusal::kFatalAfter},
    {L"--ui-settings-file", Arity::kOne, ValueType::kText, Refusal::kFatalParse},
    {L"--viewmodel", Arity::kOne, ValueType::kText, Refusal::kFatalAfter},
    {L"--viewmodel-apply-animation", Arity::kZero, ValueType::kSwitch, Refusal::kFatalAfter},
    {L"--viewmodel-bone-limit", Arity::kOne, ValueType::kText, Refusal::kFatalAfter},
    {L"--viewmodel-bump", Arity::kOne, ValueType::kText, Refusal::kFatalAfter},
    {L"--viewmodel-flat-color", Arity::kZero, ValueType::kSwitch, Refusal::kFatalAfter},
    {L"--viewmodel-fov", Arity::kOne, ValueType::kText, Refusal::kFatalAfter},
    {L"--viewmodel-hand", Arity::kOne, ValueType::kText, Refusal::kFatalAfter},
    {L"--viewmodel-identity-bones", Arity::kZero, ValueType::kSwitch, Refusal::kFatalAfter},
    {L"--viewmodel-material-missing-slot", Arity::kOne, ValueType::kText, Refusal::kFatalAfter},
    {L"--viewmodel-material-slot", Arity::kOne, ValueType::kText, Refusal::kFatalAfter},
    {L"--viewmodel-phong", Arity::kOne, ValueType::kText, Refusal::kFatalAfter},
    {L"--viewmodel-render", Arity::kOne, ValueType::kText, Refusal::kFatalAfter},
    {L"--viewmodel-selfillum", Arity::kOne, ValueType::kText, Refusal::kFatalAfter},
    {L"--viewmodel-selfillum-force", Arity::kZero, ValueType::kSwitch, Refusal::kFatalAfter},
    {L"--viewmodel-sequence", Arity::kOne, ValueType::kText, Refusal::kFatalAfter},
    {L"--viewmodel-weapon-attach", Arity::kOne, ValueType::kText, Refusal::kFatalAfter},
    {L"--viewmodel-weapon-body", Arity::kOne, ValueType::kText, Refusal::kFatalAfter},
    {L"--viewmodel-weapon-flat-color", Arity::kZero, ValueType::kSwitch, Refusal::kFatalAfter},
    {L"--viewmodel-weapon-material-slot", Arity::kOne, ValueType::kText, Refusal::kFatalAfter},
    {L"--viewmodel-weapon-model", Arity::kOne, ValueType::kText, Refusal::kFatalAfter},
    {L"--vsync", Arity::kZero, ValueType::kSwitch, Refusal::kFatalAfter},
    {L"--window-size", Arity::kOne, ValueType::kText, Refusal::kFatalParse},
    {L"--workspace", Arity::kOne, ValueType::kText, Refusal::kFatalAfter},
    {L"--world-albedo", Arity::kZero, ValueType::kSwitch, Refusal::kFatalAfter},
    {L"--world-atlas-no-translucent-rescue", Arity::kZero, ValueType::kSwitch, Refusal::kFatalAfter},
    {L"--world-blend", Arity::kOne, ValueType::kText, Refusal::kFatalAfter},
    {L"--world-bump", Arity::kOne, ValueType::kText, Refusal::kFatalAfter},
    {L"--world-bump-texture", Arity::kOne, ValueType::kText, Refusal::kFatalAfter},
    {L"--world-bump2", Arity::kOne, ValueType::kText, Refusal::kFatalAfter},
    {L"--world-bump2-texture", Arity::kOne, ValueType::kText, Refusal::kFatalAfter},
    {L"--world-clip-capture", Arity::kZero, ValueType::kSwitch, Refusal::kFatalAfter},
    {L"--world-cull", Arity::kZero, ValueType::kSwitch, Refusal::kFatalAfter},
    {L"--world-depth", Arity::kZero, ValueType::kSwitch, Refusal::kFatalAfter},
    {L"--world-detail", Arity::kOne, ValueType::kText, Refusal::kFatalAfter},
    {L"--world-detail-texture", Arity::kOne, ValueType::kText, Refusal::kFatalAfter},
    {L"--world-dynamic-brush", Arity::kOne, ValueType::kText, Refusal::kFatalAfter},
    {L"--world-dynamic-light", Arity::kOne, ValueType::kText, Refusal::kFatalAfter},
    {L"--world-entity-blend", Arity::kZero, ValueType::kSwitch, Refusal::kFatalAfter},
    {L"--world-entity-coverage", Arity::kZero, ValueType::kSwitch, Refusal::kFatalAfter},
    {L"--world-entity-id", Arity::kZero, ValueType::kSwitch, Refusal::kFatalAfter},
    {L"--world-env-force", Arity::kZero, ValueType::kSwitch, Refusal::kFatalAfter},
    {L"--world-face-id", Arity::kZero, ValueType::kSwitch, Refusal::kFatalAfter},
    {L"--world-face-trace", Arity::kZero, ValueType::kSwitch, Refusal::kFatalAfter},
    {L"--world-face-trace-points", Arity::kOne, ValueType::kText, Refusal::kFatalAfter},
    {L"--world-flat", Arity::kZero, ValueType::kSwitch, Refusal::kFatalAfter},
    {L"--world-fog", Arity::kZero, ValueType::kSwitch, Refusal::kFatalAfter},
    {L"--world-fov", Arity::kOne, ValueType::kText, Refusal::kFatalAfter},
    {L"--world-geometry", Arity::kOne, ValueType::kText, Refusal::kFatalAfter},
    {L"--world-hole-trace", Arity::kOne, ValueType::kText, Refusal::kFatalAfter},
    {L"--world-isolate", Arity::kZero, ValueType::kSwitch, Refusal::kFatalAfter},
    {L"--world-lightmap", Arity::kOne, ValueType::kText, Refusal::kFatalAfter},
    {L"--world-lights", Arity::kOne, ValueType::kText, Refusal::kFatalAfter},
    {L"--world-magenta", Arity::kZero, ValueType::kSwitch, Refusal::kFatalAfter},
    {L"--world-material-bump", Arity::kOne, ValueType::kText, Refusal::kFatalAfter},
    {L"--world-no-alpha-test", Arity::kZero, ValueType::kSwitch, Refusal::kFatalAfter},
    {L"--world-refused-mask", Arity::kZero, ValueType::kSwitch, Refusal::kFatalAfter},
    {L"--world-show-own-body", Arity::kZero, ValueType::kSwitch, Refusal::kFatalAfter},
    {L"--world-sky", Arity::kZero, ValueType::kSwitch, Refusal::kFatalAfter},
    {L"--world-sky-3d", Arity::kOne, ValueType::kText, Refusal::kFatalAfter},
    {L"--world-sky-3d-fog", Arity::kZero, ValueType::kSwitch, Refusal::kFatalAfter},
    {L"--world-specular", Arity::kOne, ValueType::kText, Refusal::kFatalAfter},
    {L"--world-texel", Arity::kZero, ValueType::kSwitch, Refusal::kFatalAfter},
    {L"--world-triangle", Arity::kOne, ValueType::kText, Refusal::kFatalAfter},
    {L"--world-uv", Arity::kZero, ValueType::kSwitch, Refusal::kFatalAfter},
    {L"--world-vis-clip", Arity::kZero, ValueType::kSwitch, Refusal::kFatalAfter},
    {L"--world-water", Arity::kOne, ValueType::kText, Refusal::kFatalAfter},
};

constexpr std::size_t kOptionCount = sizeof(kOptions) / sizeof(kOptions[0]);

}  // namespace

const OptionSpec* optionTable() { return kOptions; }

std::size_t optionCount() { return kOptionCount; }

const OptionSpec* findOption(const wchar_t* name) {
  if (name == nullptr) return nullptr;
  std::size_t lo = 0;
  std::size_t hi = kOptionCount;
  while (lo < hi) {
    const std::size_t mid = lo + (hi - lo) / 2;
    const int order = std::wcscmp(name, kOptions[mid].name);
    if (order == 0) return &kOptions[mid];
    if (order < 0) hi = mid; else lo = mid + 1;
  }
  return nullptr;
}

}  // namespace tf2::native::cli
