// engine.h - Chipstationens ljudmotor: femton chip, sequencer, mixer, effekter och performance.
// Samma kod ska köras i webbläsaren (wasm) och i Teensyn.
#pragma once
#include <math.h>
#include "model.h"

#ifndef CS_DELAY_MAX
#define CS_DELAY_MAX 96000
#endif
#ifndef CS_GRAB_MAX
#define CS_GRAB_MAX 48000
#endif

namespace cs {

constexpr int CTRL = 32;
constexpr float PI = 3.14159265f, TWO_PI = 6.28318530718f;
constexpr int PAULA_SLOTS = 24, PAULA_USER = 8, PAULA_USER_MAX = 32768;

inline float k01(int v) { return v / 127.0f; }
inline float clamp01(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
inline float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
inline float noteHz(float n) { return 440.0f * exp2f((n - 69.0f) / 12.0f); }
inline float polyBlep(float t, float dt) {
  if (t < dt) { t /= dt; return t + t - t * t - 1; }
  if (t > 1 - dt) { t = (t - 1) / dt; return t * t + t + t + 1; }
  return 0;
}
// mjuk mättning utan tanh (som den gamla motorn)
inline float sat(float x) { if (x > 3) return 1; if (x < -3) return -1; const float x2 = x * x; return x * (27 + x2) / (27 + 9 * x2); }

// Korg 35 (MS-20-filtret), Pirkles modell med mättad återkoppling. s = tre tillstånd.
// G = g/(1+g), K = resonans 0,01–2,2, a0 = 1/(1 - K·G + K·G²). Passbandet är 1 oavsett resonans.
inline float korg35(float x, float *s, float G, float g, float K, float a0, bool hp) {
  if (!hp) {
    const float v1 = (x - s[0]) * G, y1 = v1 + s[0]; s[0] = y1 + v1;
    const float u = sat(a0 * (y1 + s[1] * ((K - K * G) / (1 + g)) + s[2] * (-1.0f / (1 + g))));
    const float v2 = (u - s[1]) * G, y2 = v2 + s[1]; s[1] = y2 + v2;
    const float y = K * y2;
    const float v3 = (y - s[2]) * G, l3 = v3 + s[2]; s[2] = l3 + v3;
    return y2;
  }
  const float v1 = (x - s[0]) * G, l1 = v1 + s[0]; s[0] = l1 + v1;
  const float y1 = x - l1;
  const float u = a0 * (y1 + s[1] * (-G / (1 + g)) + s[2] * (1.0f / (1 + g)));
  const float y = sat(K * u);
  const float v2 = (y - s[1]) * G, l2 = v2 + s[1]; s[1] = l2 + v2;
  const float h2 = y - l2;
  const float v3 = (h2 - s[2]) * G, l3 = v3 + s[2]; s[2] = l3 + v3;
  return y / (K > 0.001f ? K : 0.001f);
}

// SNES-ekot: 24 kHz, upp till 240 ms. En buffert per spår plus LYSSNA
constexpr int SNES_ECHO = 6000;
struct PaulaSlot { const int8_t *data; uint32_t len, loopStart, loopLen; float baseHz; };

struct Tables {
  float sine[1024];
  float wt[16][64];
  float wtMip[16][6][256];      // bandbegränsade wavetables: 32, 16, 8, 4, 2, 1 övertoner
  float ymEnv[32]; float ymDc;
  float opl[8][1024];           // OPL3:s åtta vågformer
  float pce[16][32];            // PC Engine: 16 egna vågor, 32 steg i 5 bitar
  float gauss[512];             // S-DSP:s gaussiska interpolation
  PaulaSlot paula[PAULA_SLOTS];
  int8_t paulaUser[PAULA_USER][PAULA_USER_MAX];
  bool ready = false;
  void init();
};
extern Tables gT;

struct Mods { float tone, cutoff, motion, punch, length, vib, reso, pitch; };

struct Voice {
  bool gate = false, active = false;
  int stage = 0;
  float env = 0, vel = 1; bool accent = false;
  float note = 60, target = 60, glidePerSample = 0; int baseNote = 60;
  uint32_t ph[4] = {}, phE = 0;
  float tSinceOn = 0, lfo = 0, lfoDir = 1;
  int arpPos = 0; float arpClock = 0;
  float ic1 = 0, ic2 = 0, k1 = 0, k2 = 0, k3 = 0;    // filter
  uint32_t lfsr = 1; float noiseAcc = 0, noiseOut = 1, sidNoise = 0; uint32_t sidLfsr = 0x7FFFF8;
  // DPCM
  const uint8_t *smpData = nullptr; uint32_t smpBit = 0, smpEnd = 0, smpStartBit = 0; float smpAcc = 0; int smpLevel = 64; bool smpLoop = false;
  // Amiga
  const PaulaSlot *pa = nullptr; float paPos = 0, paRate = 0, paLp = 0, paL1 = 0, paL2 = 0; bool paLoopWhole = false;
  // SNES: BRR avkodas i farten, ett block i taget, precis som i S-DSP
  const uint8_t *brr = nullptr; int brrBlocks = 0, brrLoop = -1, brrPos = 0, brrN = 16; int brrP1 = 0, brrP2 = 0; int16_t brrBuf[16] = {};
  float snH[4] = {}, snPos = 0, snRate = 0, snMod = 0; bool snEnd = false; int snTail = 0;
  // och ekot: ringbuffert, 8-tappars FIR
  int16_t *eBuf = nullptr; int eW = 0, eLen = 3840, ePhase = 0, eLeft = 0, eFir = 0; float eAmt = 0, eFb = 0, eAcc = 0, eOut = 0, eOutP = 0, eH[8] = {}; int eHp = 0;
  uint32_t oplNoise = 1; float sr2 = 24000;
  float dcX = 0, dcIn = 0, fmFb = 0, fmFb2 = 0, crushHold = 0; int crushCount = 0;
  float ssgPh = 0; int ssgCycle = 0;
  // äkta läge
  bool real = false;
  float opAtt[4] = {96, 96, 96, 96}, opE[4] = {1, 1, 1, 1};   // Mega Drive: dämpning i dB per operator
  float opDecRate[4] = {}, opSusAtt[4] = {}, opAttack = 0, opRelRate = 0;
  float nesHp1 = 0, nesHp1x = 0, nesHp2 = 0, nesHp2x = 0, nesLp = 0, nesHpA = 0, nesHpB = 0, nesLpA = 0;
  float gbCap = 0, gbCharge = 0.996f, sidDcX = 0, sidDcIn = 0;
  float sidA = 0, sidD = 0, sidR = 0; int sidStage = 0;
  float peak = 0;
  uint8_t lock[4] = {NO_LOCK, NO_LOCK, NO_LOCK, NO_LOCK};
  // uträknat per kontrollblock
  float inc[4] = {}, incE = 0, duty = 0.5f, toneF = 0, gain = 1;
  float noiseRate = 0; bool noiseShort = false;
  float fg = 0, fk = 1, fa1 = 1, kres = 0, kdrv = 0; int fmode = 0; bool sidFilt = false, sid6581 = false; uint8_t sidCurve = 0;
  float fmIndex = 0, wtPos = 0, wtLevel = 0, opLvl[3] = {1, 1, 1}, mdAmp = 1, ymMix = 0;
  float attackRate = 1, decayCoef = 0, releaseCoef = 0, sustain = 0;
  float smpRate = 0, paLpCoef = 0, paLedG = 0;

  float knob(const Sound &s, int i) const { return k01(lock[i] != NO_LOCK ? lock[i] : s.k[i]); }
  void noteOn(const Sound &s, int n, float velocity, bool acc, bool slide, float sr);
  void noteOff() { if (gate) { gate = false; if (stage && stage < 4) stage = 4; } }
  void kill() { gate = false; active = false; stage = 0; env = 0; }
  void control(const Sound &s, const TrackExt &x, const Project &p, float sr, const Mods &m, float mdLfo);
  float osc(const Sound &s, const TrackExt &x, const Project &p);
  float render(const Sound &s, const TrackExt &x, const Project &p);
  bool live() const { return active || eLeft > 0; }    // ekot klingar ut efter att tonen har tystnat
  float snesNext();
  float snesEcho(float in);
  float dry(const Sound &s, const TrackExt &x, const Project &p);
};

struct DelayLine {
  int16_t buf[CS_DELAY_MAX]; int w = 0;
  void clear() { memset(buf, 0, sizeof buf); w = 0; }
  float read(int d) const { int i = w - d; if (i < 0) i += CS_DELAY_MAX; return buf[i] * (1.0f / 32767.0f); }
  void write(float v) { v = clampf(v, -1, 1); buf[w] = (int16_t)(v * 32767.0f); if (++w >= CS_DELAY_MAX) w = 0; }
};

// Den gamla hallen (fyra kamfilter och två allpass per kanal)
struct ClassicReverb {
  static constexpr int CL[4] = {1116, 1188, 1277, 1356}, AL[2] = {556, 441}, SPREAD = 23;
  float mem[2 * (1116 + 1188 + 1277 + 1356 + 556 + 441 + 6 * 23)];
  struct C { float *b; int n, i; float st; } c[2][4];
  struct A { float *b; int n, i; } a[2][2];
  void init();
  void run(float in, float size, float damp, float &l, float &r);
};

// Ny hall: åtta fördröjningar i ett återkopplat nät (FDN) med diffusion och långsam modulering
struct FdnReverb {
  static constexpr int N = 8, MAXL = 6200, PRE = 7200;
  float line[N][MAXL]; int len[N], w = 0;
  float lp[N]; float g[N]; float damp = 0.3f;
  float ap[4][600]; int apLen[4], apI[4];
  float pre[PRE]; int preW = 0;
  float lfo = 0;
  float lastSize = -1, lastDamp = -1, sr = 48000;
  void init(float sampleRate);
  void set(float size, float dampAmt);
  void run(float in, int preSamples, float &l, float &r);
};

// PlayStations hall (SPU): halva takten, 16-bitars arbetsminne, reflexer som korsar mellan kanalerna, fyra kammar och två allpass
struct SpuReverb {
  static constexpr int LEN = 22256;
  int16_t m[LEN]; int w = 0, phase = 0;
  float pre[FdnReverb::PRE / 2]; int preW = 0;
  float in2 = 0, oL = 0, oR = 0, pL = 0, pR = 0;
  float wall = -0.5f, iir = 0.75f, comb = 1;
  void init() { memset(this, 0, sizeof *this); set(0.5f, 0.3f); }
  void set(float size, float damp);
  void run(float in, int preSamples, float &l, float &r);
};

class Station {
public:
  Project *proj = nullptr;
  float sr = 48000;
  Status st{};
  int stickTrack[2] = {1, 1}, joyTrack = -1;
  float joyX[2] = {}, joyY[2] = {};
  float out[2 * 4096];

  void begin(Project *p, float sampleRate);
  void resetVoices();
  void play();
  void stop();
  void setPattern(int p);
  void playSong(int from);
  void arrRec(bool on);
  void noteOn(int t, int note, int vel, int lockKnob = -1, int lockVal = NO_LOCK);
  void noteOff(int t, int note);
  void setPerf(int mode, bool on);
  void setRise(bool on);       // RYTM -> TON: en polyrytm som snabbas upp till ett ackord
  void setJoy(int w, float x, float y);
  void loaded();
  void render(int frames);
  // LYSSNA: ett spårs ljud spelar för sig själv i Ljud-vyn (ton, arp, spårets mönster eller en slinga)
  enum { AU_OFF, AU_NOTE, AU_ARP, AU_PATTERN, AU_LOOP };
  enum { AP_UP, AP_DOWN, AP_UPDOWN, AP_RANDOM, AP_PLAYED };
  uint8_t auMode = 0, auTrack = 0, auRoute = 0, auRate = 1, auArpPat = 0, auArpOct = 1, auGate = 50, auClip = 255;
  int auNote = 60;
  float cue[2 * 4096];
  void setAudition(int mode, int track);
  void auHold(int note, bool on);
  void mute(int t, bool on) { if (t >= 0 && t < TRACKS) proj->track[t].mute = on; }
  void setSolo(int m) { solo = (uint8_t)m; }

private:
  Voice voice[TRACKS];
  DelayLine dl, dr;
  ClassicReverb crev; FdnReverb frev; SpuReverb srev;
  float grabL[CS_GRAB_MAX], grabR[CS_GRAB_MAX];
  int grabW = 0, grabStart = 0, grabLen = 0, grabFill = 0; float grabPos = 0;
  float tapeLag = 0, revPos = 0;
  float perfT = 0;
  struct RiseLayer { float env = 0, coef = 0, att = 0; uint32_t ph = 0, inc = 0; };
  RiseLayer riseL[4]; uint32_t risePh = 0, riseInc = 0; float riseT = 0, riseGain = 0; bool riseOn = false;
  void riseControl();
  void riseRender(float &l, float &r, float &s);
  int ctrlLeft = 0;
  uint32_t sub = 0; float subSamples = 0;
  uint32_t trkTick[TRACKS] = {};
  uint8_t skipStep[TRACKS] = {}, skipLeft[TRACKS] = {};   // nyss inspelad ton: spela den inte en gång till direkt
  int32_t gateLeft[TRACKS] = {};
  uint8_t ratchetLeft[TRACKS] = {}, ratchetEvery[TRACKS] = {}, ratchetCount[TRACKS] = {};
  const Step *ratchetStep[TRACKS] = {};
  uint8_t liveNote[TRACKS] = {};
  uint8_t solo = 0, joyPerf = 0;
  uint32_t rng = 12345;
  // per spår
  float fenv[TRACKS] = {}, accGain[TRACKS] = {};
  float tfs[TRACKS][5] = {};      // spårfiltrets tillstånd
  float lfoPh[TRACKS][2] = {}, lfoVal[TRACKS][2] = {}, lfoRnd[TRACKS][2][2] = {};
  float menv[TRACKS] = {}; int menvStage[TRACKS] = {};
  float haas[TRACKS][2048]; int haasW = 0;
  // master
  float djf1[2] = {}, djf2[2] = {}, djms[2][3] = {};
  float crushL = 0, crushR = 0; int crushN = 0;
  float dlpL = 0, dlpR = 0, gateSm = 1, breakSm = 1, riserLp = 0;
  float duckT = 10, mdLfoPh = 0;
  float limG = 1, limPk = 0, limBuf[2][256]; int limW = 0, limHold = 0;

  float stepLen() const { return sr * 60.0f / (proj->tempo * 4.0f); }
  float subLen() const { return stepLen() / SUBS; }
  uint32_t rnd() { rng = rng * 1664525u + 1013904223u; return rng; }
  int ticksPerStep(int t) const;
 public:
  // Innan ett mönster får ny längd: räkna om spårets klocka så att det fortsätter där det är
  void anchorClip(int t) {
    t &= 7; const Track &tr = proj->track[t]; if (tr.clip >= CLIPS) return;
    const int n = tr.clips[tr.clip].length, len = n ? (n > STEPS ? STEPS : n) : 16;
    trkTick[t] %= (uint32_t)(len * ticksPerStep(t));
  }
  void recSkip(int t, int s) { t &= 7; skipStep[t] = (uint8_t)s; skipLeft[t] = (uint8_t)(ticksPerStep(t) * 3); }
 private:
  int stickTarget(int i) const;
  float stick(int target, int track) const;
  float sc(int base, int idx) const;
  void applyPattern(int p);
  void applySongEntry(int i);
  void advanceSub();
  void onBar();
  void fire();
  void trigger(int t, const Step &stp, int tps);
  void onTrackNote(int t, bool accent);
  void renderBlock(float *o, int n);
  float trackChain(int t, float x, float *s);
  void auTick();
  void auTrig(int note, int vel, const uint8_t *lock, uint8_t flags, int gate);
  Voice auVoice;
  int16_t snesEchoBuf[TRACKS + 1][SNES_ECHO];
  uint32_t auSub = 0; float auAcc = 0; int32_t auGateLeft = 0; int auArpIdx = 0, auArpDir = 1;
  uint8_t auRatchetLeft = 0, auRatchetEvery = 0, auRatchetCount = 0; const Step *auRatchetStep = nullptr;
  uint8_t auHeld[8] = {}; int auNHeld = 0;
  float auTf[5] = {};
  // per spår, uträknat per block
  int tfMode[TRACKS] = {}; float tfG[TRACKS] = {}, tfK[TRACKS] = {}, tfA[TRACKS] = {}, tfKres[TRACKS] = {}, tfA0[TRACKS] = {}, drvPre[TRACKS] = {}, drvPost[TRACKS] = {};
};

}  // namespace cs
