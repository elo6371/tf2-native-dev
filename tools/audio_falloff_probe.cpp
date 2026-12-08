// Audio distance-attenuation gate harness (task-26).
//
// WHAT THIS PINS
//   The shipped (default) distance model of AudioEventScheduler::advance() at
//   fixed distances, measured through the public scheduler API only: schedule
//   one event with a known origin, advance one tick, read lastSpatialMix().
//   A second group pins the --audio-spatial reference switch so the A/B path
//   cannot drift while the default changes under it.
//
// WHY THE SHIPPED MODEL IS WHAT IT IS  [S]
//   Upstream src/player/audio.rs (ValveSoftware/source-sdk-2013) carries
//   REFERENCE_DB = 60.0 and REFERENCE_DISTANCE = 36.0 and applies
//     scale    = 10^((60 - level)/20) / 36
//     relative = distance * scale
//     gain     = relative > 0.1 ? min(1/relative, 1) : 1
//   i.e. an inverse-distance curve whose reference radius is 36 u at the 60 dB
//   sound level and never reaches zero. Recorded with its derivation at
//   docs/REF-ADOPTION-2026-11-20.md:51,60-63. The expected numbers below are
//   that arithmetic, written as literals on purpose: they must not be able to
//   move when the implementation moves.
//   level 0 is the demo decoder's "no level stored"; it takes the 60 dB
//   reference (docs/REF-ADOPTION-2026-11-20.md:63).
//
// LINK SHAPE
//   Compiled by tools/audio-falloff-check.sh against the product translation
//   units audio_timeline.cpp + audio_player.cpp. audio_timeline.cpp also owns
//   readSoundResource(), so the linker asks for the four loader symbols below;
//   the harness never calls them, and they are stubbed here instead of pulling
//   the VPK/MP3 chain into a distance test.
//
// NO DEVICE
//   The resolver answers valid PCM and the outcome sink always answers
//   "skipped", so advance() computes the mix and stops before any waveOut call.

#include "audio_player.h"
#include "audio_timeline.h"
#include "audio_resource.h"
#include "vpk_archive.h"

#include <cmath>
#include <cstdio>
#include <cstdint>
#include <string>
#include <vector>

namespace tf2 {
namespace native {
// Link-time stubs for the resource loader audio_timeline.cpp carries. Never
// reached: this harness resolves through a lambda, not through the VPK chain.
bool VpkArchive::contains(const std::string&) const { return false; }
std::vector<std::uint8_t> VpkArchive::read(const std::string&, std::string*) const { return {}; }
bool parseWav(const std::vector<std::uint8_t>&, WavPcmData&) { return false; }
Mp3DecodeStatus decodeMp3ToPcm(const std::vector<std::uint8_t>&, WavPcmData&, std::string&) { return {}; }
std::string normalizeSoundPath(const std::string&, const char*) { return {}; }
}  // namespace native
}  // namespace tf2

using namespace tf2::native;

