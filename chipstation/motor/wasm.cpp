// wasm.cpp - gränssnittet mot webbsidan (samma funktioner som förut)
#include "engine.h"
#include "data.h"

using namespace cs;

#define EXPORT(name) extern "C" __attribute__((export_name(#name)))

static Project gProj;
inline void *operator new(__SIZE_TYPE__, void *p) noexcept { return p; }
alignas(16) static uint8_t gStBuf[sizeof(Station)];
static Station &gSt = *reinterpret_cast<Station *>(gStBuf);
static uint8_t gScratch[65536];
static uint32_t gPaulaLen[PAULA_USER];
static const int OFFS[14] = {32, 10356, 82880, 82880, 83136, 52, 644, 32, 44, 48, 14, 83392, 83408, 83532};

// mallarna är sparade som skillnader mot ett tomt projekt
static void applyPatch(const uint8_t *src, int n, uint8_t *dst) {
  for (int i = 0; i + 4 <= n;) {
    const int o = src[i] | src[i + 1] << 8 | src[i + 2] << 16, len = src[i + 3];
    i += 4;
    for (int k = 0; k < len && i < n; k++) dst[o + k] = src[i++];
  }
}
static void loadTemplate(int i) {
  memset(&gProj, 0, sizeof gProj);
  for (auto &t : gProj.track) for (auto &c : t.clips) { c.length = 16; c.rate = 1; for (auto &s : c.step) clearStep(s); }
  if (i == 1) applyPatch(TEMPLATE1_PATCH, sizeof TEMPLATE1_PATCH, (uint8_t *)&gProj);
  else applyPatch(TEMPLATE0_PATCH, sizeof TEMPLATE0_PATCH, (uint8_t *)&gProj);
}

EXPORT(cs_init) void cs_init(float sr) {
  new (gStBuf) Station();
  gT.init();
  loadTemplate(1);
  gSt.begin(&gProj, sr);
  gSt.loaded();
}
EXPORT(cs_project) uint8_t *cs_project() { return (uint8_t *)&gProj; }
EXPORT(cs_project_size) int cs_project_size() { return sizeof(Project); }
EXPORT(cs_template) void cs_template(int i) { gSt.stop(); gSt.resetVoices(); loadTemplate(i); gSt.loaded(); }
EXPORT(cs_reset) void cs_reset() { gSt.stop(); gSt.resetVoices(); }
EXPORT(cs_loaded) void cs_loaded() { gSt.loaded(); }
EXPORT(cs_render) float *cs_render(int n) { gSt.render(n < 1 ? 1 : n); return gSt.out; }
EXPORT(cs_play) void cs_play(int on) { if (on) gSt.play(); else gSt.stop(); }
EXPORT(cs_note_on) void cs_note_on(int t, int n, int v) { gSt.noteOn(t, n, v); }
EXPORT(cs_anchor) void cs_anchor(int t) { gSt.anchorClip(t); }
EXPORT(cs_rec_skip) void cs_rec_skip(int t, int s) { gSt.recSkip(t, s); }
EXPORT(cs_note_lock) void cs_note_lock(int t, int n, int v, int k, int val) { gSt.noteOn(t, n, v, k, val); }
EXPORT(cs_note_off) void cs_note_off(int t, int n) { gSt.noteOff(t, n); }
EXPORT(cs_perf) void cs_perf(int m, int on) { gSt.setPerf(m, on != 0); }
EXPORT(cs_rise) void cs_rise(int on) { gSt.setRise(on != 0); }
EXPORT(cs_pattern) void cs_pattern(int p) { gSt.setPattern(p); }
EXPORT(cs_play_song) void cs_play_song(int from) { gSt.playSong(from); }
EXPORT(cs_arr_rec) void cs_arr_rec(int on) { gSt.arrRec(on != 0); }
EXPORT(cs_mute) void cs_mute(int t, int on) { gSt.mute(t, on != 0); }
EXPORT(cs_solo) void cs_solo(int m) { gSt.setSolo(m); }
EXPORT(cs_status) uint8_t *cs_status() { return (uint8_t *)&gSt.st; }
EXPORT(cs_status_size) int cs_status_size() { return sizeof(Status); }
EXPORT(cs_presets) const uint8_t *cs_presets() { return PRESETS; }
EXPORT(cs_num_presets) int cs_num_presets() { return NUM_PRESETS; }
EXPORT(cs_scratch) uint8_t *cs_scratch() { return gScratch; }
EXPORT(cs_joy) void cs_joy(int w, int x, int y) { gSt.setJoy(w, x / 1000.0f, y / 1000.0f); }
EXPORT(cs_joy_track) void cs_joy_track(int t) { gSt.joyTrack = t < 0 || t > 7 ? -1 : t; }
EXPORT(cs_snd_track) void cs_snd_track(int t) { gSt.stickTrack[1] = t & 7; }
EXPORT(cs_stick_track) void cs_stick_track(int s, int t) { gSt.stickTrack[s & 1] = t & 7; }
EXPORT(cs_paula_user) int8_t *cs_paula_user(int u) { gT.init(); return gT.paulaUser[u & 7]; }
EXPORT(cs_paula_set) void cs_paula_set(int u, int len) {
  gT.init();
  u &= 7; len = len < 0 ? 0 : len > PAULA_USER_MAX ? PAULA_USER_MAX : len;
  gPaulaLen[u] = len;
  PaulaSlot &p = gT.paula[16 + u]; p.len = len; p.loopStart = 0; p.loopLen = 0;
}
EXPORT(cs_paula_data) const int8_t *cs_paula_data(int i) { gT.init(); return gT.paula[i % PAULA_SLOTS].data; }
EXPORT(cs_paula_len) int cs_paula_len(int i) { gT.init(); return gT.paula[i % PAULA_SLOTS].len; }
EXPORT(cs_off) int cs_off(int i) {
  if (i == 14) return 83536;            // nytt: TrackExt
  if (i == 15) return 83536 + 256;      // nytt: GlobalExt
  return i >= 0 && i < 14 ? OFFS[i] : -1;
}
// vågformer till bilderna i Ljud-vyn
EXPORT(cs_opl_wave) const float *cs_opl_wave(int i) { gT.init(); return gT.opl[i & 7]; }
EXPORT(cs_pce_wave) const float *cs_pce_wave(int i) { gT.init(); return gT.pce[i & 15]; }
EXPORT(cs_version) int cs_version() { return 5; }
// LYSSNA i Ljud-vyn
EXPORT(cs_au_mode) void cs_au_mode(int mode, int track) { gSt.setAudition(mode, track); }
EXPORT(cs_au_set) void cs_au_set(int what, int v) {
  switch (what) {
    case 0: gSt.auRoute = v ? 1 : 0; break;
    case 1: gSt.auRate = (uint8_t)(v < 0 ? 0 : v > 5 ? 5 : v); break;
    case 2: gSt.auNote = v < 0 ? 0 : v > 127 ? 127 : v; break;
    case 3: gSt.auGate = (uint8_t)(v & 127); break;
    case 4: gSt.auArpPat = (uint8_t)(v % 5); break;
    case 5: gSt.auArpOct = (uint8_t)(v < 1 ? 1 : v > 4 ? 4 : v); break;
    case 6: gSt.auClip = (uint8_t)(v < 0 || v > 15 ? 255 : v); break;
  }
}
EXPORT(cs_au_hold) void cs_au_hold(int note, int on) { gSt.auHold(note, on != 0); }
EXPORT(cs_cue) float *cs_cue() { return gSt.cue; }
