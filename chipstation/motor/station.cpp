// station.cpp - sequencer, mixer, effekter, performance och spakar
#include "engine.h"

namespace cs {

enum Perf : uint8_t { P_NONE, P_LP, P_HP, P_ST4, P_ST8, P_ST16, P_ST32, P_ROLL, P_CRUSH, P_TAPE, P_WASH, P_REVERSE,
                      P_GATE16, P_GATE8, P_FREEZE, P_BREAK, P_RISER };
enum StickT : uint8_t { T_OFF, T_LP, T_HP, T_ECHO, T_HALL, T_STUTTER, T_CRUSH, T_GATE, T_TAPE, T_REVERSE, T_BREAK, T_RISER,
                        T_UP2, T_DN2, T_UP12, T_DIVE, T_MOTION, T_OPEN, T_CLOSE, T_TONEUP, T_TONEDN, T_PUNCH, T_VIB, T_RESO, T_LONG, NUM_T };
static const uint8_t STICK_DEFAULT[8] = {1, 2, 3, 5, 13, 12, 17, 18};
static const float LFO_DIV[14] = {64, 48, 32, 24, 16, 12, 8, 6, 4, 3, 2, 1.5f, 1, 0.5f};   // i steg

// ---------------- hallar ----------------
void ClassicReverb::init() {
  memset(mem, 0, sizeof mem);
  float *m = mem;
  for (int ch = 0; ch < 2; ch++) {
    for (int k = 0; k < 4; k++) { c[ch][k] = {m, CL[k] + ch * SPREAD, 0, 0}; m += c[ch][k].n; }
    for (int k = 0; k < 2; k++) { a[ch][k] = {m, AL[k] + ch * SPREAD, 0}; m += a[ch][k].n; }
  }
}
void ClassicReverb::run(float in, float size, float damp, float &l, float &r) {
  const float fb = 0.7f + size * 0.28f;
  float o[2];
  for (int ch = 0; ch < 2; ch++) {
    float s = 0;
    for (int k = 0; k < 4; k++) {
      C &q = c[ch][k];
      const float y = q.b[q.i];
      q.st = y * (1 - damp) + q.st * damp;
      q.b[q.i] = in + q.st * fb;
      if (++q.i >= q.n) q.i = 0;
      s += y;
    }
    for (int k = 0; k < 2; k++) {
      A &q = a[ch][k];
      const float b = q.b[q.i];
      const float y = -s + b;
      q.b[q.i] = s + b * 0.5f;
      if (++q.i >= q.n) q.i = 0;
      s = y;
    }
    o[ch] = s;
  }
  l = o[0]; r = o[1];
}

void SpuReverb::set(float size, float damp) {
  // storleken styr hur hårt väggarna kastar tillbaka, dämpningen hur mörkt det blir för varje varv
  wall = -(0.22f + 0.6f * size);
  iir = 0.95f - 0.7f * damp;
  comb = 0.75f + 0.35f * size;
}
void SpuReverb::run(float in, int preSamples, float &l, float &r) {
  in2 += in;
  if (phase ^= 1) { l = oL; r = oR; return; }
  pre[preW] = in2 * 0.5f; in2 = 0;
  constexpr int PN = FdnReverb::PRE / 2;
  int pi = preW - preSamples / 2; if (pi < 0) pi += PN;
  if (++preW >= PN) preW = 0;
  const float x = pre[pi];
  // adresserna är chippets egen inställning för "Hall", i sampel
  auto at = [&](int a) { int i = w + a; if (i >= LEN) i -= LEN; if (i < 0) i += LEN; return i; };
  auto rd = [&](int a) { return m[at(a)] * (1.0f / 16384.0f); };
  auto wr = [&](int a, float v) { v = v * 16384.0f; m[at(a)] = (int16_t)(v > 32767 ? 32767 : v < -32768 ? -32768 : v); };
  auto refl = [&](int d, int s) { const float old = rd(d - 1); wr(d, (x * 0.5f + rd(s) * wall - old) * iir + old); };
  refl(0x15BA * 4, 0x11C0 * 4); refl(0x11BB * 4, 0x0DC3 * 4);          // samma sida
  refl(0x0DC0 * 4, 0x05C1 * 4); refl(0x09C1 * 4, 0x09C2 * 4);          // korsade
  float a = comb * (0.625f * rd(0x14C2 * 4) + 0.59375f * rd(0x11BC * 4) - 0.5625f * rd(0x0BC4 * 4) - 0.53125f * rd(0x0A00 * 4));
  float b = comb * (0.625f * rd(0x10BD * 4) + 0.59375f * rd(0x0DC1 * 4) - 0.5625f * rd(0x07C1 * 4) - 0.53125f * rd(0x06CD * 4));
  auto ap = [&](float v, int p, int d, float g) { const float q = rd(p - d); v -= g * q; wr(p, v); return v * g + q; };
  a = ap(a, 0x05C0 * 4, 0x01A5 * 4, 0.75f); b = ap(b, 0x041A * 4, 0x01A5 * 4, 0.75f);
  a = ap(a, 0x0274 * 4, 0x0139 * 4, 0.71875f); b = ap(b, 0x013A * 4, 0x0139 * 4, 0.71875f);
  if (++w >= LEN) w = 0;
  oL = (pL + a) * 0.5f; oR = (pR + b) * 0.5f;      // mjukt mellan de halva stegen
  l = oL; r = oR; oL = a; oR = b; pL = a; pR = b;
}
void FdnReverb::init(float sampleRate) {
  sr = sampleRate;
  memset(line, 0, sizeof line); memset(lp, 0, sizeof lp); memset(ap, 0, sizeof ap); memset(pre, 0, sizeof pre);
  static const int L[N] = {1601, 1867, 2053, 2251, 2467, 2741, 3011, 3271};
  static const int A[4] = {142, 107, 379, 277};
  const float k = sr / 48000.0f;
  for (int i = 0; i < N; i++) { len[i] = (int)(L[i] * k); if (len[i] > MAXL - 16) len[i] = MAXL - 16; }
  for (int i = 0; i < 4; i++) { apLen[i] = (int)(A[i] * k); if (apLen[i] > 599) apLen[i] = 599; apI[i] = 0; }
  w = 0; preW = 0; lfo = 0; lastSize = lastDamp = -1;
}
void FdnReverb::set(float size, float dampAmt) {
  if (size == lastSize && dampAmt == lastDamp) return;
  lastSize = size; lastDamp = dampAmt;
  const float t60 = 0.4f + size * size * 6.5f;
  for (int i = 0; i < N; i++) g[i] = powf(10.0f, -3.0f * len[i] / (sr * t60));
  damp = dampAmt;
}
void FdnReverb::run(float in, int preSamples, float &l, float &r) {
  pre[preW] = in;
  int pi = preW - preSamples; if (pi < 0) pi += PRE;
  if (++preW >= PRE) preW = 0;
  float x = pre[pi];
  for (int i = 0; i < 4; i++) {
    float *b = ap[i]; const int n = apLen[i]; int &j = apI[i];
    const float d = b[j], y = -0.6f * x + d;
    b[j] = x + 0.6f * y;
    if (++j >= n) j = 0;
    x = y;
  }
  lfo += 0.9f / sr; if (lfo >= 1) lfo -= 1;
  const float mo = sinf(TWO_PI * lfo) * 6.0f;
  float o[N];
  for (int i = 0; i < N; i++) {
    float rp = (float)(w - len[i]) + (i == 0 ? mo : i == 5 ? -mo : 0);
    while (rp < 0) rp += MAXL;
    const int i0 = (int)rp, i1 = (i0 + 1) % MAXL; const float f = rp - i0;
    const float y = line[i][i0] + (line[i][i1] - line[i][i0]) * f;
    lp[i] += (y - lp[i]) * (1 - damp);
    o[i] = lp[i] * g[i];
  }
  // Hadamard 8x8
  float h[N];
  for (int i = 0; i < N; i++) h[i] = o[i];
  for (int s = 1; s < N; s <<= 1)
    for (int i = 0; i < N; i += s << 1)
      for (int j = i; j < i + s; j++) { const float a = h[j], b = h[j + s]; h[j] = a + b; h[j + s] = a - b; }
  const float nrm = 0.35355339f;
  for (int i = 0; i < N; i++) line[i][w] = h[i] * nrm + x * (i & 1 ? -0.5f : 0.5f);
  if (++w >= MAXL) w = 0;
  l = (o[0] + o[2] - o[4] + o[6]) * 0.5f;
  r = (o[1] - o[3] + o[5] + o[7]) * 0.5f;
}

// ---------------- grund ----------------
void Station::begin(Project *p, float sampleRate) {
  proj = p; sr = sampleRate;
  gT.init();
  resetVoices();
  dl.clear(); dr.clear(); crev.init(); frev.init(sr); srev.init();
  memset(grabL, 0, sizeof grabL); memset(grabR, 0, sizeof grabR); memset(haas, 0, sizeof haas);
  memset(limBuf, 0, sizeof limBuf);
  st = Status{}; st.queued = 255; st.tempo = p->tempo;
  joyPerf = 0;
}
void Station::resetVoices() {
  for (auto &v : voice) v = Voice();
  memset(snesEchoBuf, 0, sizeof snesEchoBuf);
  for (int t = 0; t < TRACKS; t++) { gateLeft[t] = 0; ratchetLeft[t] = 0; fenv[t] = 0; accGain[t] = 1; memset(tfs[t], 0, sizeof tfs[t]); menv[t] = 0; menvStage[t] = 0; }
  duckT = 10;
  auVoice = Voice(); for (int t = 0; t < TRACKS; t++) voice[t].eBuf = snesEchoBuf[t]; auVoice.eBuf = snesEchoBuf[TRACKS];
  auGateLeft = 0; auRatchetLeft = 0; memset(auTf, 0, sizeof auTf);
}

int Station::ticksPerStep(int t) const {
  const Track &tr = proj->track[t];
  if (tr.clip >= CLIPS) return SUBS;
  const int r = tr.clips[tr.clip].rate;
  return r == 0 ? SUBS * 2 : r == 2 ? SUBS / 2 : SUBS;
}

void Station::applyPattern(int p) {
  for (int t = 0; t < TRACKS; t++) proj->track[t].clip = (uint8_t)p;
  for (int t = 0; t < TRACKS; t++) trkTick[t] = 0;
  st.pattern = (uint8_t)p; proj->pattern = (uint8_t)p;
}
void Station::applySongEntry(int i) {
  const SongEntry &e = proj->song[i];
  applyPattern(e.pattern < CLIPS ? e.pattern : 0);
  for (int t = 0; t < TRACKS; t++) proj->track[t].mute = (e.mutes >> t) & 1;
  st.queued = 255;
}

void Station::play() {
  if (st.playing) return;
  st.playing = 1; st.step = 0; st.bar = 0; sub = 0; subSamples = 0;
  for (int t = 0; t < TRACKS; t++) { trkTick[t] = 0; gateLeft[t] = 0; ratchetLeft[t] = 0; }
  st.perf = 0; perfT = 0;
  if (st.arrRec) proj->songLen = 0;
  if (!st.song) applyPattern(st.pattern);
  fire();
}
void Station::stop() {
  st.playing = 0; st.song = 0;
  for (auto &v : voice) v.noteOff();
  st.perf = 0;
}
void Station::setPattern(int p) {
  if (p < 0 || p >= CLIPS) return;
  if (!st.playing) { applyPattern(p); st.queued = 255; }
  else st.queued = (uint8_t)p;
}
void Station::playSong(int from) {
  if (!proj->songLen) return;
  stop();
  st.songPos = (uint8_t)(from < proj->songLen ? from : 0);
  st.songBar = 0;
  applySongEntry(st.songPos);
  st.song = 1; st.arrRec = 0;
  if (!st.playing) {
    st.playing = 1; st.step = 0; st.bar = 0; sub = 0; subSamples = 0;
    for (int t = 0; t < TRACKS; t++) { trkTick[t] = 0; gateLeft[t] = 0; ratchetLeft[t] = 0; }
    fire();
  }
}
void Station::arrRec(bool on) { st.arrRec = on; if (on && st.playing) proj->songLen = 0; }
void Station::loaded() {
  const int p = proj->pattern < CLIPS ? proj->pattern : 0;
  applyPattern(p);
  st.queued = 255;
}

void Station::onTrackNote(int t, bool accent) {
  fenv[t] = accent ? 1.3f : 1.0f;
  accGain[t] = accent ? 1.3f : 1.0f;
  menv[t] = 0; menvStage[t] = 1;
  for (int k = 0; k < 2; k++) if (proj->tx[t].lfo[k].retrig) { lfoPh[t][k] = 0; }
  if (t == (proj->gx.duckSrc & 7)) duckT = 0;
}

void Station::noteOn(int t, int note, int vel, int lockKnob, int lockVal) {
  if (t < 0 || t >= TRACKS) return;
  Voice &v = voice[t];
  for (int i = 0; i < 4; i++) v.lock[i] = NO_LOCK;
  if (lockKnob >= 0 && lockKnob < 4) v.lock[lockKnob] = (uint8_t)lockVal;
  v.noteOn(proj->track[t].sound, note, vel / 127.0f, false, false, sr);
  liveNote[t] = (uint8_t)note;
  onTrackNote(t, false);
}
void Station::noteOff(int t, int note) {
  if (t < 0 || t >= TRACKS) return;
  if (note >= 0 && liveNote[t] != note) return;
  voice[t].noteOff();
}

void Station::setPerf(int mode, bool on) {
  if (on) {
    st.perf = (uint8_t)mode; perfT = 0;
    const float sl = stepLen();
    if (mode >= P_ST4 && mode <= P_ROLL) {
      static const float M[5] = {4, 2, 1, 0.5f, 2};
      int n = (int)(sl * M[mode - P_ST4]); if (n > 24000) n = 24000; if (n < 64) n = 64;
      grabLen = n; grabStart = grabW; grabPos = 0; grabFill = 0;
    }
    if (mode == P_TAPE) tapeLag = 0;
    if (mode == P_REVERSE) { grabLen = (int)fminf(sl * 4, 24000); revPos = 0; }
  } else if (st.perf == mode) st.perf = 0;
}

// ---------------- RYTM -> TON ----------------
// Lager med heltalsförhållanden, t.ex. 4:5:6 slag per takt. Samma förhållanden är ett ackord när de går tillräckligt fort.
// Varje slag är ett litet korn: en dämpad ton som börjar om. Långsamt hörs det som slag, fort som en ton.
static const uint8_t RISE_CHORD[7][4] = {{4, 5, 6, 0}, {10, 12, 15, 0}, {2, 3, 4, 0}, {6, 8, 9, 0}, {4, 5, 6, 7}, {5, 6, 7, 0}, {2, 3, 5, 7}};
static const float RISE_BARS[5] = {0.5f, 1, 2, 4, 8};
static const uint8_t *riseChord(const Project &p) {
  const int c = p.gx.riseChord;
  if (c >= 1 && c <= 7) return RISE_CHORD[c - 1];
  const int mollSkalor = 1 << 1 | 1 << 3 | 1 << 4 | 1 << 6 | 1 << 7 | 1 << 9;
  return RISE_CHORD[(mollSkalor >> p.scale) & 1];
}
void Station::setRise(bool on) {
  if (on && !riseOn) {
    riseT = 0;
    for (auto &q : riseL) q = {};
    // börja där takten är, så att slagen ligger rätt mot låten
    const float pos = st.playing && proj->gx.riseDir != 1 ? ((sub % (SUBS * 16)) + subSamples / subLen()) / (SUBS * 16) : 0;
    risePh = (uint32_t)(int64_t)(pos * 4294967296.0f);
  }
  riseOn = on;
}
void Station::riseControl() {
  const Project &p = *proj;
  const uint8_t *q = riseChord(p);
  riseT += CTRL / sr;
  const float bar = stepLen() * 16 / sr, slow = 1 / bar;
  const float fast = 440.0f * exp2f((48 + p.root % 12 - 69) / 12.0f) / q[0];
  float u = riseT / (bar * RISE_BARS[p.gx.riseTime >= 1 && p.gx.riseTime <= 5 ? p.gx.riseTime - 1 : 2]);
  if (p.gx.riseDir == 2) { u = fmodf(u, 2.0f); if (u > 1) u = 2 - u; }
  u = u > 1 ? 1 : u;
  if (p.gx.riseDir == 1) u = 1 - u;
  const float x = powf(u, 1.3f);
  float hz = slow * powf(fast / slow, x);
  // nere i rytmen: dra slagen mot taktens etta
  if (p.gx.riseDir == 1 && x < 0.02f && st.playing) {
    const float pos = ((sub % (SUBS * 16)) + subSamples / subLen()) / (SUBS * 16);
    float d = pos - risePh / 4294967296.0f; d -= roundf(d);
    hz *= 1 + clampf(d * 4, -0.3f, 0.3f);
  }
  riseInc = (uint32_t)(hz / sr * 4294967296.0f);
  const float tone = p.gx.riseTone ? k01(p.gx.riseTone) : 0.4f;
  for (int k = 0; k < 4 && q[k]; k++) {
    const float lh = hz * q[k], d = fminf(0.06f, 0.3f / lh);
    riseL[k].coef = expf(-1 / (d * sr));
    riseL[k].inc = (uint32_t)(fminf(fast * q[k] * exp2f(tone * 4), 0.4f * sr) / sr * 4294967296.0f);
  }
}
void Station::riseRender(float &l, float &r, float &s) {
  riseGain += ((riseOn ? 1.0f : 0.0f) - riseGain) * (riseOn ? 0.004f : 0.00012f);
  if (!riseOn && riseGain < 0.0005f) { riseGain = 0; return; }
  const uint8_t *q = riseChord(*proj);
  static const float PAN[4] = {0, -0.6f, 0.6f, 0};
  risePh += riseInc;
  float m = 0, sd = 0;
  for (int k = 0; k < 4 && q[k]; k++) {
    RiseLayer &y = riseL[k];
    const uint32_t lp = risePh * q[k], li = riseInc * q[k];
    if (lp < li) { y.env = 1; y.att = 0; y.ph = 0; }
    y.env *= y.coef; y.att += (1 - y.att) * 0.12f; y.ph += y.inc;
    const float w = gT.sine[y.ph >> 22], g = y.env * y.att * clampf(w * 1.8f, -1, 1);
    m += g; sd += g * PAN[k];
  }
  const float lev = k01(proj->gx.riseLevel ? proj->gx.riseLevel : 90);
  const float g = lev * lev * 0.42f * riseGain;
  l += (m - sd) * g; r += (m + sd) * g; s += m * g;
}

// ---------------- spakar ----------------
int Station::stickTarget(int i) const {
  const Project &p = *proj;
  bool any = false;
  for (int k = 0; k < 8; k++) any = any || p.stickMap[k];
  if (!any) return STICK_DEFAULT[i];
  int v = p.stickMap[i];
  if (p.stickFmt != 2 && i >= 4 && v) v += 11;
  return v < NUM_T ? v : 0;
}
// track < 0: alla spakar, annars bara spakar som styr det spåret
float Station::stick(int target, int track) const {
  float g = 0;
  for (int s = 0; s < 2; s++) {
    if (track >= 0 && stickTrack[s] != track) continue;
    const float d[4] = {-joyX[s], joyX[s], joyY[s], -joyY[s]};
    for (int k = 0; k < 4; k++) if (stickTarget(s * 4 + k) == target && d[k] > g) g = d[k];
  }
  return g;
}
void Station::setJoy(int w, float x, float y) {
  w &= 1;
  auto dz = [](float v) { return v > 0.08f ? (v - 0.08f) / 0.92f : v < -0.08f ? (v + 0.08f) / 0.92f : 0.0f; };
  joyX[w] = dz(x); joyY[w] = dz(y);
  int d = 0;
  const float s = stick(T_STUTTER, -1);
  if (s > 0.25f) d = s < 0.45f ? P_ST4 : s < 0.7f ? P_ST8 : s < 0.92f ? P_ST16 : P_ST32;
  else { const float g = stick(T_GATE, -1); if (g > 0.25f) d = g < 0.7f ? P_GATE8 : P_GATE16;
    else if (stick(T_TAPE, -1) > 0.5f) d = P_TAPE;
    else if (stick(T_REVERSE, -1) > 0.5f) d = P_REVERSE;
    else if (stick(T_BREAK, -1) > 0.5f) d = P_BREAK; }
  if (d != joyPerf) {
    if (joyPerf && st.perf == joyPerf) st.perf = 0;
    if (d) setPerf(d, true);
    joyPerf = (uint8_t)d;
  }
}

// Scen A/B: värde + 1, 0 = spårets eget
float Station::sc(int base, int idx) const {
  const Project &p = *proj;
  const int a = p.scene[0][idx], b = p.scene[1][idx];
  const float va = a ? a - 1 : base, vb = b ? b - 1 : base;
  return va + (vb - va) * k01(p.xfade);
}

// ---------------- sequencer ----------------
void Station::advanceSub() {
  sub++;
  if (sub % SUBS == 0) {
    st.step++;
    if ((st.step & 15) == 0) onBar();
  }
  fire();
  if (auMode) { auSub = sub; auTick(); }
}

void Station::onBar() {
  Project &p = *proj;
  st.bar++;
  if (st.arrRec) {
    uint8_t m = 0;
    for (int t = 0; t < TRACKS; t++) if (p.track[t].mute) m |= 1 << t;
    const int n = p.songLen;
    if (n && p.song[n - 1].pattern == st.pattern && p.song[n - 1].mutes == m && p.song[n - 1].bars < 64) p.song[n - 1].bars++;
    else if (n < SONG_MAX) { p.song[n] = {st.pattern, 1, m, 0}; p.songLen = (uint8_t)(n + 1); }
  }
  if (st.song && p.songLen) {
    st.songBar++;
    const int bars = p.song[st.songPos].bars;
    if (st.songBar >= (bars > 1 ? bars : 1)) {
      st.songBar = 0;
      int np = st.songPos + 1;
      if (np >= p.songLen) {
        if (!p.songLoop) { stop(); return; }
        np = 0;
      }
      st.songPos = (uint8_t)np;
      applySongEntry(np);
    }
    return;
  }
  if (st.queued != 255) { applyPattern(st.queued); st.queued = 255; }
}

void Station::fire() {
  Project &p = *proj;
  for (int t = 0; t < TRACKS; t++) {
    if (gateLeft[t] > 0 && --gateLeft[t] == 0) voice[t].noteOff();
    if (ratchetLeft[t]) {
      if (++ratchetCount[t] >= ratchetEvery[t]) { ratchetCount[t] = 0; ratchetLeft[t]--; trigger(t, *ratchetStep[t], ratchetEvery[t]); }
    }
    Track &tr = p.track[t];
    if (tr.clip >= CLIPS) continue;
    const Clip &c = tr.clips[tr.clip];
    const int tps = ticksPerStep(t), len = c.length ? (c.length > STEPS ? STEPS : c.length) : 16;
    const int loopT = len * tps;
    const int lt = (int)(trkTick[t] % (uint32_t)loopT);
    for (int s = 0; s < len; s++) {
      const Step &stp = c.step[s];
      if (!stp.note) continue;
      int at = s * tps;
      if ((s & 1) && p.swing > 50) at += (p.swing - 50) * tps / 50;
      at += tps * stp.micro / 12;
      if (at < 0) at = 0;
      if (at >= loopT) at = loopT - 1;
      if (at != lt) continue;
      if (skipLeft[t] && skipStep[t] == s) { skipLeft[t] = 0; continue; }
      if (t == (p.gx.duckSrc & 7)) duckT = 0;     // sidokedjan går även när spåret är tyst
      if (tr.mute) continue;
      if (solo && !((solo >> t) & 1)) continue;
      if (stp.prob < 100 && (int)((rnd() >> 8) % 100) >= stp.prob) continue;
      const int r = stp.flags & SF_RATCHET;
      if (r) {
        const int e = tps / (r + 1);
        trigger(t, stp, e);
        ratchetLeft[t] = (uint8_t)r; ratchetCount[t] = 0; ratchetEvery[t] = (uint8_t)(e > 1 ? e : 1); ratchetStep[t] = &stp;
      } else { trigger(t, stp, tps); ratchetLeft[t] = 0; }
    }
    st.pos[t] = (uint8_t)(lt / tps);
    if (skipLeft[t]) skipLeft[t]--;
    trkTick[t]++;
  }
}

void Station::trigger(int t, const Step &stp, int tps) {
  Voice &v = voice[t];
  for (int i = 0; i < 4; i++) v.lock[i] = stp.lock[i];
  const bool acc = stp.flags & SF_ACCENT;
  v.noteOn(proj->track[t].sound, stp.note, stp.vel / 127.0f, acc, stp.flags & SF_SLIDE, sr);
  onTrackNote(t, acc);
  int g;
  if (stp.len) g = (ticksPerStep(t) * stp.len) >> 2;
  else g = tps >> 1;
  gateLeft[t] = g > 1 ? g : 1;
}

// ---------------- LYSSNA ----------------
static const int AU_DIV[6] = {6, 12, 24, 48, 96, 192};   // 1/32 till en takt
void Station::setAudition(int mode, int track) {
  const int old = auMode;
  auMode = (uint8_t)(mode < 0 || mode > AU_LOOP ? 0 : mode);
  auTrack = (uint8_t)(track & 7);
  if (!auMode) { auVoice.noteOff(); auRatchetLeft = 0; return; }
  if (old != auMode) { auArpIdx = 0; auArpDir = 1; auRatchetLeft = 0; }
  if (st.playing) auSub = sub;            // med transporten: i takt med låten
  else if (!old) { auSub = 0; auAcc = 0; auTick(); }   // annars direkt
}
void Station::auHold(int note, bool on) {
  if (on) {
    for (int i = 0; i < auNHeld; i++) if (auHeld[i] == note) return;
    if (auNHeld < 8) auHeld[auNHeld++] = (uint8_t)note;
  } else {
    for (int i = 0; i < auNHeld; i++) if (auHeld[i] == note) { for (int k = i; k < auNHeld - 1; k++) auHeld[k] = auHeld[k + 1]; auNHeld--; break; }
    if (!auNHeld && auMode == AU_ARP) auVoice.noteOff();
  }
}
void Station::auTrig(int note, int vel, const uint8_t *lock, uint8_t flags, int gate) {
  const int t = auTrack & 7;
  for (int i = 0; i < 4; i++) auVoice.lock[i] = lock ? lock[i] : NO_LOCK;
  auVoice.noteOn(proj->track[t].sound, note, vel / 127.0f, flags & SF_ACCENT, flags & SF_SLIDE, sr);
  auGateLeft = gate > 1 ? gate : 1;
}
void Station::auTick() {
  const Project &p = *proj;
  if (auGateLeft > 0 && --auGateLeft == 0) auVoice.noteOff();
  const int div = AU_DIV[auRate < 6 ? auRate : 1];
  const int gate = (int)(div * (0.05f + k01(auGate) * 1.2f));
  switch (auMode) {
    case AU_NOTE: if (auSub % div == 0) auTrig(auNote, 110, nullptr, 0, gate); break;
    case AU_ARP: {
      if (auSub % div || !auNHeld) break;
      uint8_t n[8]; const int cnt = auNHeld;
      for (int i = 0; i < cnt; i++) n[i] = auHeld[i];
      if (auArpPat != AP_PLAYED) for (int i = 1; i < cnt; i++) for (int k = i; k > 0 && n[k] < n[k - 1]; k--) { const uint8_t x = n[k]; n[k] = n[k - 1]; n[k - 1] = x; }
      const int oct = auArpOct < 1 ? 1 : auArpOct > 4 ? 4 : auArpOct, tot = cnt * oct;
      int idx;
      if (auArpPat == AP_RANDOM) idx = (int)((rnd() >> 8) % tot);
      else if (auArpPat == AP_UPDOWN) {
        if (tot == 1) idx = 0;
        else { if (auArpIdx >= tot) auArpIdx = tot - 1; idx = auArpIdx; auArpIdx += auArpDir; if (auArpIdx >= tot) { auArpIdx = tot - 2; auArpDir = -1; } if (auArpIdx < 0) { auArpIdx = 1; auArpDir = 1; } }
      } else { idx = auArpIdx % tot; auArpIdx = (auArpIdx + 1) % tot; if (auArpPat == AP_DOWN) idx = tot - 1 - idx; }
      auTrig(n[idx % cnt] + 12 * (idx / cnt), 110, nullptr, 0, gate);
      break;
    }
    case AU_PATTERN: {
      const int t = auTrack & 7;
      const Track &tr = p.track[t];
      const int ci = !st.playing && auClip < CLIPS ? auClip : tr.clip < CLIPS ? tr.clip : 0;   // live: det som spelar
      const Clip &c = tr.clips[ci];
      const int tps = c.rate == 0 ? SUBS * 2 : c.rate == 2 ? SUBS / 2 : SUBS;
      if (auRatchetLeft && ++auRatchetCount >= auRatchetEvery) { auRatchetCount = 0; auRatchetLeft--; auTrig(auRatchetStep->note, auRatchetStep->vel, auRatchetStep->lock, auRatchetStep->flags, auRatchetEvery); }
      const int len = c.length ? (c.length > STEPS ? STEPS : c.length) : 16, loopT = len * tps;
      const int lt = (int)(auSub % (uint32_t)loopT);
      for (int s = 0; s < len; s++) {
        const Step &stp = c.step[s];
        if (!stp.note) continue;
        int at = s * tps;
        if ((s & 1) && p.swing > 50) at += (p.swing - 50) * tps / 50;
        at += tps * stp.micro / 12;
        at = at < 0 ? 0 : at >= loopT ? loopT - 1 : at;
        if (at != lt) continue;
        if (stp.prob < 100 && (int)((rnd() >> 8) % 100) >= stp.prob) continue;
        const int g = stp.len ? (tps * stp.len) >> 2 : tps >> 1;
        const int r = stp.flags & SF_RATCHET;
        if (r) { const int e = tps / (r + 1); auTrig(stp.note, stp.vel, stp.lock, stp.flags, e); auRatchetLeft = (uint8_t)r; auRatchetCount = 0; auRatchetEvery = (uint8_t)(e > 1 ? e : 1); auRatchetStep = &stp; }
        else { auTrig(stp.note, stp.vel, stp.lock, stp.flags, g); auRatchetLeft = 0; }
      }
      break;
    }
    case AU_LOOP: {
      if (auSub % div) break;
      const int len = p.gx.loopLen ? (p.gx.loopLen > 16 ? 16 : p.gx.loopLen) : 16;
      const int v = p.gx.loop[(auSub / div) % len];
      if (v) auTrig(auNote + v - 64, 110, nullptr, 0, gate);
      break;
    }
  }
}

// ---------------- ljud ----------------
void Station::render(int frames) {
  if (frames > 4096) frames = 4096;
  int done = 0;
  while (done < frames) {
    int n = frames - done;
    if (st.playing) {
      int left = (int)ceilf(subLen() - subSamples);
      if (left <= 0) { subSamples -= subLen(); if (subSamples < 0) subSamples = 0; advanceSub(); continue; }
      if (n > left) n = left;
    } else if (auMode) {
      int left = (int)ceilf(subLen() - auAcc);
      if (left <= 0) { auAcc -= subLen(); if (auAcc < 0) auAcc = 0; auSub++; auTick(); continue; }
      if (n > left) n = left;
    }
    renderBlock(out + 2 * done, n);
    done += n;
    if (st.playing) {
      subSamples += n;
      if (subSamples >= subLen() - 0.0001f) { subSamples -= subLen(); advanceSub(); }
    } else if (auMode) {
      auAcc += n;
      if (auAcc >= subLen() - 0.0001f) { auAcc -= subLen(); auSub++; auTick(); }
    }
  }
  for (int t = 0; t < TRACKS; t++) {
    float pk = voice[t].peak;
    if (auMode && t == auTrack && auVoice.peak > pk) pk = auVoice.peak;
    const int lv = (int)(pk * 255);
    st.level[t] = (uint8_t)(lv > 255 ? 255 : lv);
    voice[t].peak *= 0.6f;
    st.note[t] = voice[t].active ? (uint8_t)voice[t].baseNote : 0;
  }
  auVoice.peak *= 0.6f;
  st.frac = st.playing ? (uint8_t)((sub % 24 + fminf(0.99f, subSamples / subLen())) * 10) : 0;
  st.tempo = proj->tempo;
  st.songLen = proj->songLen;
  uint8_t m = 0;
  for (int t = 0; t < TRACKS; t++) if (proj->track[t].mute) m |= 1 << t;
  st.mutes = m; st.solo = solo;
}

static float lfoShape(int shape, float ph, float r0, float r1) {
  switch (shape) {
    case LS_SINE: return sinf(TWO_PI * ph);
    case LS_SAWDN: return 1 - 2 * ph;
    case LS_SAWUP: return 2 * ph - 1;
    case LS_SQUARE: return ph < 0.5f ? 1 : -1;
    case LS_SH: return r0;
    case LS_SMOOTH: { const float f = ph * ph * (3 - 2 * ph); return r1 + (r0 - r1) * f; }
    default: return ph < 0.25f ? 4 * ph : ph < 0.75f ? 2 - 4 * ph : 4 * ph - 4;
  }
}

// spårets filter (med MS-20) och drive. s = filtrets tillstånd, så LYSSNA-rösten kan ha ett eget
float Station::trackChain(int t, float x, float *s) {
      if (tfMode[t] == 1 || tfMode[t] == 2) {
        const float g = tfG[t], k = tfK[t], a1 = tfA[t];
        const float v3 = x - s[1], v1 = a1 * s[0] + g * a1 * v3, v2 = s[1] + g * v1;
        s[0] = 2 * v1 - s[0]; s[1] = 2 * v2 - s[1];
        x = tfMode[t] == 1 ? v2 : x - k * v1 - v2;
      } else if (tfMode[t] >= 3) {
        x = korg35(x, s + 2, tfA[t], tfG[t], tfKres[t], tfA0[t], tfMode[t] == 4);
      }
      if (drvPre[t] > 0) x = sat(x * drvPre[t]) * drvPost[t];
  return x;
}

void Station::renderBlock(float *o, int n) {
  Project &p = *proj;
  float *cueOut = cue + (o - out);
  const float cueMixAmt = p.gx.cueMix ? (p.gx.cueMix - 1) / 126.0f : 0.5f, cueGain = k01(p.gx.cueLevel ? p.gx.cueLevel : 100) * 1.4f;
  const float sl = stepLen(), beat = sl * 4 / sr;
  const int perf = st.perf;
  // ---- per block: delay, hall, DJ-filter ----
  static const int DT[5] = {1, 2, 3, 4, 6};
  int dSamp = (int)(sl * DT[p.delayTime < 5 ? p.delayTime : 4]); if (dSamp >= CS_DELAY_MAX) dSamp = CS_DELAY_MAX - 1;
  const bool freeze = perf == P_FREEZE;
  float dFb = freeze ? 0.985f : k01((int)sc(p.delayFb, SG_DFB)) * 0.9f;
  const float sEcho = stick(T_ECHO, -1), sHall = stick(T_HALL, -1), sLP = stick(T_LP, -1), sHP = stick(T_HP, -1);
  if (joyTrack < 0 && sEcho > 0) dFb = fmaxf(dFb, sEcho * 0.45f + 0.45f);
  const float rSize = k01((int)sc(p.reverbSize, SG_RSIZE)), rDamp = 0.1f + k01(p.reverbDamp) * 0.8f;
  if (p.gx.reverbType == 0) frev.set(rSize, rDamp * 0.85f);
  else if (p.gx.reverbType == 2) srev.set(rSize, rDamp);
  const int preS = (int)((0.012f + k01(p.gx.reverbPre) * 0.14f) * sr);
  const float wash = perf == P_WASH ? fminf(perfT / beat, 1.0f) * 0.7f : 0;

  float dj = sc(p.djFilter, SG_DJ) / 127.0f * 2 - 1; if (fabsf(dj) < 0.016f) dj = 0;
  float crush = k01((int)sc(p.crush, SG_CRUSH));
  bool riser = false; float riserAmt = 0;
  switch (perf) {
    case P_LP: dj = -fminf(perfT / (beat * 4), 1.0f) * 0.95f; break;
    case P_HP: dj = fminf(perfT / (beat * 4) + 0.1f, 0.85f); break;
    case P_WASH: dj = fminf(perfT / (beat * 4), 0.55f); break;
    case P_CRUSH: crush = fminf(crush + perfT / (beat * 2), 1.0f); break;
    case P_RISER: riser = true; riserAmt = fminf(perfT / (beat * 16), 1.0f); break;
  }
  if (joyTrack < 0 && (sLP > 0 || sHP > 0)) dj = clampf(dj + (sHP - sLP) * 0.95f, -0.95f, 0.95f);
  crush = fmaxf(crush, stick(T_CRUSH, -1));
  riserAmt = fmaxf(riserAmt, stick(T_RISER, -1));
  int djMode = 0; float djg = 0, djk = 1.3f;
  if (dj < -0.03f) { djMode = 1; djg = tanf(PI * fminf(20000.0f * powf(0.004f, -dj), 0.42f * sr) / sr); djk = 2.0f - 1.5f * -dj; }
  else if (dj > 0.03f) { djMode = 2; djg = tanf(PI * fminf(20.0f * powf(400.0f, dj), 0.42f * sr) / sr); djk = 2.0f - 1.5f * dj; }
  const bool djMs = p.ms20Dj && djMode;
  float djG = djg / (1 + djg), djK = fmaxf(0.01f, powf(fabsf(dj) * 0.55f + 0.35f, 0.7f) * 2.2f + 0.02f);
  const float djA0 = 1.0f / ((djK * djG) * djG + 1.0f - djK * djG);
  const float djA1 = 1.0f / (1.0f + djg * (djg + djk));
  const float masterVol = k01((int)sc(p.volume, SG_VOL)) * 0.6f;
  float gateTarget = 1;
  if (perf == P_GATE16 && st.playing) { const float pos = (subSamples / subLen() + (float)(sub % SUBS)) / SUBS; gateTarget = pos < 0.5f ? 1 : 0; }
  if (perf == P_GATE8 && st.playing) gateTarget = (st.step & 1) ? 0 : 1;
  const bool brk = perf == P_BREAK;
  const float crLv = 2 + (1 - crush) * (1 - crush) * 120; const int crHold = 1 + (int)(crush * crush * 24);
  // sidokedja
  const float duckRel = 0.03f + (p.gx.duckRelease ? k01(p.gx.duckRelease) : 0.25f) * 0.6f;
  // YM2612-LFO
  static const float MDLFO_HZ[9] = {0, 3.98f, 5.56f, 6.02f, 6.37f, 6.88f, 9.63f, 48.1f, 72.2f};

  // ---- per spår ----
  float pan[TRACKS][2], vol[TRACKS], dSend[TRACKS], rSend[TRACKS], duckAmt[TRACKS], width[TRACKS];
  Mods mods[TRACKS];
  const float stepPos = st.step + (st.playing ? (sub % SUBS + subSamples / subLen()) / SUBS : 0);
  for (int t = 0; t < TRACKS; t++) {
    const Track &tr = p.track[t]; const TrackExt &x = p.tx[t];
    const int b = t * SCT;
    // modulering: två LFO och en envelope
    float md[NUM_MD] = {};
    for (int k = 0; k < 2; k++) {
      const Lfo &l = x.lfo[k];
      if (!l.depth || !l.dest || l.dest >= NUM_MD) continue;
      float &ph = lfoPh[t][k];
      float ph0 = ph;
      if (l.sync && st.playing) {
        const float div = LFO_DIV[(l.rate * 14) >> 7];
        ph = fmodf(stepPos / div, 1.0f);
      } else {
        const float hz = 0.05f * powf(600.0f, k01(l.rate));
        ph += hz * n / sr; while (ph >= 1) ph -= 1;
      }
      if (ph < ph0) { lfoRnd[t][k][1] = lfoRnd[t][k][0]; lfoRnd[t][k][0] = ((rnd() >> 9) & 0xFFFF) / 32767.5f - 1; }
      const float v = lfoShape(l.shape, ph, lfoRnd[t][k][0], lfoRnd[t][k][1]);
      lfoVal[t][k] = v;
      md[l.dest] += v * l.depth / 64.0f;
    }
    if (x.envDepth && x.envDest && x.envDest < NUM_MD) {
      if (menvStage[t] == 1) { menv[t] += n / ((0.001f + k01(x.envAttack) * k01(x.envAttack) * 2) * sr); if (menv[t] >= 1) { menv[t] = 1; menvStage[t] = 2; } }
      else if (menvStage[t] == 2) { menv[t] *= expf(-n / ((0.005f + k01(x.envDecay) * k01(x.envDecay) * 4) * sr * 0.3f)); if (menv[t] < 0.001f) { menv[t] = 0; menvStage[t] = 0; } }
      md[x.envDest] += menv[t] * x.envDepth / 64.0f;
    }
    // spakarnas ljudmål på spakens spår
    Mods &m = mods[t];
    m = {};
    if (stickTrack[0] == t || stickTrack[1] == t) {
      m.motion = stick(T_MOTION, t) + stick(T_OPEN, t) * 0.5f;
      m.cutoff = stick(T_OPEN, t) * 0.5f - stick(T_CLOSE, t) * 0.6f;
      m.tone = stick(T_TONEUP, t) * 0.6f - stick(T_TONEDN, t) * 0.6f;
      m.punch = stick(T_PUNCH, t) * 0.8f;
      m.vib = stick(T_VIB, t) * 0.6f;
      m.reso = stick(T_RESO, t);
      m.length = stick(T_LONG, t) * 0.7f;
      m.pitch = 2 * stick(T_UP2, t) - 2 * stick(T_DN2, t) + 12 * stick(T_UP12, t) - 12 * stick(T_DIVE, t);
    }
    m.pitch += md[MD_PITCH] * 12; m.cutoff += md[MD_CUTOFF]; m.tone += md[MD_TONE]; m.motion += md[MD_MOTION];
    m.reso += md[MD_RESO]; m.punch += md[MD_PUNCH];
    // mix
    const float a = clamp01(k01(tr.pan) + md[MD_PAN] * 0.5f) * 1.5707963f;
    pan[t][0] = cosf(a); pan[t][1] = sinf(a);
    const float vv = k01((int)sc(tr.volume, b + SC_VOL));
    vol[t] = vv * vv * clampf(1 + md[MD_VOLUME], 0, 2);
    dSend[t] = freeze ? 0 : clamp01(k01((int)sc(tr.delay, b + SC_DELAY)) + md[MD_DELAY]);
    rSend[t] = clamp01(k01((int)sc(tr.reverb, b + SC_REVERB)) + md[MD_REVERB]) + wash;
    if (joyTrack < 0) { rSend[t] += sHall * 0.9f; dSend[t] += sEcho * 0.9f; }
    if (joyTrack == t) { dSend[t] += sEcho; rSend[t] += sHall * 1.2f; }
    duckAmt[t] = k01(x.duck);
    width[t] = k01(x.width);
    // spårets filter med filter-ENV
    float u = (sc(tr.filter + 64, b + SC_FILTER) / 127.0f) * 1.984375f - 1.0f;
    if (fabsf(u) < 0.008f) u = 0;
    u += md[MD_TFILTER];
    const float fe = k01((int)sc(p.fenv[t], b + SC_FENV));
    fenv[t] *= expf(-(float)n / sr / (0.04f + fe * 0.4f));
    if (fe > 0.004f) {
      const float e = fe * fminf(fenv[t], 1.3f);
      if (u == 0) u = e * 0.85f - 0.9f;
      else if (u < 0) u = fminf(u + e * 0.85f, -0.01f);
      else u = fmaxf(u - e * 0.4f, 0.01f);
    }
    if (joyTrack == t && (sLP > 0 || sHP > 0)) u = clampf(u + (sHP - sLP) * 0.95f, -0.95f, 0.95f);
    tfMode[t] = 0;
    const float res = k01((int)sc(tr.filterRes, b + SC_RES));
    if (u < 0) { tfMode[t] = 1; tfG[t] = tanf(PI * fminf(20000.0f * powf(0.004f, -u), 0.42f * sr) / sr); }
    else if (u > 0) { tfMode[t] = 2; tfG[t] = tanf(PI * fminf(20.0f * powf(400.0f, u), 0.42f * sr) / sr); }
    tfK[t] = 2.0f - 1.9f * res; tfA[t] = 1.0f / (1.0f + tfG[t] * (tfG[t] + tfK[t]));
    if (tfMode[t] && ((p.ms20Tracks >> t) & 1)) {
      tfMode[t] += 2;
      tfA[t] = tfG[t] / (tfG[t] + 1.0f);
      tfKres[t] = fmaxf(0.01f, powf(res, 0.7f) * 2.2f + 0.02f);
      tfA0[t] = 1.0f / ((tfKres[t] * tfA[t]) * tfA[t] + 1.0f - tfKres[t] * tfA[t]);
    }
    const float dr = clamp01(k01((int)sc(p.drive[t], b + SC_DRIVE)) + md[MD_DRIVE]);
    drvPre[t] = dr > 0.004f ? dr * dr * 14 + 1 : 0; drvPost[t] = 1.0f / (dr * 2.2f + 1);
  }
  float mdLfo = 0;
  if (p.gx.mdLfo) { mdLfoPh += MDLFO_HZ[p.gx.mdLfo % 9] * n / sr; mdLfoPh -= floorf(mdLfoPh); mdLfo = mdLfoPh < 0.5f ? 4 * mdLfoPh - 1 : 3 - 4 * mdLfoPh; }
  const float mWidth = 1 + k01(p.gx.width);
  const bool fdn = p.gx.reverbType == 0, spu = p.gx.reverbType == 2;
  const int dMode = p.gx.delayMode;

  for (int i = 0; i < n; i++) {
    if (ctrlLeft <= 0) {
      ctrlLeft = CTRL;
      for (int t = 0; t < TRACKS; t++) if (voice[t].live()) voice[t].control(p.track[t].sound, p.tx[t], p, sr, mods[t], mdLfo);
      if (auVoice.live()) { const int t = auTrack & 7; auVoice.control(p.track[t].sound, p.tx[t], p, sr, mods[t], mdLfo); }
      perfT += CTRL / sr;
      if (riseOn || riseGain > 0) riseControl();
    }
    ctrlLeft--;
    gateSm += (gateTarget - gateSm) * 0.02f;
    breakSm += ((brk ? 0.0f : 1.0f) - breakSm) * 0.004f;
    // sidokedjans kurva: snabbt ner, rundat upp igen
    duckT += 1.0f / sr;
    float duck = 0;
    { const float at = 0.003f; if (duckT < at) duck = duckT / at; else if (duckT < at + duckRel) { const float q = 1 - (duckT - at) / duckRel; duck = q * q; } }
    float l = 0, r = 0, ds = 0, rs = 0;
    for (int t = 0; t < TRACKS; t++) {
      Voice &v = voice[t];
      float x = v.live() ? v.render(p.track[t].sound, p.tx[t], p) : 0;
      x = trackChain(t, x, tfs[t]);
      x *= vol[t];
      if (t < 2) x *= breakSm;
      if (duckAmt[t] > 0) x *= 1 - duckAmt[t] * duck;
      float xl = x * pan[t][0], xr = x * pan[t][1];
      if (width[t] > 0) {
        float *h = haas[t];
        h[haasW] = x;
        const int d = 96 + (int)(width[t] * 600 * sr / 48000.0f);
        const float dly = h[(haasW - (d < 2047 ? d : 2047)) & 2047];
        const float side = (dly - x) * 0.5f * width[t];
        xl += side; xr -= side;
      }
      l += xl; r += xr;
      ds += x * dSend[t]; rs += x * rSend[t];
    }
    haasW = (haasW + 1) & 2047;
    float cl = 0, cr = 0;
    if (auVoice.live()) {
      const int t = auTrack & 7;
      float x = auVoice.render(p.track[t].sound, p.tx[t], p);
      x = trackChain(t, x, auTf) * vol[t];
      if (auRoute) { cl = x * pan[t][0]; cr = x * pan[t][1]; }
      else {
        if (duckAmt[t] > 0) x *= 1 - duckAmt[t] * duck;
        l += x * pan[t][0]; r += x * pan[t][1]; ds += x * dSend[t]; rs += x * rSend[t];
      }
    }
    // riser: brus som blir ljusare
    if (riserAmt > 0) {
      const float w = ((int32_t)rnd() >> 8) * (1.0f / 8388608.0f);
      riserLp += (w - riserLp) * ((1 - riserAmt) * 0.5f + 0.02f);
      const float z = riserAmt * riserAmt * (w - riserLp) * 0.35f;
      l += z; r += z; rs += z * 0.5f;
    }
    (void)riser;
    if (riseOn || riseGain > 0) { float z = 0; riseRender(l, r, z); rs += z * 0.4f; ds += z * 0.25f; }
    // eko
    const float eL = dl.read(dSamp), eR = dr.read(dSamp);
    if (dMode == 1) { dl.write(ds + eL * dFb * 0.97f); dr.write(ds * 0.9f + eR * dFb * 0.97f); }
    else if (dMode == 2) { const float e = (eL + eR) * 0.5f; dl.write(ds + e * dFb); dr.write(ds + e * dFb); }
    else { dlpL += (eR - dlpL) * 0.35f; dlpR += (eL - dlpR) * 0.35f; dl.write(ds + dlpL * dFb); dr.write(dlpR * dFb); }
    l += eL * 0.8f; r += eR * 0.8f;
    // hall
    float rl, rr;
    if (fdn) { frev.run(rs * 0.9f, preS, rl, rr); }
    else if (spu) srev.run(rs, preS, rl, rr);
    else crev.run(rs * 0.12f, rSize, rDamp, rl, rr);
    l += rl; r += rr;
    // DJ-filter
    if (djMode) {
      float *ch[2] = {&l, &r};
      for (int c = 0; c < 2; c++) {
        float &x = *ch[c];
        if (djMs) {
          x = korg35(x, djms[c], djG, djg, djK, djA0, djMode == 2);
        } else {
          const float v3 = x - djf2[c], v1 = djA1 * djf1[c] + djg * djA1 * v3, v2 = djf2[c] + djg * v1;
          djf1[c] = 2 * v1 - djf1[c]; djf2[c] = 2 * v2 - djf2[c];
          x = djMode == 1 ? v2 : x - djk * v1 - v2;
        }
      }
    }
    if (crush > 0.01f) {
      if (++crushN >= crHold) { crushN = 0; crushL = roundf(l * crLv) / crLv; crushR = roundf(r * crLv) / crLv; }
      l = crushL; r = crushR;
    }
    const float g = masterVol * gateSm;
    l *= g; r *= g;
    if (mWidth != 1) { const float mm = (l + r) * 0.5f, ss = (l - r) * 0.5f * mWidth; l = mm + ss; r = mm - ss; }
    // performance-buffert: stutter, roll, tape stop och reverse läser det som just spelats
    grabL[grabW] = l; grabR[grabW] = r;
    if (++grabW >= CS_GRAB_MAX) grabW = 0;
    if (perf >= P_ST4 && perf <= P_ROLL) {
      if (grabFill < grabLen) grabFill++;
      else {
        int len = grabLen;
        if (perf == P_ROLL) { const int halv = (int)(perfT / (beat * 0.5f)); for (int h = 0; h < halv && len > 256; h++) len >>= 1; }
        if (grabPos >= len) grabPos = 0;
        int idx = grabStart + (int)grabPos; while (idx >= CS_GRAB_MAX) idx -= CS_GRAB_MAX;
        const float f = grabPos < 48 ? grabPos / 48 : (len - grabPos) < 48 ? (len - grabPos) / 48 : 1;
        l = grabL[idx] * f; r = grabR[idx] * f;
        grabPos += 1; if (grabPos >= len) grabPos = 0;
      }
    } else if (perf == P_TAPE) {
      const float rate = fmaxf(0, 1 - perfT / 0.9f);
      tapeLag += 1 - rate; if (tapeLag > CS_GRAB_MAX - 2) tapeLag = CS_GRAB_MAX - 2;
      float rp = grabW - 1 - tapeLag; while (rp < 0) rp += CS_GRAB_MAX;
      const int i0 = (int)rp, i1 = (i0 + 1) % CS_GRAB_MAX; const float f = rp - i0;
      l = (grabL[i0] + (grabL[i1] - grabL[i0]) * f) * rate;
      r = (grabR[i0] + (grabR[i1] - grabR[i0]) * f) * rate;
    } else if (perf == P_REVERSE) {
      revPos += 2; if (revPos >= grabLen) revPos -= grabLen;
      int idx = grabW - 1 - (int)revPos; while (idx < 0) idx += CS_GRAB_MAX;
      const float f = revPos < 48 ? revPos / 48 : (grabLen - revPos) < 48 ? (grabLen - revPos) / 48 : 1;
      l = grabL[idx] * f; r = grabR[idx] * f;
    }
    // limiter: 2 ms framförhållning, mjuk återgång
    if (!p.gx.limiterOff) {
      l *= 1.12f; r *= 1.12f;
      const int LA = 96;
      limBuf[0][limW] = l; limBuf[1][limW] = r;
      const int rd = (limW - LA) & 255;
      limW = (limW + 1) & 255;
      const float pk = fmaxf(fabsf(l), fabsf(r)), ceil = 0.97f;
      // toppen hålls kvar hela framförhållningen, sedan släpper den långsamt
      if (pk >= limPk) { limPk = pk; limHold = LA; } else if (limHold > 0) limHold--; else limPk += (pk - limPk) * 0.0005f;
      const float tg = limPk > ceil ? ceil / limPk : 1.0f;
      if (tg < limG) limG += (tg - limG) * 0.12f;
      else limG += (tg - limG) * 0.0004f;
      l = clampf(limBuf[0][rd] * limG, -1, 1); r = clampf(limBuf[1][rd] * limG, -1, 1);
    } else {
      l = l / (1 + fabsf(l)) * 1.25f; r = r / (1 + fabsf(r)) * 1.25f;
    }
    o[2 * i] = l; o[2 * i + 1] = r;
    {
      // hörlurarna: det man lyssnar på plus en del av mixen
      const float a = cueMixAmt, g = cueGain;
      float hl = (cl * masterVol * 1.12f + l * a) * g, hr = (cr * masterVol * 1.12f + r * a) * g;
      hl = hl / (1 + fabsf(hl)) * 1.25f; hr = hr / (1 + fabsf(hr)) * 1.25f;
      cueOut[2 * i] = hl; cueOut[2 * i + 1] = hr;
    }
  }
}

}  // namespace cs