namespace {

int g_cases = 0;
int g_failures = 0;
bool g_hintPrinted = false;

struct Reading {
  double gain = 0.0;
  double sinkVolume = -1.0;  // -1: the sink was never called (mix was silent)
  bool silent = true;
};

// Schedules one gameplay sound "distance" units along +X, advances one tick,
// and returns what the scheduler actually decided.
Reading readMix(double distance, std::uint16_t level, bool referenceModel) {
  SoundEventTimeline timeline;
  ScheduledSound sound;
  sound.tick = 10;
  sound.soundIndex = 1;
  // A weapon name so classifySoundEvent() leaves skipVoice false: voice/music
  // kinds are dropped before the mix is ever computed.
  sound.name = "weapons/shotgun_shoot.wav";
  sound.volume = 1.0f;
  sound.origin[0] = static_cast<float>(distance);
  sound.origin[1] = 0.0f;
  sound.origin[2] = 0.0f;
#if defined(AF_HAS_LEVEL)
  sound.soundLevel = level;
#else
  (void)level;
#endif
  if (!scheduleSoundEvent(timeline, sound, 66.6666667)) return {};
  timeline.sortByTick();

  AudioEventScheduler scheduler;
  scheduler.setListenerPosition(0.0f, 0.0f, 0.0f);
  scheduler.setSpatialReference(referenceModel);

  WavPcmData wav;
  wav.valid = true;
  wav.codec = SoundCodec::Wav;
  wav.encoding = WavEncoding::Pcm;
  wav.bitsPerSample = 16;
  wav.channels = 1;
  wav.sampleRate = 22050;
  wav.blockAlign = 2;
  wav.byteRate = 44100;
  wav.pcm.assign(64, 0);
  scheduler.setResolver([&wav](const std::string&, WavPcmData& out) {
    out = wav;
    return true;
  });

  Reading reading;
  scheduler.setOutcomeSink([&reading](const WavPcmData&, float volume, float) {
    reading.sinkVolume = static_cast<double>(volume);
    return AudioEventScheduler::PlaybackOutcome::skipped;
  });
  scheduler.reset(0);
  const AudioScheduleStats stats = scheduler.advance(timeline, 10);
  if (stats.eventsSeen != 1) {
    std::printf("AF_ERROR case not observed: seen=%zu (the harness itself is broken)\n",
      stats.eventsSeen);
    ++g_failures;
  }
  const SpatialMix mix = scheduler.lastSpatialMix();
  reading.gain = static_cast<double>(mix.gain);
  reading.silent = mix.isSilent();
  return reading;
}

bool nearly(double actual, double expected) {
  const double diff = std::fabs(actual - expected);
  return diff <= 1e-4 * std::fabs(expected) + 1e-9;
}

void check(const char* id, double distance, std::uint16_t level, double expected,
  bool referenceModel) {
  const Reading reading = readMix(distance, level, referenceModel);
  const bool gainOk = nearly(reading.gain, expected);
  // The number that reaches the device is event volume (1.0) * gain * master
  // (1.0), so the sink reading is an independent witness of the same curve.
  const bool sinkOk = nearly(reading.sinkVolume, expected);
  const bool audibleOk = !reading.silent;
  const bool pass = gainOk && sinkOk && audibleOk;
  ++g_cases;
  if (!pass) ++g_failures;
  std::printf("AF_CASE %-22s d=%-7.0f level=%-4u expected=%.9f got=%.9f sink=%s %s\n",
    id, distance, static_cast<unsigned>(level), expected, reading.gain,
    reading.sinkVolume < 0.0 ? "not-called" : "called", pass ? "result=PASS" : "result=FAIL");
  if (!pass && !g_hintPrinted) {
    std::printf("AF_HINT first-failing-case=%s\n", id);
    g_hintPrinted = true;
  }
}

}  // namespace

int main() {
  // --- shipped default: 60 dB reference, never silent -----------------------
  check("curve-0u", 0.0, 0, 1.0, false);
  check("curve-36u", 36.0, 0, 1.0, false);
  check("curve-512u", 512.0, 0, 0.0703125, false);
  check("curve-1024u", 1024.0, 0, 0.03515625, false);
  // Beyond the old 2048 u cut: the reference player does not mute here, it
  // keeps attenuating. A build that still cuts at maxDistance fails here.
  check("curve-2048u", 2048.0, 0, 0.017578125, false);
  check("curve-4096u", 4096.0, 0, 0.0087890625, false);

  // --- per-sound level widens the reference radius --------------------------
#if defined(AF_HAS_LEVEL)
  // R(level) = 36 * 10^((level-60)/20). level 90 -> R = 36*sqrt(1000)
  // = 1138.41995766 u; level 20 -> R = 0.36 u.
  check("level90-512u", 512.0, 90, 1.0, false);
  check("level90-1024u", 1024.0, 90, 1.0, false);
  check("level90-2048u", 2048.0, 90, 0.5558691082, false);
  check("level90-4096u", 4096.0, 90, 0.2779345541, false);
  check("level20-512u", 512.0, 20, 0.000703125, false);
  check("level60-512u", 512.0, 60, 0.0703125, false);
  std::printf("AF_LEVEL=PASS cases=6\n");
#else
  std::printf("AF_LEVEL=SKIP scheduled-sound-level-not-carried\n");
#endif

  // --- the --audio-spatial reference switch still answers the old curve -----
  check("switch-3600u", 3600.0, 0, 0.01, true);

  std::printf("AF_CURVE=%s cases=%d\n", g_failures == 0 ? "PASS" : "FAIL", g_cases);
  return g_failures == 0 ? 0 : 1;
}
