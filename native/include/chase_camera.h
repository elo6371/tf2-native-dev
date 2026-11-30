// chase_camera.h -- the Source chase camera's arithmetic, without a device.
//
// R1 (GATE-T62-2): our BACK=120 / UP=64 had no source. Source's chase camera is
// [S] game/client/c_baseplayer.h:61-63 (16/96/6) and
// c_baseplayer.cpp:1456-1576: the distance grows at 48 units/s, the model
// scale squared multiplies both limits, an animating target resets the
// distance to the maximum, and the segment from the target's eye to the wanted
// point is swept with a +/-16 hull in 6-unit steps against MASK_SOLID -- a hit
// pulls the camera back to the hit point (c_baseplayer.cpp:1566-1573). The
// gate's acceptance numbers are 32/96/16/6 (lead ruling, 2026-11-26 10:46);
// the config comment below says which number is which.
//
// The sweep is injected: the arithmetic can be tested with a standing trace
// double, and the BSP can be tested against a camera that never moves, which
// is the only way to prove each half separately.
#ifndef TF2_NATIVE_CHASE_CAMERA_H
#define TF2_NATIVE_CHASE_CAMERA_H

namespace tf2::native {

struct ChaseCameraConfig {
  // Source's own constants are 16/96/6 ([S] c_baseplayer.h:61-63), but the
  // acceptance口径 this gate is judged against is 32/96/16/6 (lead ruling
  // 2026-11-26 10:46). 16 is the player hull HALF-WIDTH, not a camera
  // distance: the camera never sits closer than 32 behind the target and never
  // farther than 96. A run whose wanted distance is 16 fails the gate.
  float minDistance = 32.0f;
  float maxDistance = 96.0f;
  // Half-extent of the sweep hull (the player's half width), map units.
  float hullHalf = 16.0f;
  // Distance advanced per sweep sample, map units.
  float sweepStep = 6.0f;
  // [S] c_baseplayer.cpp:1525 (m_flObserverChaseDistance += frametime*48.0f).
  float growRate = 48.0f;
  // [S] c_baseplayer.cpp:1541-1544 (GetModelScale() squared).
  float modelScale = 1.0f;
  // [S] c_baseplayer.cpp:1541-1544: an animating target sets the distance to
  // the maximum every frame, which is what a player always is. Kept as a flag
  // so a non-animating test target can exercise the growth branch.
  bool targetAnimating = true;
};

struct ChaseCameraState {
  float distance = 0.0f;
  bool hasDistance = false;  // m_flObserverChaseDistance before its first step
};

struct HullTraceResult {
  float fraction = 1.0f;        // 1.0 = the whole sweep was clear
  float endPosition[3] = {0.0f, 0.0f, 0.0f};
  float normal[3] = {0.0f, 0.0f, 0.0f};
  bool startSolid = false;
};

// Sweeps a +/- hullHalf box from origin to end in sweepStep-sized samples and
// reports where it stopped. Returning false means "no collision data": the
// caller treats the sweep as clear and records traced=false rather than
// pretending a clear path.
using HullTraceFn = bool (*)(const float origin[3], const float end[3],
    float hullHalf, float sweepStep, void* user, HullTraceResult& out);

struct ChaseCameraView {
  // False when the frame could not produce a pose at all (non-finite target,
  // forward failure, non-finite viewpoint). A caller that ignores this would
  // apply the (0,0,0) default eye and park the camera at the world origin --
  // lead review P2, 2026-11-26.
  bool valid = false;
  float eye[3] = {0.0f, 0.0f, 0.0f};
  float pitch = 0.0f;
  float yaw = 0.0f;
  // The distance the frame asked for, before a sweep pulls it back. The trace
  // prints both so a reader can tell "the camera wanted 96 and the wall took it
  // to 41" from "the camera wanted 41".
  float wantedDistance = 0.0f;
  float distance = 0.0f;
  float fraction = 1.0f;
  bool blocked = false;
  bool traced = false;
};

// One frame of the chase camera, in the order [S] c_baseplayer.cpp:1525-1576
// applies it. deltaSeconds is the frame time the distance grows with; a
// non-finite or negative value advances nothing.
void chaseCameraView(ChaseCameraState& state, const ChaseCameraConfig& config,
    const float targetEye[3], float viewPitch, float viewYaw,
    HullTraceFn trace, void* user, float deltaSeconds, ChaseCameraView& out);

// Source's AngleVectors for pitch/yaw with zero roll, unit length.
bool chaseCameraForward(float pitchDegrees, float yawDegrees, float forward[3]);

// Distance the camera would use this frame, exposed so a trace line can print
// the same number the viewpoint used.
float chaseCameraDistanceFor(const ChaseCameraState& state,
    const ChaseCameraConfig& config, float deltaSeconds);

}  // namespace tf2::native

#endif  // TF2_NATIVE_CHASE_CAMERA_H
