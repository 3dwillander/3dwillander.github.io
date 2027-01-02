// voice.cpp - en röst per spår, femton chip
#include "engine.h"
#include "data.h"

namespace cs {

Tables gT;

static const uint16_t NOISE_PERIOD[16] = {4, 8, 16, 32, 64, 96, 128, 160, 202, 254, 380, 508, 762, 1016, 2034, 4068};
static const float FM_RATIO[9] = {0.5f, 1, 2, 3, 4, 5, 7, 1.414f, 3.5f};
static const float MD_MUL[16] = {1, 0.5f, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15};
static const int8_t ARPS[12][4] = {{0, 0, 0, 0}, {0, 12, 0, 12}, {0, 7, 0, 7}, {0, 4, 7, 12}, {0, 3, 7, 12}, {0, 5, 7, 12},
                                   {0, 4, 7, 11}, {0, 3, 7, 10}, {0, 3, 6, 9}, {0, 7, 12, 19}, {0, 12, 24, 12}, {0, 12, 7, 3}};
static const float CHIP_GAIN[NUM_CHIPS] = {0.7f, 1, 0.6f, 0.8f, 1.5f, 1, 1, 2.4f, 1, 0.7f, 0.6f, 1.2f, 1, 1.2f, 0.8f};
// YM2612: LFO-frekvenser, AMS i dB och PMS i cent
static const float MD_AMS[4] = {0, 1.4f, 5.9f, 11.8f};
static const float MD_PMS[8] = {0, 3.4f, 6.7f, 10, 14, 20, 40, 80};
// äkta lägen
static const float NES_DUTY[4] = {0.125f, 0.25f, 0.5f, 0.75f};
static const float NES_DPCM_HZ[16] = {4181.71f, 4709.93f, 5264.04f, 5593.04f, 6257.95f, 7046.35f, 7919.35f, 8363.42f,
                                      9419.86f, 11186.1f, 12604.0f, 13982.6f, 16884.6f, 21306.8f, 24858.0f, 33143.9f};
static const float SID_ATTACK_MS[16] = {2, 8, 16, 24, 38, 56, 68, 80, 100, 250, 500, 800, 1000, 3000, 5000, 8000};
// OPL3: multiplikatorerna (10, 12 och 15 dubbleras som i chippet)
static const float OPL_MUL[16] = {1, 0.5f, 2, 3, 4, 5, 6, 7, 8, 9, 10, 10, 12, 12, 15, 15};
// SNES: några vanliga FIR-filter i ekot (platt, lågpass, högpass, bandpass)
static const float SNES_FIR[4][8] = {{127, 0, 0, 0, 0, 0, 0, 0}, {12, 33, 43, 43, 19, -2, -13, -7}, {88, -65, -37, -16, -2, 7, 12, 12}, {52, 51, 0, -39, -27, 1, -4, -21}};
// PC Engine: kanal 2:s takt i förhållande till tonen
static const float PCE_RATIO[8] = {0.5f, 1, 1.5f, 2, 3, 4, 5, 7};
static inline bool nesChip(int c) { return c == PULSE || c == TRI || c == NOISE || c == SAMPLE; }
// NES-mixerns kurvor, normerade till 1 vid full nivå
static inline float nesPulse(float l) { return l > 0 ? 95.88f / (8128.0f / l + 100.0f) / 0.14934f : 0; }
static inline float nesTnd(float l, float div, float full) { return l > 0 ? 159.79f / (div / l + 100.0f) / full : 0; }

void Tables::init() {
  if (ready) return;
  for (int i = 0; i < 1024; i++) sine[i] = sinf(TWO_PI * i / 1024.0f);
  for (int w = 0; w < 16; w++)
    for (int i = 0; i < 64; i++) {
      const float t = i / 64.0f, s1 = sinf(TWO_PI * t);
      float v = 0;
      switch (w) {
        case 0: v = s1; break;
        case 1: v = 0.7f * s1 + 0.3f * sinf(TWO_PI * 2 * t); break;
        case 2: v = t < 0.5f ? 4 * t - 1 : 3 - 4 * t; break;
        case 3: v = 2 * t - 1; break;
        case 4: v = t < 0.5f ? 1 : -1; break;
        case 5: v = t < 0.25f ? 1 : -1; break;
        case 6: v = t < 0.125f ? 1 : -1; break;
        case 7: for (int h = 1; h < 12; h += 2) v += sinf(TWO_PI * h * t) / h; v *= 1.1f; break;
        case 8: v = sinf(TWO_PI * t + 2.5f * sinf(TWO_PI * t)); break;
        case 9: v = sinf(TWO_PI * t) * sinf(TWO_PI * 5 * t); break;
        case 10: v = s1 * s1 * s1 + 0.4f * sinf(TWO_PI * 7 * t); break;
        case 11: v = sinf(TWO_PI * (t + 0.3f * sinf(TWO_PI * 3 * t))); break;
        case 12: v = fmodf(7.3f * t, 1.0f) * 2 - 1; break;
        case 13: v = t < 0.5f ? sinf(TWO_PI * 2 * t) : -0.5f; break;
        case 14: v = s1 > 0 ? s1 : s1 * 0.2f; v = v * 2 - 0.4f; break;
        case 15: v = (i * 37 % 64) / 32.0f - 1; break;
      }
      wt[w][i] = roundf(clampf(v, -1, 1) * 127) / 127.0f;
    }
  // bandbegränsade versioner (DFT av 64-punktsvågen, sedan bara de lägsta övertonerna)
  for (int w = 0; w < 16; w++) {
    float re[33], im[33];
    for (int h = 0; h <= 32; h++) {
      re[h] = im[h] = 0;
      for (int i = 0; i < 64; i++) { const float a = TWO_PI * h * i / 64; re[h] += wt[w][i] * cosf(a); im[h] -= wt[w][i] * sinf(a); }
    }
    for (int lv = 0; lv < 6; lv++) {
      const int H = 32 >> lv;
      for (int i = 0; i < 256; i++) {
        float v = re[0] / 64;
        for (int h = 1; h <= H; h++) {
          const float a = TWO_PI * h * i / 256, sc = (h == 32 ? 1.0f : 2.0f) / 64;
          v += sc * (re[h] * cosf(a) - im[h] * sinf(a));
        }
        wtMip[w][lv][i] = v;
      }
    }
  }
  // OPL3:s vågformer: sinus, halv, likriktad, kvarts, dubbel, dubbel likriktad, fyrkant och den logaritmiska sågen
  for (int i = 0; i < 1024; i++) {
    const float a = sine[i], d = sine[(i * 2) & 1023]; const bool h1 = i < 512;
    opl[0][i] = a; opl[1][i] = h1 ? a : 0; opl[2][i] = fabsf(a); opl[3][i] = (i & 256) ? 0 : fabsf(a);
    opl[4][i] = h1 ? d : 0; opl[5][i] = h1 ? fabsf(d) : 0; opl[6][i] = h1 ? 1 : -1;
    opl[7][i] = h1 ? exp2f(-i / 32.0f) : -exp2f(-(1023 - i) / 32.0f);
  }
  // PC Engine: bank A från mjuk till fyllig, bank B från fyrkant till metall
  for (int w = 0; w < 16; w++)
    for (int i = 0; i < 32; i++) {
      const float t = (i + 0.5f) / 32, a = TWO_PI * t; float q = 0;
      switch (w) {
        case 0: q = sinf(a); break;
        case 1: q = t < 0.5f ? 4 * t - 1 : 3 - 4 * t; break;
        case 2: q = 0.7f * sinf(a) + 0.4f * sinf(2 * a) + 0.15f * sinf(4 * a); break;
        case 3: q = 0.6f * sinf(a) + 0.35f * sinf(3 * a) + 0.3f * sinf(6 * a); break;
        case 4: for (int h = 1; h < 9; h++) q += sinf(h * a + h * h * 0.4f) / h; q *= 0.75f; break;
        case 5: q = 2 * t - 1; break;
        case 6: q = (t < 0.5f ? 0.8f : -0.8f) + 0.2f * sinf(5 * a); break;
        case 7: q = 0.5f * sinf(a) + 0.5f * sinf(7 * a) * (1 - t); break;
        case 8: q = t < 0.5f ? 1 : -1; break;
        case 9: q = t < 0.25f ? 1 : -1; break;
        case 10: q = t < 0.125f ? 1 : -1; break;
        case 11: q = sinf(a) * 0.5f + 0.7f * sinf(4 * a) * (1 - t) * (1 - t) + 0.3f * sinf(9 * a) * (1 - t); break;
        case 12: q = 2 * fmodf(t * 2.6f, 1.0f) - 1; break;
        case 13: q = sinf(a + 3.0f * sinf(3 * a)); break;
        case 14: q = ((i * 5 + (i >> 2) * 7) & 31) / 15.5f - 1; break;
        case 15: q = ((i * 13 + 7 * (i & 3) * (i >> 3)) & 31) / 15.5f - 1; break;
      }
      pce[w][i] = roundf((clampf(q, -1, 1) + 1) * 15.5f) / 15.5f - 1;
    }
  // S-DSP:s gausstabell. Varje läge summerar till 1
  {
    float g[512];
    for (int n = 0; n < 512; n++) {
      const float kk = 0.5f + n, s1 = sinf(PI * kk * 1.280f / 1024), t1 = (cosf(PI * kk * 2.0f / 1023) - 1) * 0.5f, u1 = (cosf(PI * kk * 4.0f / 1023) - 1) * 0.08f;
      g[511 - n] = s1 * (t1 + u1 + 1) / kk;
    }
    for (int ph1 = 0; ph1 < 128; ph1++) {
      const int q[4] = {ph1, ph1 + 256, 511 - ph1, 255 - ph1};
      const float sm = g[q[0]] + g[q[1]] + g[q[2]] + g[q[3]];
      for (int j : q) gauss[j] = roundf(g[j] / sm * 2048) / 2048;
    }
  }
  float s = 0;
  for (int b = -30, k = 0; b <= 1; b++, k++) { ymEnv[k] = expf(b * 1.5f / 20.0f * 2.302585f); s += ymEnv[k]; }
  ymDc = s / 32;
  for (int i = 0; i < 16; i++) {
    PaulaSlot &p = paula[i];
    p.data = PAULA_DATA + PAULA_TAB[i][0]; p.len = PAULA_TAB[i][1];
    const bool lp = i >= 6 && i <= 9 ? true : i == 12;
    p.loopStart = lp ? 2048 : 0; p.loopLen = lp ? 512 : 0;
    p.baseHz = i < 6 ? 263.67f : 261.63f;
  }
  for (int i = 16; i < PAULA_SLOTS; i++) { paula[i] = {paulaUser[i - 16], 0, 0, 0, 261.63f}; }
  ready = true;
}

void Voice::noteOn(const Sound &s, int n, float velocity, bool acc, bool slide, float sr) {
  accent = acc; vel = velocity;
  const float nn = (float)(n + s.octave * 12);
  if (slide && gate && active) {
    target = nn;
    const float t = s.glide ? 0.005f + k01(s.glide) * 0.4f : 0.06f;
    glidePerSample = fabsf(target - note) / (t * sr);
    baseNote = n;
    return;
  }
  if (s.glide && gate && active) { target = nn; glidePerSample = fabsf(target - note) / ((0.005f + k01(s.glide) * 0.4f) * sr); }
  else { note = target = nn; glidePerSample = 0; }
  baseNote = n;
  tSinceOn = 0; arpPos = 0; arpClock = 0;
  gate = true; active = true; stage = 1;
  if (!s.attack) { stage = 2; env = 1; }
  ssgPh = 0; ssgCycle = 0; snEnd = false;
  sidStage = 1;
  for (int q = 0; q < 4; q++) if (!slide) opAtt[q] = 96;
  switch (s.chip) {
    case PULSE: case TRI: case WAVE: ph[0] = 0; break;
    case NOISE: lfsr = 1; break;
    case SID: break;
    case SAMPLE: {
      const int idx = (int)(knob(s, K_TONE) * 15.99f) & 15;
      smpData = DPCM_DATA + DPCM_TAB[idx][0]; smpEnd = DPCM_TAB[idx][1] * 8u; smpLoop = idx == 15;
      smpStartBit = (uint32_t)(knob(s, K_MOTION) * 0.5f * smpEnd) & ~7u;
      smpBit = smpStartBit; smpAcc = 0; smpLevel = 64;
      break;
    }
    case FM: fmFb = 0; break;
    case MDFM: fmFb = fmFb2 = 0; ph[0] = ph[1] = ph[2] = ph[3] = 0; break;
    case OPL: fmFb = fmFb2 = 0; ph[0] = ph[1] = ph[2] = ph[3] = 0; break;
    case SNES: {
      int idx = (int)(knob(s, K_TONE) * 23.99f); if (idx > 23) idx = 23;
      brr = nullptr; pa = nullptr; brrP1 = brrP2 = 0; brrPos = 0; brrN = 16; snPos = 0; ph[1] = 0;
      for (float &h : snH) h = 0;
      if (idx < 16) { brr = SNES_BRR + SNES_TAB[idx][0]; brrBlocks = SNES_TAB[idx][1]; brrLoop = SNES_TAB[idx][2]; paRate = (float)SNES_TAB[idx][3]; }
      else {
        // egna fack, samma som Amigans men med SNES-chippets utjämning
        pa = &gT.paula[idx]; if (!pa->len) { pa = nullptr; break; }
        paPos = 0; paLoopWhole = s.res[0]; paRate = 16574.0f;
      }
      for (int i = 0; i < 3; i++) { snH[0] = snH[1]; snH[1] = snH[2]; snH[2] = snH[3]; snH[3] = snesNext(); }
      break;
    }
    case PCE: ph[0] = 0; ph[1] = 0x40000000u; ph[2] = 0; lfsr = 1; noiseAcc = 0; break;
    case MDPSG: lfsr = 0x8000; ph[0] = ph[1] = 0; break;
    case YM: lfsr = 1; ph[0] = ph[1] = 0; phE = 0; noiseAcc = 0; break;
    case PAULA: {
      int idx = (int)(knob(s, K_TONE) * 23.99f); if (idx > 23) idx = 23;
      pa = &gT.paula[idx];
      if (!pa->len) { pa = nullptr; break; }
      paLoopWhole = !pa->loopLen && s.res[0];
      paPos = (pa->loopLen || paLoopWhole) ? 0 : (float)(uint32_t)(knob(s, K_MOTION) * 0.5f * pa->len);
      paLp = paL1 = paL2 = 0;
      break;
    }
  }
}

// Brytfrekvens (Hz) för sex riktiga 6581, 17 punkter över filterregistret. Avläst ur tubesockors mätning.
static const uint16_t SID_CURVE[6][17] = {
  {266, 272, 283, 299, 318, 426, 728, 1458, 2244, 3882, 6025, 8798, 11561, 14000, 14000, 14000, 14000},
  {371, 383, 422, 541, 778, 1563, 3045, 5419, 7442, 10659, 14000, 14000, 14000, 14000, 14000, 14000, 14000},
  {323, 360, 465, 797, 1393, 2741, 4701, 7347, 9500, 12760, 14000, 14000, 14000, 14000, 14000, 14000, 14000},
  {348, 405, 586, 1103, 1831, 3540, 5623, 8429, 10220, 13090, 14000, 14000, 14000, 14000, 14000, 14000, 14000},
  {504, 592, 850, 1643, 2979, 5362, 8734, 13234, 14000, 14000, 14000, 14000, 14000, 14000, 14000, 14000, 14000},
  {515, 807, 1443, 2804, 4577, 7335, 10427, 14000, 14000, 14000, 14000, 14000, 14000, 14000, 14000, 14000, 14000}};
void Voice::control(const Sound &s, const TrackExt &x, const Project &p, float sr, const Mods &m, float mdLfo) {
  const float dtB = CTRL / sr; sr2 = sr * 0.5f;
  tSinceOn += dtB;
  if (glidePerSample > 0) {
    const float st = glidePerSample * CTRL;
    if (fabsf(target - note) <= st) { note = target; glidePerSample = 0; }
    else note += target > note ? st : -st;
  }
  const float lr = 0.1f + k01(s.lfoRate) * k01(s.lfoRate) * 12.0f;
  lfo += lfoDir * lr * dtB * 4;
  if (lfo > 1) { lfo = 2 - lfo; lfoDir = -1; }
  if (lfo < -1) { lfo = -2 - lfo; lfoDir = 1; }
  float arp = 0;
  if (s.arp && s.arp < 12) {
    arpClock += dtB * 60.0f;
    const float per = 1 + s.arpRate / 16;
    while (arpClock >= per) { arpClock -= per; arpPos = (arpPos + 1) & 3; }
    arp = ARPS[s.arp][arpPos];
  }
  const float motion = clamp01(knob(s, K_MOTION) + m.motion), tone = clamp01(knob(s, K_TONE) + m.tone);
  const float punch = clamp01(knob(s, K_PUNCH) + m.punch) * (accent ? 1.3f : 1.0f), len = clamp01(knob(s, K_LENGTH) + m.length);
  const float drop = expf(-tSinceOn / (0.008f + 0.06f * len));
  float pitch = note + arp + m.pitch + s.detune * 0.01f;
  if (s.vibDepth || m.vib > 0) pitch += (k01(s.vibDepth) + m.vib) * lfo;
  const float att = 0.0005f + k01(s.attack) * k01(s.attack) * 2.0f;
  attackRate = 1.0f / (att * sr);
  decayCoef = 1.0f - expf(-1.0f / ((0.004f + len * len * 3.0f) * 0.3f * sr));
  releaseCoef = 1.0f - expf(-1.0f / ((0.004f + k01(s.release) * k01(s.release) * 3.0f) * (0.3f + 1.4f * len) * 0.3f * sr));
  sustain = k01(s.sustain);
  gain = k01(s.level) * (accent ? 1.25f : 1.0f);
  float cutoff = clamp01(k01(s.cutoff) + m.cutoff);
  fmode = s.filter; sidFilt = false;
  real = x.real && (nesChip(s.chip) || s.chip == WAVE || s.chip == SID || s.chip == MDFM || s.chip == OPL);
  if (real && nesChip(s.chip)) {
    nesHpA = 1.0f / (1.0f + TWO_PI * 37.0f / sr);
    nesLpA = 1.0f - expf(-TWO_PI * fminf(14000.0f, 0.45f * sr) / sr);
  }
  const float nyq = 0.45f * sr;
  auto hzInc = [&](float hz) { return (hz < nyq ? hz : nyq) / sr * 4294967296.0f; };

  // YM2612 och OPL: varje operator får sin egen envelope, linjär i dB
  if (!real) for (float &q : opE) q = 1;
  auto opEnvRates = [&]() {
      if (real) {
        const float atk = 0.0005f + k01(s.attack) * k01(s.attack) * 2.0f;
        opAttack = 1.0f - expf(-4.0f / (atk * sr));
        const float rel = 0.004f + k01(s.release) * k01(s.release) * 3.0f;
        opRelRate = 96.0f / (rel * 4.0f * sr);
        for (int q = 0; q < 4; q++) {
          const float d = x.opDecay[q] ? k01(x.opDecay[q]) : len;
          opDecRate[q] = 96.0f / ((0.005f + d * d * 6.0f) * sr);
          const float su = x.opSus[q] ? (x.opSus[q] - 1) / 126.0f : sustain;
          const int sl = (int)lroundf((1 - su) * 15);
          opSusAtt[q] = sl >= 15 ? 96.0f : sl * 3.0f;
        }
      }
  };

  switch (s.chip) {
    case PULSE:
      duty = clampf(0.03f + tone * 0.47f + motion * 0.45f * lfo, 0.02f, 0.98f);
      pitch += punch * 36 * drop;
      inc[0] = hzInc(noteHz(pitch));
      if (s.detune) inc[1] = inc[0] * exp2f(s.detune / 1200.0f * 8);
      if (real) {
        // 2A03: fyra pulsbredder och en 11-bitars period
        int d = (int)(tone * 3.99f + motion * 2.0f * lfo); d = d < 0 ? 0 : d > 3 ? 3 : d;
        duty = NES_DUTY[d];
        auto q = [&](float hz) { int t = (int)lroundf(1789773.0f / (16.0f * hz)) - 1; t = t < 8 ? 8 : t > 2047 ? 2047 : t; return hzInc(1789773.0f / (16.0f * (t + 1))); };
        const float hz = noteHz(pitch);
        inc[0] = q(hz);
        if (s.detune) inc[1] = q(hz * exp2f(s.detune / 1200.0f * 8));
      }
      break;
    case TRI:
      toneF = 1 + tone * 5;
      pitch += motion * 0.8f * lfo + punch * 48 * drop;
      inc[0] = hzInc(noteHz(pitch));
      if (real) { int t = (int)lroundf(1789773.0f / (32.0f * noteHz(pitch))) - 1; t = t < 2 ? 2 : t > 2047 ? 2047 : t; inc[0] = hzInc(1789773.0f / (32.0f * (t + 1))); }
      break;
    case NOISE: {
      int i = (int)lroundf(15 - tone * 15 - (baseNote - 60) / 3.0f - punch * 10 * drop + motion * 3 * lfo);
      i = i < 0 ? 0 : i > 15 ? 15 : i;
      noiseRate = 1789773.0f / NOISE_PERIOD[i] / sr;
      noiseShort = s.wave & 1;
      break;
    }
    case WAVE:
      toneF = tone;
      pitch += motion * 0.8f * lfo + punch * 36 * drop;
      inc[0] = hzInc(noteHz(pitch));
      if (real) {
        // Game Boy: 11-bitars period för vågkanalen och kondensatorns högpass
        int t = (int)lroundf(2048.0f - 65536.0f / noteHz(pitch)); t = t < 0 ? 0 : t > 2047 ? 2047 : t;
        inc[0] = hzInc(65536.0f / (2048 - t));
        gbCharge = powf(0.999958f, 4194304.0f / sr);
      }
      break;
    case SID: {
      duty = 0.5f - 0.45f * motion * (0.5f + 0.5f * lfo);
      cutoff = clamp01(tone + punch * 0.8f * drop + motion * 0.15f * lfo + m.cutoff);
      if (!fmode) fmode = F_LP;
      sidFilt = fmode <= F_HP && x.sidModel; sid6581 = x.sidModel && x.sidModel != 2; sidCurve = x.sidModel >= 3 && x.sidModel <= 8 ? x.sidModel - 2 : 0;
      const float hz = noteHz(pitch);
      inc[0] = hzInc(hz);
      const int mode = x.sidMod;
      if (real) {
        // SID:s egna ADSR-tider (16 steg), decay och release tre gånger längre
        auto idx = [](int v) { return (int)lroundf(v / 127.0f * 15); };
        sidA = 1.0f / (SID_ATTACK_MS[idx(s.attack)] * 0.001f * sr);
        sidD = 1.0f / (SID_ATTACK_MS[idx((int)lroundf(len * 127))] * 0.003f * sr);
        sidR = 1.0f / (SID_ATTACK_MS[idx(s.release)] * 0.003f * sr);
      }
      if (mode == 0) { if (s.ring) inc[1] = inc[0] * (1 + s.ring / 32.0f); }
      else {
        // sync: ljudet går fortare än grundtonen och börjar om varje varv. Ring och Smäll drar upp det.
        inc[1] = inc[0];
        const float ratio = 1 + s.ring / 16.0f + punch * 4 * drop + motion * 1.5f * (0.5f + 0.5f * lfo);
        inc[0] = hzInc(hz * ratio);
      }
      break;
    }
    case WT: {
      wtPos = clampf(tone * 7 + motion * 3.5f * lfo, 0, 7);
      pitch += punch * 36 * drop;
      const float hz = noteHz(pitch);
      inc[0] = hzInc(hz);
      // 64-punktsvågen med sitt korn när tonen är låg, annars bandbegränsad
      const float maxH = nyq / (hz > 1 ? hz : 1);
      wtLevel = maxH >= 96 ? -1 : clampf(log2f(32.0f / maxH), 0, 5);
      break;
    }
    case FM: {
      fmIndex = tone * 6 + punch * 10 * drop + motion * 2.5f * (0.5f + 0.5f * lfo);
      inc[0] = hzInc(noteHz(pitch));
      inc[1] = inc[0] * FM_RATIO[s.wave % 9];
      if (inc[1] > 0.45f * 4294967296.0f) inc[1] = 0.45f * 4294967296.0f;
      break;
    }
    case SAMPLE:
      smpRate = 33144.0f * exp2f((baseNote - 60 + s.octave * 12 + m.pitch + punch * 24 * drop) / 12.0f) / sr;
      if (real) {
        // 2A03 har bara 16 DPCM-hastigheter
        const float want = smpRate * sr; int best = 15; float bd = 1e9f;
        for (int r = 0; r < 16; r++) { const float d = fabsf(log2f(NES_DPCM_HZ[r] / want)); if (d < bd) { bd = d; best = r; } }
        smpRate = NES_DPCM_HZ[best] / sr;
      }
      break;
    case MDFM: {
      fmIndex = 2 * motion * (0.5f + 0.5f * lfo) + tone * 4 + punch * drop * 8;
      for (int k = 0; k < 3; k++) opLvl[k] = k01(s.res[4 + k] ? s.res[4 + k] : 100);
      // YM2612-LFO: vibrato (PMS) och tremolo (AMS)
      float vib = 1, amp = 1;
      if (p.gx.mdLfo) {
        vib = exp2f(MD_PMS[x.mdPms & 7] * mdLfo / 1200.0f);
        amp = expf(-MD_AMS[x.mdAms & 3] * (0.5f + 0.5f * mdLfo) / 20.0f * 2.302585f);
      }
      mdAmp = amp;
      // SSG-EG på modulatorerna: deras nivå går i loop
      if (x.mdSsg) {
        const float per = 0.03f + len * 0.8f;
        ssgPh += dtB / per;
        while (ssgPh >= 1) { ssgPh -= 1; ssgCycle++; }
        const float u = ssgPh; const int c = ssgCycle;
        float e = 1;
        switch ((x.mdSsg - 1) & 7) {
          case 0: e = 1 - u; break;
          case 1: e = c ? 0 : 1 - u; break;
          case 2: e = (c & 1) ? u : 1 - u; break;
          case 3: e = c ? 1 : 1 - u; break;
          case 4: e = u; break;
          case 5: e = c ? 1 : u; break;
          case 6: e = (c & 1) ? 1 - u : u; break;
          case 7: e = c ? 0 : u; break;
        }
        const float g = 0.1f + 0.9f * e * e;
        for (int k = 0; k < 3; k++) opLvl[k] *= g;
      }
      for (int k = 0; k < 3; k++) opLvl[k] *= amp;
      const float g = noteHz(pitch) * vib, h = k01(s.res[7]) * 0.004f;
      static const float SPR[4] = {-1.5f, -0.5f, 0.5f, 1.5f};
      for (int k = 0; k < 4; k++) inc[k] = fminf(hzInc(g * MD_MUL[s.res[k] & 15] * (1 + SPR[k] * h)), 0.45f * 4294967296.0f);
      opEnvRates();
      break;
    }
    case OPL: {
      fmIndex = 2 * motion * (0.5f + 0.5f * lfo) + tone * 4 + punch * drop * 8;
      for (int k = 0; k < 3; k++) opLvl[k] = k01(s.res[4 + k] ? s.res[4 + k] : 100);
      const float g = noteHz(pitch), h = k01(s.res[7]) * 0.006f;
      static const float SPR[4] = {-1, 1, 0.6f, -0.6f};
      for (int k = 0; k < 4; k++) inc[k] = fminf(hzInc(g * OPL_MUL[s.res[k] & 15] * (1 + SPR[k] * h)), 0.45f * 4294967296.0f);
      opEnvRates();
      break;
    }
    case SNES: {
      const float hz = noteHz(pitch + punch * 36 * drop);
      // S-DSP: 14 bitars tonhöjd, högst fyra gånger samplingens takt vid 32 kHz
      float pt = roundf(paRate * hz / 261.6256f / 32000.0f * 4096.0f); pt = clampf(pt, 1, 16383);
      snRate = pt / 4096.0f * 32000.0f / sr;
      snMod = k01(s.ring) * 0.9f;                           // PMOD: tonhöjden moduleras i ljudfart
      inc[1] = hzInc(hz);
      eAmt = motion * 0.9f;
      const int edl = s.res[1] ? (s.res[1] > 15 ? 15 : s.res[1]) : 10;      // steg om 16 ms
      const int el = (int)(edl * 0.016f * sr * 0.5f); eLen = el < 64 ? 64 : el > SNES_ECHO ? SNES_ECHO : el;
      if (eW >= eLen) eW = 0;
      eFb = s.res[2] ? k01(s.res[2]) * 0.9f : 0.45f; eFir = s.res[3] & 3;
      break;
    }
    case PCE: {
      wtPos = clampf(tone * 7.99f, 0, 7);
      const float hz = noteHz(pitch + punch * 36 * drop);
      // 12-bitars period, 3,58 MHz genom 32 steg
      int per = (int)lroundf(3579545.0f / (32.0f * hz)); per = per < 1 ? 1 : per > 4095 ? 4095 : per;
      inc[0] = hzInc(3579545.0f / (32.0f * per));
      inc[1] = inc[0] * PCE_RATIO[(s.ring >> 4) & 7] * (1 + (s.ring & 15) * 0.0012f);
      fmIndex = motion * motion * 0.95f;                    // kanal 2 böjer kanal 1:s period (chippets LFO-läge)
      toneF = k01(s.res[0]); inc[2] = inc[0] * exp2f((4 + toneF * 22) / 1200.0f);
      noiseRate = 55930.0f / (1 + (1 - tone) * 30) * exp2f((pitch - 60 + punch * 36 * drop) / 24.0f) / sr;
      break;
    }
    case MDPSG: {
      const float hz = noteHz(pitch + motion * 0.8f * lfo + punch * 36 * drop);
      int per = (int)lroundf(3579545.0f / (hz * 32.0f)); per = per < 1 ? 1 : per > 1023 ? 1023 : per;
      const float q = fminf(3579545.0f / (32.0f * per), nyq);
      inc[0] = q / sr * 4294967296.0f;
      toneF = tone;
      noiseRate = q * 16.0f / sr * exp2f((tone - 0.5f) * 4);
      noiseShort = (s.wave % 3) == 2;
      inc[1] = inc[0] * exp2f((s.detune * 0.5f + 10) / 1200.0f);
      break;
    }
    case YM: {
      const float hz = noteHz(pitch + motion * 0.8f * lfo + punch * 36 * drop);
      int per = (int)lroundf(2000000.0f / (hz * 16.0f)); per = per < 1 ? 1 : per > 4095 ? 4095 : per;
      const float q = fminf(2000000.0f / (16.0f * per), nyq);
      inc[0] = q / sr * 4294967296.0f;
      toneF = tone;
      const int w = s.wave % 6;
      if (w == 0) inc[1] = inc[0] * (tone * 0.06f + 1.004f);
      if (w == 1 || w == 2) {
        int np = (int)lroundf(tone * -30 + 31 + (baseNote - 60) * -0.5f); np = np < 1 ? 1 : np > 31 ? 31 : np;
        noiseRate = 2000000.0f / (np * 16.0f) / sr;
      }
      if (w >= 3) incE = fminf(inc[0] * (w == 5 ? tone * 7 + 1 : 1), 0.45f * 4294967296.0f);
      break;
    }
    case PAULA: {
      const float hz = noteHz(pitch + punch * 24 * drop);
      if (pa) {
        int per = (int)lroundf(3546895.0f / (16574.0f * hz / pa->baseHz)); per = per < 60 ? 60 : per > 4000 ? 4000 : per;
        paRate = 3546895.0f / per / sr;
      }
      paLpCoef = 1.0f - expf(-27646.0f / sr);
      paLedG = tanf(PI * fminf(nyq, 3300.0f) / sr);
      break;
    }
  }
  if (fmode) {
    if (sidFilt) {
      // SID-filtret: 6581 har en böjd kurva, svagare resonans och mättar. 8580 är rent och linjärt.
      const float c = cutoff;
      float fc = sid6581 ? 150.0f + 24.0f * powf(600.0f, c) : 30.0f * powf(600.0f, c);
      if (sidCurve) {
        const uint16_t *q = SID_CURVE[sidCurve - 1]; const float p = c * 16; const int i = p >= 16 ? 15 : (int)p;
        fc = q[i] * powf((float)q[i + 1] / q[i], p - i);
      }
      fc = fminf(fc, 0.42f * sr);
      fg = tanf(PI * fc / sr);
      const float r = clamp01(k01(s.reso) + m.reso);
      fk = sid6581 ? 2.0f - 1.85f * r : 2.0f - 1.95f * r;
    } else {
      float fc = fminf(30.0f * powf(600.0f, cutoff), 0.42f * sr);
      fg = tanf(PI * fc / sr);
      const float r = clamp01(k01(s.reso) + m.reso);
      fk = 2.0f - 1.95f * r;
      if (fmode >= F_MS20LP) {
        fa1 = fg / (fg + 1.0f);
        kres = fmaxf(0.01f, powf(r, 0.7f) * 2.2f + 0.02f);
        kdrv = 1.0f / ((kres * fa1) * fa1 + 1.0f - kres * fa1);
      }
    }
  }
}

inline float sinT(uint32_t phase, float mod) { return gT.sine[((phase >> 22) + (int)(mod * 163.0f)) & 1023]; }

float Voice::osc(const Sound &s, const TrackExt &x, const Project &p) {
  float v = 0;
  const float k = 1.0f / 4294967296.0f;
  switch (s.chip) {
    case PULSE: {
      const float t = ph[0] * k, dt = inc[0] * k;
      v = (t < duty ? 1.0f : -1.0f) + polyBlep(t, dt);
      float t2 = t - duty; if (t2 < 0) t2 += 1;
      v -= polyBlep(t2, dt);
      ph[0] += (uint32_t)inc[0];
      if (s.detune) {
        const float u = ph[1] * k, du = inc[1] * k;
        float w = (u < duty ? 1.0f : -1.0f) + polyBlep(u, du);
        float u2 = u - duty; if (u2 < 0) u2 += 1;
        w -= polyBlep(u2, du);
        ph[1] += (uint32_t)inc[1];
        if (real) { const float L = roundf(env * vel * 15); v = 0.6f * nesPulse(L * (v + w + 2) * 0.5f); }
        else v = 0.6f * (v + w);
      } else if (real) { const float L = roundf(env * vel * 15); v = nesPulse(L * (v + 1) * 0.5f); }
      break;
    }
    case TRI: {
      if (real) {
        // ingen volym i triangeln: den spelar fullt eller står still på sitt steg
        const int i = ph[0] >> 27;
        v = nesTnd((float)(i < 16 ? 15 - i : i - 16), 8227.0f, 0.24638f);
        if (env > 0.02f) ph[0] += (uint32_t)inc[0];
        break;
      }
      const int i = ph[0] >> 27;
      v = clampf(((i < 16 ? 15 - i : i - 16) / 7.5f - 1.0f) * toneF, -1, 1);
      ph[0] += (uint32_t)inc[0];
      break;
    }
    case NOISE:
      noiseAcc += noiseRate;
      while (noiseAcc >= 1) {
        noiseAcc -= 1;
        const int fb = ((lfsr ^ (lfsr >> (noiseShort ? 6 : 1))) & 1);
        lfsr = (lfsr >> 1) | (fb << 14);
        noiseOut = (lfsr & 2) ? -1.0f : 1.0f;
      }
      v = real ? nesTnd(noiseOut > 0 ? roundf(env * vel * 15) : 0, 12241.0f, 0.17444f) : noiseOut;
      break;
    case WAVE: {
      const int w = (int)(toneF * 7.99f) & 7;
      if (real) {
        // vågkanalen har bara fyra volymer: 100, 50, 25 och 0 % (bitarna skiftas)
        const float l = env * vel; const int sh = l >= 0.75f ? 0 : l >= 0.375f ? 1 : l >= 0.125f ? 2 : 4;
        const int smp = (p.gbWave[w][ph[0] >> 27] & 15) >> sh;
        const float in = smp / 7.5f;
        const float o = in - gbCap; gbCap = in - o * gbCharge;
        v = o;
      } else v = p.gbWave[w][ph[0] >> 27] / 7.5f - 1.0f;
      ph[0] += (uint32_t)inc[0];
      break;
    }
    case SID: {
      const uint32_t old = ph[0], oldM = ph[1];
      const int wave = s.wave & 7, mode = x.sidMod;
      ph[0] += (uint32_t)inc[0];
      bool msbFlip = false;
      if (mode == 0) { if (s.ring) { msbFlip = (ph[1] & 0x80000000u) != 0; ph[1] += (uint32_t)inc[1]; } }
      else {
        ph[1] += (uint32_t)inc[1];
        if (ph[1] < oldM) ph[0] = (uint32_t)(((uint64_t)ph[1] * (uint64_t)(uint32_t)inc[0]) / (uint32_t)(inc[1] > 1 ? inc[1] : 1));
        if (mode == 2) msbFlip = (ph[1] & 0x80000000u) != 0;
      }
      // brus: SID:s 23-bitars skiftregister klockas av bit 19
      if ((old ^ ph[0]) & 0x08000000u && (ph[0] & 0x08000000u)) {
        const uint32_t b = ((sidLfsr >> 22) ^ (sidLfsr >> 17)) & 1;
        sidLfsr = ((sidLfsr << 1) | b) & 0x7FFFFF;
        const uint32_t r = sidLfsr;
        const int n8 = ((r >> 13) & 0x80) | ((r >> 12) & 0x40) | ((r >> 9) & 0x20) | ((r >> 7) & 0x10) | ((r >> 6) & 0x08) | ((r >> 3) & 0x04) | ((r >> 1) & 0x02) | (r & 0x01);
        sidNoise = n8 / 127.5f - 1.0f;
      }
      const uint32_t a = ph[0];
      const float t = a * k, dt = inc[0] * k;
      switch (wave) {
        case 0: { uint32_t q = a; if ((q & 0x80000000u) ^ (msbFlip ? 0x80000000u : 0)) q = ~q; v = ((q >> 19) & 0xFFF) / 2047.5f - 1.0f; break; }
        case 1: v = 2 * t - 1 - polyBlep(t, dt); break;
        case 2: { v = (t >= 1 - duty ? 1.0f : -1.0f); float t2 = t - (1 - duty); if (t2 < 0) t2 += 1; v += polyBlep(t2, dt) - polyBlep(t, dt); break; }
        case 3: v = sidNoise; break;
        default: {
          // kombinerade vågformer: bitarna AND:as som i chipet
          uint32_t q = a; if ((q & 0x80000000u) ^ (msbFlip ? 0x80000000u : 0)) q = ~q;
          const uint32_t tri = (q >> 19) & 0xFFF, saw = a >> 20, pw = (uint32_t)((1 - duty) * 4095);
          const uint32_t pul = saw >= pw ? 0xFFF : 0;
          uint32_t o = 0xFFF;
          if (wave == 4) o = saw & tri;
          if (wave == 5) o = pul & saw;
          if (wave == 6) o = pul & tri;
          if (wave == 7) o = pul & saw & tri;
          v = (o / 2047.5f - 1.0f) * (sid6581 ? 0.75f : 1.0f);
          break;
        }
      }
      if (msbFlip && wave != 0 && wave < 4) v = -v;
      // likströmsspärr: de kombinerade vågformerna ligger mest under noll
      dcX = v - dcIn + dcX * 0.9987f; dcIn = v; v = wave >= 4 ? dcX : v;
      break;
    }
    case WT: {
      const int bank = (s.wave & 1) * 8;
      const int a = (int)wtPos, b = a < 7 ? a + 1 : 7;
      const float f = wtPos - a;
      float va, vb;
      if (wtLevel < 0) {
        const uint32_t ip = ph[0] >> 26; const float xx = (ph[0] & 0x3FFFFFFu) * (1.0f / 67108864.0f);
        const int j = (ip + 1) & 63;
        va = gT.wt[bank + a][ip] + (gT.wt[bank + a][j] - gT.wt[bank + a][ip]) * xx;
        vb = gT.wt[bank + b][ip] + (gT.wt[bank + b][j] - gT.wt[bank + b][ip]) * xx;
      } else {
        const int l0 = (int)wtLevel, l1 = l0 < 5 ? l0 + 1 : 5; const float lf = wtLevel - l0;
        const uint32_t ip = ph[0] >> 24; const float xx = (ph[0] & 0xFFFFFFu) * (1.0f / 16777216.0f);
        const int j = (ip + 1) & 255;
        auto rd = [&](int w, int l) { const float *t = gT.wtMip[w][l]; return t[ip] + (t[j] - t[ip]) * xx; };
        va = rd(bank + a, l0) + (rd(bank + a, l1) - rd(bank + a, l0)) * lf;
        vb = rd(bank + b, l0) + (rd(bank + b, l1) - rd(bank + b, l0)) * lf;
      }
      v = va + (vb - va) * f;
      ph[0] += (uint32_t)inc[0];
      break;
    }
    case FM: {
      // två gånger översampling mot vikning vid stort index
      const float fb = k01(s.ring) * 1.5f;
      float acc = 0;
      for (int o = 0; o < 2; o++) {
        const float mm = sinT(ph[1], fb * fmFb);
        fmFb = mm;
        acc += sinT(ph[0], fmIndex * mm);
        ph[0] += (uint32_t)(inc[0] * 0.5f); ph[1] += (uint32_t)(inc[1] * 0.5f);
      }
      v = acc * 0.5f;
      break;
    }
    case SAMPLE:
      if (!smpData) break;
      smpAcc += smpRate;
      while (smpAcc >= 1) {
        smpAcc -= 1;
        if (smpBit >= smpEnd) {
          if (smpLoop) smpBit = smpStartBit;
          else { kill(); return 0; }
        }
        const int bit = (smpData[smpBit >> 3] >> (smpBit & 7)) & 1;
        smpLevel += bit ? 2 : -2;
        smpLevel = smpLevel < 0 ? 0 : smpLevel > 127 ? 127 : smpLevel;
        smpBit++;
      }
      v = real ? nesTnd((float)smpLevel, 22638.0f, 0.57414f) : (smpLevel - 64) / 64.0f;
      break;
    case MDFM: {
      const float t = fmIndex, l1 = opLvl[0], l2 = opLvl[1], l3 = opLvl[2], fbA = k01(s.ring) * 1.5f;
      const float E0 = opE[0], E1 = opE[1], E2 = opE[2], E3 = opE[3];
      const int alg = s.wave & 7;
      float acc = 0;
      for (int o = 0; o < 2; o++) {
        const float o1 = sinT(ph[0], fbA * (fmFb + fmFb2) * 0.5f) * E0;
        fmFb2 = fmFb; fmFb = o1;
        float o2, o3, o4, out;
        switch (alg) {
          case 0: o2 = sinT(ph[1], t * l1 * o1) * E1; o3 = sinT(ph[2], t * l2 * o2) * E2; o4 = sinT(ph[3], t * l3 * o3) * E3; out = o4; break;
          case 1: o2 = sinT(ph[1], 0) * E1; o3 = sinT(ph[2], t * (o1 * l1 + l2 * o2)) * E2; o4 = sinT(ph[3], t * l3 * o3) * E3; out = o4; break;
          case 2: o2 = sinT(ph[1], 0) * E1; o3 = sinT(ph[2], t * l2 * o2) * E2; o4 = sinT(ph[3], t * (o1 * l1 + l3 * o3)) * E3; out = o4; break;
          case 3: o2 = sinT(ph[1], t * l1 * o1) * E1; o3 = sinT(ph[2], 0) * E2; o4 = sinT(ph[3], t * (o2 * l2 + l3 * o3)) * E3; out = o4; break;
          case 4: o2 = sinT(ph[1], t * l1 * o1) * E1; o3 = sinT(ph[2], 0) * E2; o4 = sinT(ph[3], t * l3 * o3) * E3; out = (o2 * l2 + o4) / (l2 + 1); break;
          case 5: o2 = sinT(ph[1], t * l1 * o1) * E1; o3 = sinT(ph[2], t * l1 * o1) * E2; o4 = sinT(ph[3], t * l1 * o1) * E3; out = (o2 * l2 + l3 * o3 + o4) / (l2 + 1 + l3); break;
          case 6: o2 = sinT(ph[1], t * l1 * o1) * E1; o3 = sinT(ph[2], 0) * E2; o4 = sinT(ph[3], 0) * E3; out = (o2 * l2 + l3 * o3 + o4) / (l2 + 1 + l3); break;
          default: o2 = sinT(ph[1], 0) * E1; o3 = sinT(ph[2], 0) * E2; o4 = sinT(ph[3], 0) * E3; out = (o3 * l3 + o1 * l1 + l2 * o2 + o4) / (l1 + 1 + l2 + l3); break;
        }
        acc += out;
        for (int q = 0; q < 4; q++) ph[q] += (uint32_t)(inc[q] * 0.5f);
      }
      v = acc * 0.5f * mdAmp;
      break;
    }
    case OPL: {
      const float t = fmIndex, l1 = opLvl[0], l2 = opLvl[1], l3 = opLvl[2], fbA = k01(s.ring) * 2.2f;
      const float E0 = opE[0], E1 = opE[1], E2 = opE[2], E3 = opE[3];
      const float *W[4]; for (int q = 0; q < 4; q++) W[q] = gT.opl[(s.res[q] >> 4) & 7];
      auto op = [&](int q, float m) { return W[q][((ph[q] >> 22) + (int)(m * 163.0f)) & 1023]; };
      const int con = s.wave & 7;
      if (con >= 6) {
        // rytmläget: fasbitarna från två operatorer blandas med bruset, chippets egen virvel och cymbal
        const uint32_t n = oplNoise; oplNoise = (n >> 1) | ((((n >> 14) ^ n) & 1) << 22);
        const int nb = n & 1, hp = ph[0] >> 22, tp = ph[1] >> 22;
        const int rx = (((hp >> 2) ^ (hp >> 7)) | ((hp >> 3) ^ (tp >> 5)) | ((tp >> 3) ^ (tp >> 5))) & 1;
        const float mix = clamp01(t * 0.25f);
        if (con == 6) {
          const int b = (hp >> 8) & 1;
          const float sd = W[1][((b << 9) | ((b ^ nb) << 8)) & 1023];
          v = sd * (0.35f + 0.65f * mix) + W[0][hp & 1023] * (1 - 0.7f * mix) * E0; v *= 0.8f * E1;
        } else {
          const float hh = W[0][((rx << 9) | ((rx ^ nb) ? 0xD0 : 0x34)) & 1023], tc = W[1][((rx << 9) | 0x80) & 1023];
          v = (hh * (1 - mix) * E0 + tc * mix * E1);
        }
        for (int q = 0; q < 2; q++) ph[q] += (uint32_t)inc[q];
        break;
      }
      float acc = 0;
      for (int o = 0; o < 2; o++) {
        const float o1 = op(0, fbA * (fmFb + fmFb2) * 0.5f) * E0;
        fmFb2 = fmFb; fmFb = o1;
        float o2, o3, o4, out;
        switch (con) {
          case 0: out = op(1, t * l1 * o1) * E1; break;
          case 1: out = (o1 * l1 + op(1, 0) * E1) / (l1 + 1); break;
          case 2: o2 = op(1, t * l1 * o1) * E1; o3 = op(2, t * l2 * o2) * E2; out = op(3, t * l3 * o3) * E3; break;
          case 3: o2 = op(1, t * l1 * o1) * E1; o3 = op(2, 0) * E2; o4 = op(3, t * l3 * o3) * E3; out = (o2 * l2 + o4) / (l2 + 1); break;
          case 4: o2 = op(1, 0) * E1; o3 = op(2, t * l2 * o2) * E2; o4 = op(3, t * l3 * o3) * E3; out = (o1 * l1 + o4) / (l1 + 1); break;
          default: o2 = op(1, 0) * E1; o3 = op(2, t * l2 * o2) * E2; o4 = op(3, 0) * E3; out = (o1 * l1 + o3 * l3 + o4) / (l1 + l3 + 1); break;
        }
        acc += out;
        for (int q = 0; q < 4; q++) ph[q] += (uint32_t)(inc[q] * 0.5f);
      }
      v = acc * 0.5f;
      break;
    }
    case SNES: {
      if (!brr && !pa) break;
      const int i = (int)(snPos * 256) & 255;
      v = gT.gauss[255 - i] * snH[0] + gT.gauss[511 - i] * snH[1] + gT.gauss[256 + i] * snH[2] + gT.gauss[i] * snH[3];
      float r = snRate;
      if (snMod > 0) { r *= 1 + snMod * sinT(ph[1], 0); ph[1] += (uint32_t)inc[1]; }
      snPos += r;
      while (snPos >= 1) { snPos -= 1; snH[0] = snH[1]; snH[1] = snH[2]; snH[2] = snH[3]; snH[3] = snesNext(); }
      if (snEnd && ++snTail > 64) { kill(); snTail = 0; return 0; }
      break;
    }
    case PCE: {
      if ((s.wave & 3) == 3) {
        noiseAcc += noiseRate;
        while (noiseAcc >= 1) { noiseAcc -= 1; const uint32_t q = lfsr, b = (q ^ (q >> 1) ^ (q >> 11) ^ (q >> 12) ^ (q >> 17)) & 1; lfsr = (q >> 1) | (b << 17); noiseOut = (lfsr & 1) ? 1.0f : -1.0f; }
        v = noiseOut; break;
      }
      const int w = (int)wtPos, bank = s.wave & 3;
      auto rd = [&](uint32_t a) { return bank == 0 ? p.gbWave[w][a >> 27] / 7.5f - 1.0f : gT.pce[(bank - 1) * 8 + w][a >> 27]; };
      v = rd(ph[0]);
      float i0 = inc[0];
      if (fmIndex > 0.0005f) { i0 /= 1 - fmIndex * gT.pce[0][ph[1] >> 27]; ph[1] += (uint32_t)inc[1]; }
      ph[0] += (uint32_t)fminf(i0, 0.45f * 4294967296.0f);
      if (toneF > 0.005f) { v = (v + rd(ph[2]) * (0.5f + 0.5f * toneF)) * 0.72f; ph[2] += (uint32_t)inc[2]; }
      break;
    }
    case MDPSG: {
      if (s.wave % 3 == 0) {
        const float t = ph[0] * k, dt = inc[0] * k;
        v = (t < 0.5f ? 1.0f : -1.0f) + polyBlep(t, dt);
        float t2 = t - 0.5f; if (t2 < 0) t2 += 1;
        v -= polyBlep(t2, dt);
        ph[0] += (uint32_t)inc[0];
        if (toneF > 0.02f) {
          const float u = ph[1] * k;
          v = ((u < 0.5f ? 1.0f : -1.0f) * toneF + v) / (toneF + 1);
          ph[1] += (uint32_t)inc[1];
        }
      } else {
        noiseAcc += noiseRate;
        while (noiseAcc >= 1) {
          noiseAcc -= 1;
          const uint32_t fb = noiseShort ? ((lfsr ^ (lfsr >> 3)) & 1) : (lfsr & 1);
          lfsr = (fb << 15) | ((lfsr >> 1) & 0x7FFF);
          noiseOut = (lfsr & 1) ? 1.0f : -1.0f;
        }
        v = noiseOut;
      }
      break;
    }
    case YM: {
      const int w = s.wave % 6;
      if (w == 1 || w == 2) {
        noiseAcc += noiseRate;
        while (noiseAcc >= 1) { noiseAcc -= 1; const uint32_t q = lfsr; lfsr = ((((q >> 3) ^ q) << 16) & 0x10000) | (q >> 1); noiseOut = (q & 2) ? 1.0f : 0.0f; }
      }
      float t = 0;
      const float sq = (int32_t)ph[0] >= 0 ? 1.0f : 0.0f;
      switch (w) {
        case 0: t = sq; if (toneF > 0.02f) { if ((int32_t)ph[1] < 0) t = 0; ph[1] += (uint32_t)inc[1]; } break;
        case 1: t = noiseOut * sq; break;
        case 2: t = noiseOut; break;
        case 3: t = gT.ymEnv[phE >> 27]; if (toneF > 0.02f) t *= sq ? 1.0f : 1 - toneF; break;
        case 4: { const int e = phE >> 26; t = gT.ymEnv[(int32_t)phE < 0 ? (e ^ 63) : e]; if (toneF > 0.02f) t *= sq ? 1.0f : 1 - toneF; break; }
        case 5: t = gT.ymEnv[phE >> 27]; if (toneF > 0.02f) t *= sq ? 1.0f : 1 - toneF; break;
      }
      const uint32_t old = ph[0];
      ph[0] += (uint32_t)inc[0];
      if (w >= 3) { phE += (uint32_t)incE; if (w == 5 && ph[0] < old) phE = 0; }
      v = w >= 3 ? 3.0f * (t - gT.ymDc) : 2.0f * (t - 0.5f);
      break;
    }
    case PAULA: {
      if (!pa) break;
      const uint32_t end = pa->loopLen ? pa->loopStart + pa->loopLen : pa->len;
      uint32_t i = (uint32_t)paPos;
      if (i >= end) {
        if (pa->loopLen) { paPos -= pa->loopLen; i = (uint32_t)paPos; }
        else if (paLoopWhole) { paPos -= pa->len; i = (uint32_t)paPos; }
        else { kill(); return 0; }
      }
      v = pa->data[i] * (1.0f / 128.0f);
      paPos += paRate;
      if (s.stepped) {
        paLp += (v - paLp) * paLpCoef; v = paLp;
      }
      if (s.res[1]) {
        const float g = paLedG, a1 = 1.0f / (g * (g + 1.414f) + 1.0f);
        const float v3 = v - paL2, v1 = a1 * paL1 + g * a1 * v3, v2 = paL2 + g * v1;
        paL1 = 2 * v1 - paL1; paL2 = 2 * v2 - paL2; v = v2;
      }
      break;
    }
  }
  // likriktade vågor och smala pulser har likström: bort med den så att tonen inte dunkar
  if (s.chip == OPL || s.chip == PCE) { const float y = v - dcIn + 0.9985f * dcX; dcIn = v; dcX = y; v = y; }
  return v;
}

// nästa sampel ur BRR-strömmen (eller ett eget fack). Blocken avkodas med chippets fyra prediktorer
float Voice::snesNext() {
  if (snEnd) return 0;
  if (pa) {
    if (paPos >= pa->len) { if (paLoopWhole) paPos = 0; else { snEnd = true; snTail = 0; return 0; } }
    const float o = pa->data[(uint32_t)paPos] * (1.0f / 128.0f); paPos += 1; return o;
  }
  if (!brr) return 0;
  if (brrN >= 16) {
    if (brrPos >= brrBlocks) { if (brrLoop >= 0) brrPos = brrLoop; else { snEnd = true; snTail = 0; return 0; } }
    const uint8_t *b = brr + brrPos++ * 9; const int sh = b[0] >> 4, f = (b[0] >> 2) & 3;
    int p1 = brrP1, p2 = brrP2;
    for (int i = 0; i < 16; i++) {
      int n = (i & 1) ? b[1 + (i >> 1)] & 15 : b[1 + (i >> 1)] >> 4; if (n > 7) n -= 16;
      int q = (n * (1 << sh)) >> 1;
      if (f == 1) q += p1 + (-p1 >> 4);
      else if (f == 2) q += p1 * 2 + ((-p1 * 3) >> 5) - p2 + (p2 >> 4);
      else if (f == 3) q += p1 * 2 + ((-p1 * 13) >> 6) - p2 + ((p2 * 3) >> 4);
      q = q < -16384 ? -16384 : q > 16383 ? 16383 : q;
      p2 = p1; p1 = q; brrBuf[i] = (int16_t)q;
    }
    brrP1 = p1; brrP2 = p2; brrN = 0;
  }
  return brrBuf[brrN++] * (1.0f / 16384.0f);
}

// ekot: halva takten, FIR i återkopplingen så att varje studs blir mörkare (eller ljusare)
float Voice::snesEcho(float in) {
  eAcc += in;
  if (ePhase ^= 1) return eOutP = 0.5f * (eOutP + eOut);
  eH[eHp] = eBuf[eW] * (1.0f / 16384.0f);
  const float *c = SNES_FIR[eFir]; float o = 0;
  for (int i = 0; i < 8; i++) o += c[i] * eH[(eHp - i) & 7];
  o *= 1.0f / 128.0f; eHp = (eHp + 1) & 7;
  const float w = clampf(eAcc * 0.5f * eAmt + o * eFb, -1.9f, 1.9f);
  eBuf[eW] = (int16_t)(w * 16384.0f); if (++eW >= eLen) eW = 0;
  if (fabsf(w) > 0.0006f) eLeft = (int)(sr2 * 0.3f); else if (eLeft > 0) eLeft--;
  eAcc = 0; eOutP = eOut; eOut = o;
  return eOutP;
}

float Voice::render(const Sound &s, const TrackExt &x, const Project &p) {
  float o = active ? dry(s, x, p) : 0;
  if (s.chip == SNES && eBuf) {
    if (eAmt > 0.001f || eLeft > 0) o += snesEcho(o);
    const float a = fabsf(o); if (a > peak) peak = a;
  } else if (eLeft > 0) { eLeft = 0; memset(eBuf, 0, sizeof(int16_t) * SNES_ECHO); }
  return o;
}

float Voice::dry(const Sound &s, const TrackExt &x, const Project &p) {
  if (!active) return 0;
  if (real && s.chip == SID) {
    // SID: linjär attack, decay och release som går långsammare ju lägre nivån är, 8-bitars nivå och 16 sustain-steg
    const float sus = roundf(sustain * 15) / 15.0f;
    const float lv = env, div = lv > 93 / 255.0f ? 1 : lv > 54 / 255.0f ? 2 : lv > 26 / 255.0f ? 4 : lv > 14 / 255.0f ? 8 : lv > 6 / 255.0f ? 16 : 30;
    if (!gate) { env -= sidR / div; if (env <= 0) { kill(); return 0; } }
    else if (sidStage == 1) { env += sidA; if (env >= 1) { env = 1; sidStage = 2; } }
    else { env -= sidD / div; if (env < sus) env = sus; }
    stage = gate ? 2 : 4;
  } else if (real && (s.chip == MDFM || s.chip == OPL)) {
    // varje operator för sig. Rösten tystnar när alla operatorer är nere
    bool alive = false;
    for (int q = 0; q < 4; q++) {
      float &a = opAtt[q];
      if (!gate) a += opRelRate;
      else if (sidStage == 1) { a -= (a + 0.5f) * opAttack; if (a <= 0.01f) a = 0; }
      else if (a < opSusAtt[q]) { a += opDecRate[q]; if (a > opSusAtt[q]) a = opSusAtt[q]; }
      if (a > 96) a = 96;
      opE[q] = a >= 96 ? 0 : expf(-a * 0.115129f);
      alive = alive || a < 90;
    }
    if (gate && sidStage == 1) { bool up = true; for (int q = 0; q < 4; q++) up = up && opAtt[q] <= 0.01f; if (up) sidStage = 2; }
    stage = gate ? 2 : 4;
    if (!alive && sidStage != 1) { kill(); return 0; }
    env = 1;
  } else switch (stage) {
    case 1: env += attackRate; if (env >= 1) { env = 1; stage = 2; } break;
    case 2: env += (sustain - env) * decayCoef; if (sustain <= 0.0001f && env < 0.0005f) { kill(); return 0; } if (fabsf(env - sustain) < 0.001f) stage = 3; break;
    case 3: env = sustain; break;
    case 4: env -= env * releaseCoef; if (env < 0.0005f) { kill(); return 0; } break;
  }
  float v = osc(s, x, p);
  if (!active) return 0;
  // chipens volymsteg
  float e = env;
  if (real) {
    if (nesChip(s.chip) || s.chip == WAVE) e = 1;          // volymen sitter redan i chippets egna nivåer
    if (nesChip(s.chip)) {
      // Famicoms utgång: högpass cirka 37 Hz och lågpass 14 kHz tar bort likströmmen från de enkelriktade nivåerna
      const float y1 = nesHpA * (nesHp1 + v - nesHp1x); nesHp1x = v; nesHp1 = y1;
      nesLp += (y1 - nesLp) * nesLpA; v = nesLp * 2.0f;
    }
    if (s.chip == SID && sid6581) {
      // 6581: vågformens likström följer envelopen och ger det typiska dunket
      const float d = (v + 0.35f) * e;
      sidDcX = d - sidDcIn + sidDcX * 0.9993f; sidDcIn = d;
      v = sidDcX; e = 1;
    }
  }
  switch (s.chip) {
    case MDFM: break;
    case OPL: { if (!real && s.stepped) { const int q = (int)lroundf(log10f(e > 1e-4f ? e : 1e-4f) * -20.0f / 0.75f); e = q >= 64 ? 0 : expf(-q * 0.75f / 20.0f * 2.302585f); } break; }
    case SNES: break;
    case PCE: if (s.stepped) { const int q = (int)lroundf(log10f(e > 1e-4f ? e : 1e-4f) * -20.0f / 1.5f); e = q >= 31 ? 0 : expf(-q * 1.5f / 20.0f * 2.302585f); } break;
    case MDPSG: if (e > 0.0001f) { const int q = (int)lroundf(log10f(e) * -20.0f * 0.5f); e = q > 14 ? 0 : expf(-q * 2 / 20.0f * 2.302585f); } else e = 0; break;
    case YM: if (e > 0.0001f) { const int q = (int)lroundf(log10f(e) * -20.0f / 3.0f); e = q > 14 ? 0 : expf(-q * 3.0f / 20.0f * 2.302585f); } else e = 0; break;
    case PAULA: if (s.stepped) e = (int)(e * 64 + 0.5f) / 64.0f; break;
    default: if (s.stepped) e = (int)(e * 15.0f + 0.5f) / 15.0f; break;
  }
  if (fmode) {
    if (sidFilt) {
      const float in = sid6581 ? sat(v * 1.3f) : v;
      const float a1 = 1.0f / (1.0f + fg * (fg + fk));
      const float v3 = in - ic2, v1 = a1 * ic1 + fg * a1 * v3, v2 = ic2 + fg * v1;
      ic1 = 2 * v1 - ic1; ic2 = 2 * v2 - ic2;
      if (sid6581) ic1 = sat(ic1 * 0.5f) * 2.0f;
      float o = fmode == F_LP ? v2 : fmode == F_BP ? v1 : in - fk * v1 - v2;
      if (sid6581) o = o * 0.97f + in * 0.03f;
      v = o;
    } else if (fmode >= F_MS20LP) {
      // Korg 35 (MS-20)
      float st3[3] = {k1, k2, k3};
      v = korg35(v, st3, fa1, fg, kres, kdrv, fmode == F_MS20HP);
      k1 = st3[0]; k2 = st3[1]; k3 = st3[2];
    } else {
      const float a1 = 1.0f / (1.0f + fg * (fg + fk));
      const float v3 = v - ic2, v1 = a1 * ic1 + fg * a1 * v3, v2 = ic2 + fg * v1;
      ic1 = 2 * v1 - ic1; ic2 = 2 * v2 - ic2;
      v = fmode == F_LP ? v2 : fmode == F_BP ? v1 * fk : v - fk * v1 - v2;
    }
  }
  if (s.drive) { v *= 1 + k01(s.drive) * 6; v = v / (1 + fabsf(v)) * 1.4f; }
  if (s.crush) {
    if (++crushCount >= (s.crush >> 4) + 1) { crushCount = 0; const float lv = (1 - k01(s.crush)) * 30 + 2; crushHold = roundf(v * lv) / lv; }
    v = crushHold;
  }
  if (s.chip == MDFM && (s.stepped || real)) v = (v >= 0 ? 0.0035f : -0.0035f) + roundf(v * 255.0f) / 255.0f;
  const float o = v * e * ((real && (nesChip(s.chip) || s.chip == WAVE)) ? 1.0f : vel) * gain * CHIP_GAIN[s.chip % NUM_CHIPS];
  const float a = fabsf(o);
  if (a > peak) peak = a;
  return o;
}

}  // namespace cs
