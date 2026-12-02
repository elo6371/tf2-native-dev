// A12 self-test: the TE-event driven gesture layer, exercised without a
// device, a demo or a model.
//
// The expectations are derived from [S] multiplayer_animstate.cpp and
// tf_playeranimstate.cpp (cited in animation_gesture.h), not from this
// implementation's constants:
//   * the event -> route/slot/activity table, including the six FLINCH_*
//     region values;
//   * a gesture with no clip (SelectWeightedSequence <= 0) is DROPPED;
//   * a same-activity event restarts the cycle, a different activity replaces;
//   * an autokill one-shot finishes after its duration, a non-autokill one
//     (STUN_BEGIN) does not;
//   * a flinch is dropped while the flinch slot is active, and a missing
//     region clip falls back to chest;
//   * SPAWN clears every slot;
//   * the highest-order active slot is the one exposed as `top`.
// Any mutation of those rules must make at least one of these lines FAIL.

#include "animation_gesture.h"

#include <cstdio>
#include <string>

namespace {

int failures = 0;

void check(bool condition, const char* name, const std::string& detail = {}) {
  if (condition) {
    std::printf("PASS %s%s%s\n", name, detail.empty() ? "" : " ", detail.c_str());
  } else {
    std::printf("FAIL %s%s%s\n", name, detail.empty() ? "" : " ", detail.c_str());
    ++failures;
  }
}

using namespace tf2::native;

GestureClipInfo clip(std::int32_t sequence, std::int32_t duration) {
  GestureClipInfo info;
  info.sequence = sequence;
  info.durationTicks = duration;
  return info;
}

void eventTable() {
  GestureContext ctx;
  check(gestureIntentForEvent(kAnimEventAttackPrimary, ctx).slot
      == GestureSlot::AttackAndReload, "event 0 attack -> attack-reload slot");
  check(gestureIntentForEvent(kAnimEventAttackPrimary, ctx).activity
      == GestureActivity::AttackPrimary, "event 0 activity attack-primary");
  check(gestureIntentForEvent(kAnimEventAttackSecondary, ctx).activity
      == GestureActivity::AttackSecondary, "event 1 activity attack-secondary");
  check(gestureIntentForEvent(kAnimEventAttackGrenade, ctx).slot
      == GestureSlot::Grenade, "event 2 grenade slot");
  check(gestureIntentForEvent(kAnimEventReload, ctx).activity
      == GestureActivity::Reload, "event 3 activity reload");
  check(gestureIntentForEvent(kAnimEventReloadLoop, ctx).activity
      == GestureActivity::ReloadLoop, "event 4 activity reload-loop");
  check(gestureIntentForEvent(kAnimEventReloadEnd, ctx).activity
      == GestureActivity::ReloadEnd, "event 5 activity reload-end");
  check(gestureIntentForEvent(kAnimEventJump, ctx).route
      == GestureRoute::MainSequence, "event 6 jump is main-sequence");
  check(gestureIntentForEvent(kAnimEventSwim, ctx).route
      == GestureRoute::NoOp, "event 7 swim is a no-op");
  check(gestureIntentForEvent(kAnimEventDie, ctx).route
      == GestureRoute::MainSequence, "event 8 die is main-sequence");
  check(gestureIntentForEvent(kAnimEventSpawn, ctx).route
      == GestureRoute::ClearAll, "event 17 spawn clears slots");
  check(gestureIntentForEvent(kAnimEventCustomGesture, ctx).slot
      == GestureSlot::Custom, "event 20 custom-gesture -> custom slot");
  check(gestureIntentForEvent(kAnimEventCustom, ctx).route
      == GestureRoute::MainSequence, "event 19 custom is main-sequence");
  check(gestureIntentForEvent(kAnimEventAttackPre, ctx).activity
      == GestureActivity::AttackPre, "event 23 attack-pre");
  check(gestureIntentForEvent(kAnimEventAttackPost, ctx).activity
      == GestureActivity::AttackPost, "event 24 attack-post");
  check(gestureIntentForEvent(kAnimEventDoubleJump, ctx).slot
      == GestureSlot::Jump, "event 15 doublejump -> jump slot");
  check(gestureIntentForEvent(kAnimEventDoubleJumpCrouch, ctx).route
      == GestureRoute::NoOp, "event 30 doublejump-crouch is a no-op");
  check(gestureIntentForEvent(kAnimEventCustomGestureSequence, ctx).route
      == GestureRoute::NoOp, "event 22 custom-gesture-sequence is a no-op");
  check(gestureIntentForEvent(kAnimEventStunBegin, ctx).slot
      == GestureSlot::Custom, "event 31 stun-begin -> custom slot");
  check(!gestureIntentForEvent(kAnimEventStunBegin, ctx).autoKill,
      "event 31 stun-begin is not autokill");
  check(gestureIntentForEvent(kAnimEventStunEnd, ctx).autoKill,
      "event 33 stun-end is autokill");
  check(gestureIntentForEvent(kAnimEventPasstimeThrowBegin, ctx).slot
      == GestureSlot::Custom, "event 34 passtime-begin -> custom slot");
  check(gestureIntentForEvent(kAnimEventAttackPrimarySuper, ctx).slot
      == GestureSlot::AttackAndReload, "event 38 attack-super -> attack slot");
  check(gestureIntentForEvent(kAnimEventCount, ctx).route
      == GestureRoute::Unknown, "event 39 count is unknown");
  check(gestureIntentForEvent(9999, ctx).route == GestureRoute::Unknown,
      "event out-of-range is unknown");
}

void flinchMapping() {
  struct Row {
    std::int32_t event;
    GestureActivity activity;
    const char* name;
  };
  const Row rows[] = {
    {kAnimEventFlinchChest, GestureActivity::FlinchChest, "FLINCH_CHEST"},
    {kAnimEventFlinchHead, GestureActivity::FlinchHead, "FLINCH_HEAD"},
    {kAnimEventFlinchLeftArm, GestureActivity::FlinchLeftArm, "FLINCH_LEFTARM"},
    {kAnimEventFlinchRightArm, GestureActivity::FlinchRightArm, "FLINCH_RIGHTARM"},
    {kAnimEventFlinchLeftLeg, GestureActivity::FlinchLeftLeg, "FLINCH_LEFTLEG"},
    {kAnimEventFlinchRightLeg, GestureActivity::FlinchRightLeg, "FLINCH_RIGHTLEG"},
  };
  GestureContext ctx;
  for (const Row& row : rows) {
    const GestureIntent intent = gestureIntentForEvent(row.event, ctx);
    const bool ok = intent.slot == GestureSlot::Flinch
      && intent.activity == row.activity
      && gestureEventIsFlinch(row.event)
      && std::string(gestureEventName(row.event)) == row.name;
    check(ok, "flinch mapping", std::string(row.name) + "->"
      + gestureActivityName(intent.activity));
  }
}

void stanceSelection() {
  GestureContext stand;
  GestureContext crouch;
  crouch.ducked = true;
  GestureContext swim;
  swim.swimming = true;

  check(gestureIntentForEvent(kAnimEventReload, stand).stance == GestureStance::Stand,
    "reload stance stand");
  check(gestureIntentForEvent(kAnimEventReload, crouch).stance == GestureStance::Crouch,
    "reload stance crouch");
  check(gestureIntentForEvent(kAnimEventReload, swim).stance == GestureStance::Swim,
    "reload stance swim");
  check(gestureIntentForEvent(kAnimEventAttackPrimary, crouch).stance
      == GestureStance::Crouch, "attack stance crouch");
  GestureContext sniper = stand;
  sniper.sniperRifle = true;
  sniper.zoomed = true;
  check(std::string(gestureIntentForEvent(kAnimEventAttackPrimary, sniper).rule)
      == "tf-primary-sniper-deployed", "zoomed sniper primary is the deployed rule");
}

void lifecycle() {
  GestureLayerState state;
  GestureContext ctx;
  const GestureClipInfo info = clip(5, 10);

  GestureEventOutcome started = applyGestureEvent(state, 100, kAnimEventAttackPrimary, ctx, info);
  check(started.accepted && started.started, "lifecycle start accepted",
    std::string("reason=") + started.reason);
  check(gestureSlotActive(state, GestureSlot::AttackAndReload, 100),
    "lifecycle slot active after start");
  GestureFrame frame = advanceGestureLayer(state, 105);
  check(frame.slots[0].active && frame.slots[0].cycle > 0.49f && frame.slots[0].cycle < 0.51f,
    "lifecycle cycle half way", "cycle=" + std::to_string(frame.slots[0].cycle));
  check(frame.top == GestureSlot::AttackAndReload, "lifecycle top is attack slot");
  frame = advanceGestureLayer(state, 110);
  check(!frame.slots[0].active && !frame.slots[0].finished,
    "lifecycle autokill retires at duration");
  check(frame.top == GestureSlot::Count, "lifecycle no top after retire");

  // Same activity while active -> restart the cycle [S] :557-579.
  state = {};
  applyGestureEvent(state, 200, kAnimEventReload, ctx, info);
  const GestureEventOutcome restarted = applyGestureEvent(state, 203, kAnimEventReload, ctx, info);
  check(restarted.accepted && restarted.restarted && !restarted.replaced,
    "lifecycle same activity restarts", std::string("reason=") + restarted.reason);
  frame = advanceGestureLayer(state, 204);
  check(frame.slots[0].startTick == 203 && frame.slots[0].cycle > 0.09f
      && frame.slots[0].cycle < 0.11f, "lifecycle restart resets the cycle",
    "start=" + std::to_string(frame.slots[0].startTick));
  check(state.slots[0].starts == 2 && state.slots[0].restarts == 1,
    "lifecycle start counters");

  // A different activity replaces the slot.
  state = {};
  applyGestureEvent(state, 300, kAnimEventReload, ctx, info);
  const GestureEventOutcome replaced = applyGestureEvent(state, 302,
    kAnimEventAttackPrimary, ctx, info);
  check(replaced.accepted && replaced.replaced && !replaced.started,
    "lifecycle different activity replaces", std::string("reason=") + replaced.reason);
  frame = advanceGestureLayer(state, 302);
  check(frame.slots[0].activity == GestureActivity::AttackPrimary,
    "lifecycle replacement occupies the slot");
}

void noClipDrops() {
  GestureLayerState state;
  GestureContext ctx;
  GestureEventOutcome outcome = applyGestureEvent(state, 10, kAnimEventAttackPrimary,
    ctx, clip(-1, 10));
  check(!outcome.accepted && std::string(outcome.reason) == "no-clip",
    "no-clip drops gesture", std::string("reason=") + outcome.reason);
  outcome = applyGestureEvent(state, 11, kAnimEventReload, ctx, clip(4, 0));
  check(!outcome.accepted && std::string(outcome.reason) == "no-clip",
    "zero duration drops gesture");
  check(state.noClip == 2 && state.eventsIgnored == 2, "no-clip counters");
}

void flinchRules() {
  GestureLayerState state;
  GestureContext ctx;
  const GestureClipInfo info = clip(9, 12);

  const GestureEventOutcome head = applyGestureEvent(state, 50,
    kAnimEventFlinchHead, ctx, info);
  check(head.accepted && head.activity == GestureActivity::FlinchHead,
    "flinch head starts in the flinch slot");

  const GestureEventOutcome blocked = applyGestureEvent(state, 51,
    kAnimEventFlinchRightArm, ctx, info);
  check(!blocked.accepted && blocked.flinchBlocked
      && std::string(blocked.reason) == "flinch-slot-active",
    "flinch dropped while slot active", std::string("reason=") + blocked.reason);
  GestureFrame frame = advanceGestureLayer(state, 51);
  check(frame.slots[static_cast<std::size_t>(GestureSlot::Flinch)].activity
      == GestureActivity::FlinchHead, "blocked flinch did not change the slot");

  // The active one-shot finishes, then the next flinch is accepted.
  advanceGestureLayer(state, 62);
  const GestureEventOutcome after = applyGestureEvent(state, 63,
    kAnimEventFlinchLeftLeg, ctx, info);
  check(after.accepted && after.activity == GestureActivity::FlinchLeftLeg,
    "flinch accepted after the previous one finished");

  // Missing region clip falls back to chest [S] :344-347.
  GestureLayerState fallback;
  GestureClipInfo regionless = clip(9, 12);
  regionless.flinchRegionAvailable = false;
  regionless.flinchChestSequence = 7;
  regionless.flinchChestDurationTicks = 15;
  const GestureEventOutcome chest = applyGestureEvent(fallback, 70,
    kAnimEventFlinchLeftArm, ctx, regionless);
  check(chest.accepted && chest.activity == GestureActivity::FlinchChest
      && std::string(chest.reason) == "flinch-fallback-chest",
    "flinch missing region falls back to chest", std::string("reason=") + chest.reason);
  frame = advanceGestureLayer(fallback, 70);
  check(frame.slots[static_cast<std::size_t>(GestureSlot::Flinch)].sequence == 7,
    "flinch fallback plays the chest clip");

  // No chest clip either -> dropped.
  GestureLayerState chestless;
  GestureClipInfo none = regionless;
  none.flinchChestSequence = -1;
  const GestureEventOutcome dropped = applyGestureEvent(chestless, 80,
    kAnimEventFlinchLeftArm, ctx, none);
  check(!dropped.accepted && std::string(dropped.reason) == "no-clip",
    "flinch with no chest clip is dropped");
}

void autoKillFlags() {
  GestureLayerState state;
  GestureContext ctx;
  // STUN_BEGIN holds the custom slot; it must not expire on its own.
  const GestureEventOutcome stun = applyGestureEvent(state, 100,
    kAnimEventStunBegin, ctx, clip(20, 5));
  check(stun.accepted, "stun-begin accepted");
  GestureFrame frame = advanceGestureLayer(state, 200);
  check(frame.slots[static_cast<std::size_t>(GestureSlot::Custom)].active,
    "stun-begin does not autokill");
  // STUN_END autokills.
  applyGestureEvent(state, 200, kAnimEventStunEnd, ctx, clip(21, 5));
  frame = advanceGestureLayer(state, 206);
  check(!frame.slots[static_cast<std::size_t>(GestureSlot::Custom)].active,
    "stun-end autokills at duration");
}

void spawnClears() {
  GestureLayerState state;
  GestureContext ctx;
  applyGestureEvent(state, 10, kAnimEventAttackPrimary, ctx, clip(1, 20));
  applyGestureEvent(state, 10, kAnimEventFlinchChest, ctx, clip(2, 20));
  applyGestureEvent(state, 10, kAnimEventStunBegin, ctx, clip(3, 20));
  const GestureEventOutcome outcome = applyGestureEvent(state, 15,
    kAnimEventSpawn, ctx, clip(1, 20));
  check(outcome.accepted && outcome.route == GestureRoute::ClearAll,
    "spawn accepted as clear-all");
  const GestureFrame frame = advanceGestureLayer(state, 15);
  check(frame.activeSlots == 0 && frame.top == GestureSlot::Count,
    "spawn clears every slot");
}

void voiceCommandGuard() {
  GestureLayerState state;
  GestureContext ctx;
  applyGestureEvent(state, 10, kAnimEventAttackPrimary, ctx, clip(1, 20));
  const GestureEventOutcome blocked = applyGestureEvent(state, 11,
    kAnimEventVoiceCommandGesture, ctx, clip(2, 20));
  check(!blocked.accepted && std::string(blocked.reason) == "voice-command-slot-active",
    "voice command refused while attack slot active");
  state = {};
  const GestureEventOutcome accepted = applyGestureEvent(state, 12,
    kAnimEventVoiceCommandGesture, ctx, clip(2, 20));
  check(accepted.accepted, "voice command accepted while slot idle");
}

void topPriority() {
  GestureLayerState state;
  GestureContext ctx;
  applyGestureEvent(state, 10, kAnimEventAttackPrimary, ctx, clip(1, 100));
  applyGestureEvent(state, 10, kAnimEventFlinchChest, ctx, clip(2, 100));
  GestureFrame frame = advanceGestureLayer(state, 11);
  check(frame.top == GestureSlot::Flinch, "top: flinch over attack");
  applyGestureEvent(state, 11, kAnimEventStunBegin, ctx, clip(3, 100));
  frame = advanceGestureLayer(state, 12);
  check(frame.top == GestureSlot::Custom, "top: custom over flinch");
  check(frame.activeSlots == 3, "top: every active slot is reported");
}

void mainSequenceAndNoOp() {
  GestureLayerState state;
  GestureContext ctx;
  for (const std::int32_t event : {kAnimEventJump, kAnimEventDie,
      kAnimEventCustom, kAnimEventCustomSequence, kAnimEventSnapYaw}) {
    const GestureEventOutcome outcome = applyGestureEvent(state, 10, event, ctx, clip(1, 20));
    check(!outcome.accepted && outcome.route == GestureRoute::MainSequence,
      "main-sequence event does not fill a slot", gestureEventName(event));
  }
  for (const std::int32_t event : {kAnimEventCancel, kAnimEventGrenade1Draw,
      kAnimEventGrenade2Draw, kAnimEventGrenade1Throw, kAnimEventGrenade2Throw,
      kAnimEventDoubleJumpCrouch, kAnimEventCustomGestureSequence}) {
    const GestureEventOutcome outcome = applyGestureEvent(state, 10, event, ctx, clip(1, 20));
    check(!outcome.accepted && outcome.route == GestureRoute::NoOp,
      "no-op event does not fill a slot", gestureEventName(event));
  }
  check(advanceGestureLayer(state, 10).activeSlots == 0,
    "main-sequence and no-op events leave every slot empty");
}

}  // namespace

int main() {
  eventTable();
  flinchMapping();
  stanceSelection();
  lifecycle();
  noClipDrops();
  flinchRules();
  autoKillFlags();
  spawnClears();
  voiceCommandGuard();
  topPriority();
  mainSequenceAndNoOp();
  if (failures == 0) {
    std::printf("A12-GESTURE-SELFTEST=PASS\n");
    return 0;
  }
  std::printf("A12-GESTURE-SELFTEST=FAIL failures=%d\n", failures);
  return 1;
}
