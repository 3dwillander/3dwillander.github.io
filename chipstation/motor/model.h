// model.h - Chipstationens projekt: samma bytes på Teensyn, på SD-kortet och i webben.
// Layouten är låst (webbsidan kontrollerar den vid start). Nytt läggs bara till i slutet.
#pragma once
#include <stdint.h>
#include <string.h>

namespace cs {

constexpr int TRACKS = 8, STEPS = 64, CLIPS = 16, SONG_MAX = 64, GBWAVES = 8, SUBS = 12;
constexpr uint8_t NO_LOCK = 255;

enum Chip : uint8_t { PULSE, TRI, NOISE, WAVE, SID, WT, FM, SAMPLE, MDFM, MDPSG, YM, PAULA, OPL, SNES, PCE, NUM_CHIPS };
enum Knob { K_TONE, K_LENGTH, K_MOTION, K_PUNCH };
enum Filter : uint8_t { F_OFF, F_LP, F_BP, F_HP, F_MS20LP, F_MS20HP };

struct Sound {
  uint8_t chip, wave;
  uint8_t k[4];                 // Färg, Längd, Rörelse, Smäll
  uint8_t attack, sustain, release;
  uint8_t cutoff, reso, filter;
  uint8_t arp, arpRate;
  uint8_t vibDepth, lfoRate;
  uint8_t glide, ring;
  int8_t octave, detune;
  uint8_t crush, level, stepped, drive;
  uint8_t res[8];               // MD FM: MUL op1-4, nivå op1-3, detune · Amiga: loop, LED-filter
                                // OPL: MUL + våg*16 op1-4, nivå op1-3, detune · SNES: loop, ekotid, återkoppling, ekofilter · PC Engine: kanal 2, FM-takt
};
static_assert(sizeof(Sound) == 32, "Sound");

enum StepFlag : uint8_t { SF_RATCHET = 0x07, SF_SLIDE = 0x10, SF_ACCENT = 0x20 };
struct Step {
  uint8_t note, vel, len, prob, flags;
  int8_t micro;
  uint8_t lock[4];
};
static_assert(sizeof(Step) == 10, "Step");

struct Clip { uint8_t length, rate, reserved[2]; Step step[STEPS]; };
static_assert(sizeof(Clip) == 644, "Clip");

struct Track {
  Sound sound;
  char name[12];
  uint8_t volume, pan, delay, reverb, mute, clip;
  int8_t filter;                // spårets filter: <0 lågpass, >0 högpass
  uint8_t filterRes;
  Clip clips[CLIPS];
};
static_assert(sizeof(Track) == 10356, "Track");

struct SongEntry { uint8_t pattern, bars, mutes, reserved; };

// Scen A/B: värde + 1 (0 = följer spåret)
constexpr int SCN = 62, SCT = 7;
enum SceneTrack { SC_VOL, SC_DELAY, SC_REVERB, SC_FILTER, SC_RES, SC_DRIVE, SC_FENV };
enum SceneGlobal { SG_DFB = 56, SG_RSIZE, SG_CRUSH, SG_DJ, SG_VOL };

// Nytt i v3: modulering, sidokedja, stereo och chipval. 0 betyder alltid "som förut".
enum LfoShape : uint8_t { LS_TRI, LS_SINE, LS_SAWDN, LS_SAWUP, LS_SQUARE, LS_SH, LS_SMOOTH, NUM_LS };
enum ModDest : uint8_t { MD_NONE, MD_PITCH, MD_CUTOFF, MD_TONE, MD_MOTION, MD_VOLUME, MD_PAN, MD_RESO, MD_PUNCH,
                         MD_DRIVE, MD_DELAY, MD_REVERB, MD_TFILTER, NUM_MD };
struct Lfo { uint8_t shape, rate; int8_t depth; uint8_t dest, sync, retrig; };
struct TrackExt {
  Lfo lfo[2];                   // 12
  uint8_t envAttack, envDecay; int8_t envDepth; uint8_t envDest;   // 16
  uint8_t duck;                 // hur mycket spåret pumpar av kicken
  uint8_t width;                // stereobredd
  uint8_t sidModel;             // 0 = som förut, 1 = 6581, 2 = 8580, 3-8 = sex uppmätta 6581 (mörk till ljus)
  uint8_t mdAms, mdPms, mdSsg;  // YM2612: LFO till volym/tonhöjd, SSG-EG
  uint8_t sidMod;               // 0 ring, 1 sync, 2 ring + sync
  uint8_t real;                 // 1 = som originalchippet (NES, Game Boy, SID, Mega Drive FM, OPL)
  uint8_t opDecay[4];           // Mega Drive i äkta läge: varje operators decay, 0 = som huvud-envelopen
  uint8_t opSus[4];             // och sustain, 0 = som huvud-envelopen
};
static_assert(sizeof(TrackExt) == 32, "TrackExt");
struct GlobalExt {
  uint8_t duckSrc;              // spåret som pumpar (0 = spår 1)
  uint8_t duckRelease;          // 0 = standard
  uint8_t limiterOff;
  uint8_t reverbType;           // 0 = ny (FDN), 1 = klassisk, 2 = PlayStation
  uint8_t delayMode;            // 0 ping-pong, 1 stereo, 2 mono
  uint8_t mdLfo;                // YM2612-LFO 0 av, 1-8
  uint8_t width;                // 0 = normal
  uint8_t reverbPre;            // fördröjning in i hallen
  uint8_t loop[16];             // LYSSNA-slingan: halvtoner + 64 från grundtonen, 0 = paus
  uint8_t loopLen;              // 0 = 16 steg
  uint8_t cueLevel;             // hörlurarna, 0 = standard
  uint8_t cueMix;               // hur mycket av mixen i hörlurarna, 0 = hälften
  uint8_t riseChord;            // RYTM -> TON: 0 = dur eller moll efter skalan, 1-7 = RISE_CHORD
  uint8_t riseTime;             // 0 = 2 takter, 1-5 = halv, 1, 2, 4, 8 takter
  uint8_t riseDir;              // 0 upp, 1 ner, 2 fram och tillbaka
  uint8_t riseLevel, riseTone;  // 0 = standard
};
static_assert(sizeof(GlobalExt) == 32, "GlobalExt");

struct Project {
  char magic[4];                // "CHS2"
  uint8_t version, tempo, swing, scale, root, volume;
  uint8_t delayTime, delayFb, reverbSize, reverbDamp, crush, djFilter;
  uint8_t songLen, songLoop, pattern, ms20Tracks, ms20Dj;
  uint8_t stickMap[8], stickFmt, reserved[2];
  Track track[TRACKS];
  SongEntry song[SONG_MAX];
  uint8_t gbWave[GBWAVES][32];
  uint8_t drive[TRACKS], fenv[TRACKS];
  uint8_t scene[2][SCN];
  uint8_t xfade, xpad[3];
  TrackExt tx[TRACKS];
  GlobalExt gx;
};
static_assert(sizeof(Project) == 83824, "Project");
static_assert(__builtin_offsetof(Project, track) == 32, "track");
static_assert(__builtin_offsetof(Project, song) == 82880, "song");
static_assert(__builtin_offsetof(Project, gbWave) == 83136, "gb");
static_assert(__builtin_offsetof(Project, drive) == 83392, "drive");
static_assert(__builtin_offsetof(Project, scene) == 83408, "scene");
static_assert(__builtin_offsetof(Project, xfade) == 83532, "xfade");
static_assert(__builtin_offsetof(Project, tx) == 83536, "tx");

struct Status {
  uint8_t playing, arrRec, pattern, queued, songPos, perf, tempo, bar;
  uint16_t step;
  uint8_t song, songBar, songLen, frac;   // frac: läget i steget, tiondels tick (0-239, 24 tick = två steg)
  uint8_t pos[TRACKS], level[TRACKS], note[TRACKS];
  uint8_t mutes, solo;
};
static_assert(sizeof(Status) == 40, "Status");

inline void clearStep(Step &s) { memset(&s, 0, sizeof s); s.vel = 100; s.len = 2; s.prob = 100; memset(s.lock, NO_LOCK, 4); }

}  // namespace cs
