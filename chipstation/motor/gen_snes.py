# Syntar SNES-chippets 16 egna instrument och kodar dem som BRR (9 byte per 16 sampel, som i SPC700/S-DSP).
# Kräver numpy. Körs bara när ljuden ska göras om: resultatet ligger i data/snes.bin + data/snes.tab
import numpy as np
C4 = 261.6256
rng = np.random.default_rng(7)

def decode_block(hdr, nib, p1, p2):
    sh, f = hdr >> 4, (hdr >> 2) & 3; out = []
    for n in nib:
        s = ((n - 16 if n > 7 else n) << sh) >> 1
        if f == 1: s += p1 + (-p1 >> 4)
        elif f == 2: s += p1 * 2 + ((-p1 * 3) >> 5) - p2 + (p2 >> 4)
        elif f == 3: s += p1 * 2 + ((-p1 * 13) >> 6) - p2 + ((p2 * 3) >> 4)
        s = max(-16384, min(16383, s)); p2, p1 = p1, s; out.append(s)
    return out, p1, p2

def brr(x, loop):
    x = np.round(x * 15000).astype(int); n = (len(x) + 15) // 16; x = np.concatenate([x, np.zeros(n * 16 - len(x), int)])
    p1 = p2 = 0; o = bytearray()
    for b in range(n):
        tgt = x[b * 16:b * 16 + 16]; best = None
        for f in ((0,) if b == 0 or b * 16 == loop else (0, 1, 2, 3)):
            # uppskatta skiftet ur restsignalen
            a1, a2 = ((0, 0), (15 / 16, 0), (61 / 32, -15 / 16), (115 / 64, -13 / 16))[f]
            h1 = np.concatenate([[p1], tgt[:-1]]); h2 = np.concatenate([[p2, p1], tgt[:-2]])
            r = np.abs(tgt - a1 * h1 - a2 * h2).max()
            s0 = int(np.clip(np.ceil(np.log2(max(r, 1) / 3.5)), 0, 12))
            for sh in range(max(0, s0 - 1), min(12, s0 + 1) + 1):
                q1, q2, err, nib = p1, p2, 0, []
                for t in tgt:
                    t = int(t)
                    pr = 0 if f == 0 else q1 + (-q1 >> 4) if f == 1 else q1 * 2 + ((-q1 * 3) >> 5) - q2 + (q2 >> 4) if f == 2 else q1 * 2 + ((-q1 * 13) >> 6) - q2 + ((q2 * 3) >> 4)
                    k = int(np.floor((t - pr) * 2 / (1 << sh) + 0.5)); k = -8 if k < -8 else 7 if k > 7 else k
                    s = pr + ((k << sh) >> 1); s = -16384 if s < -16384 else 16383 if s > 16383 else s
                    err += (t - s) ** 2; q2, q1 = q1, s; nib.append(k & 15)
                if best is None or err < best[0]: best = (err, f, sh, nib, q1, q2)
        _, f, sh, nib, p1, p2 = best
        o.append(sh << 4 | f << 2 | ((1 if b == n - 1 else 0) | (2 if loop is not None else 0)))
        o += bytes(nib[i] << 4 | nib[i + 1] for i in range(0, 16, 2))
    return bytes(o)

def norm(x, pk=0.95): return x / np.abs(x).max() * pk

def ens(P, L, amp, spread, lines=5, H=None):
    """Ensemble som är exakt periodisk över L sampel: varje överton är några linjer lite isär."""
    S = np.zeros(L // 2 + 1, complex); cyc = L // P; H = H or P // 2 - 2
    for h in range(1, H):
        c = h * cyc; w = max(0.0, spread * c)
        for k in range(lines):
            b = int(round(c + (rng.normal() * w if lines > 1 else 0)))
            if 0 < b < L // 2: S[b] += amp(h) * np.exp(2j * np.pi * rng.random())
    return np.fft.irfft(S, L) * L / 2

def noise_loop(L, f0, f1, rate):
    S = np.zeros(L // 2 + 1, complex); a, b = int(f0 * L / rate), min(int(f1 * L / rate), L // 2 - 1)
    S[a:b] = np.exp(2j * np.pi * rng.random(b - a)) * np.hanning(b - a); x = np.fft.irfft(S, L); return x / np.abs(x).max()

def harm(P, N, a0, a1, tau, H=None, f=1.0, ph=0.0):
    """Övertoner med egna decay ner till en nivå som ligger kvar (loopas sista perioden)."""
    t = np.arange(N); x = np.zeros(N); H = H or P // 2 - 2
    for h in range(1, H):
        e = a1(h) + (a0(h) - a1(h)) * np.exp(-t / tau(h)); x += e * np.sin(2 * np.pi * h * f * t / P + ph * h)
    return x

def struck(N, R, parts, click=0.0):
    t = np.arange(N) / R; x = sum(a * np.exp(-t / d) * np.sin(2 * np.pi * f * t) for f, a, d in parts)
    if click: x = x + click * rng.normal(size=N) * np.exp(-t / 0.002)
    return x * np.minimum(1, np.arange(N, 0, -1) / 400)

def form(f, F): return sum(g * np.exp(-((f - c) / w) ** 2) for c, w, g in F)
out = []   # namn, pcm, loopstart (None = ingen), sampeltakt vid C4
R4 = 128 * C4                            # period 128 på C4 ger 33,5 kHz
f4 = lambda h: h * C4
# 0 stråkar
x = ens(128, 16384, lambda h: h ** -0.95 * (0.5 + form(f4(h), [(500, 300, 1), (1400, 600, .8), (3200, 1200, .7)])) * np.exp(-h / 30), 0.0022, 6)
out.append(("Stråkar", norm(x), 0, R4))
# 1 kör
x = ens(128, 16384, lambda h: h ** -0.5 * (0.03 + form(f4(h), [(700, 170, 1), (1120, 200, .7), (2700, 350, .22), (3500, 400, .12)])), 0.0035, 6)
x = norm(x) + 0.035 * noise_loop(16384, 1500, 6000, R4); out.append(("Kör", norm(x), 0, R4))
# 2 flöjt (grundton C5)
L = 4096; base = ens(64, L, lambda h: {1: 1, 2: .32, 3: .14, 4: .05, 5: .03}.get(h, 0), 0, 1, 8)
base = norm(base) + 0.05 * noise_loop(L, 1500, 7000, R4)
A = 2048; t = np.arange(A); pre = np.tile(base, 1)[:A] * np.minimum(1, t / 900) + 0.5 * rng.normal(size=A) * np.exp(-t / 260) * np.minimum(1, t / 60) * 0.5
pre = pre * (1 - t / A) + base[(t - A) % L] * (t / A); out.append(("Flöjt", norm(np.concatenate([pre, base])), A, 64 * C4 * .5 * 1.0))
# 3 harpa
N = 15008; x = harm(128, N, lambda h: abs(np.sin(h * 0.9)) / h ** 0.8 * np.exp(-h / 22), lambda h: 0, lambda h: 7000 / (1 + h * .55), 50)
out.append(("Harpa", norm(x * np.minimum(1, np.arange(N, 0, -1) / 1500)), None, R4))
# 4 klockspel (C6)
N = 12000; f = 4 * C4; x = struck(N, R4, [(f, 1, .16), (f * 2.76, .5, .07), (f * 5.4, .3, .03), (f * 1.003, .5, .14)], .15); out.append(("Klockspel", norm(x), None, R4 / 4))
# 5 elpiano: FM 1:1 och 1:14-tine
N = 16000; t = np.arange(N); w = 2 * np.pi * t / 128
x = np.exp(-t / 9000) * np.sin(w + 1.5 * np.exp(-t / 3800) * np.sin(w)) + .28 * np.exp(-t / 1300) * np.sin(w + 1.2 * np.exp(-t / 900) * np.sin(14 * w))
out.append(("Elpiano", norm(x * np.minimum(1, np.arange(N, 0, -1) / 2000)), None, R4))
# 6 slapbas (C3)
N = 12288; R3 = 256 * C4 / 1.0
x = harm(256, N, lambda h: (1.2 if h < 4 else 1) * abs(np.sin(h * .55)) / h ** .55 * np.exp(-h / 26), lambda h: .35 * (h == 1) + .1 * (h == 2), lambda h: 3600 / (1 + h * .3), 70)
x[:700] += .5 * rng.normal(size=700) * np.exp(-np.arange(700) / 70); out.append(("Slapbas", norm(x), N - 256, 256 * C4 / 2 * 1.0 * 2 / 2 * 1.0))
# 7 synthbas: såg genom ett filter som stängs
N = 9216; t = np.arange(N); x = np.zeros(N); fc = 3 + 42 * np.exp(-t / 1500)
for h in range(1, 90): r = h / fc; x += np.sin(2 * np.pi * h * t / 256) / h / np.sqrt((1 - r * r) ** 2 + (r / 2.6) ** 2)
x = np.tanh(norm(x) * 1.8); cyc = x[-256:].copy(); x = np.concatenate([x, cyc]); out.append(("Synthbas", norm(x), N, 128 * C4))
# 8 brass
L = 8192; A = 4096; amp = lambda h: np.exp(-h / 9) * (1 if h > 1 else .7)
base = norm(ens(128, L, amp, .0012, 3)); t = np.arange(A); pre = np.zeros(A)
S = np.fft.rfft(base); cyc = L // 128
for i in range(8):
    M = S.copy(); M[int((2 + i * 5) * cyc):] = 0; y = np.fft.irfft(M, L); w = np.clip(1 - np.abs(t / (A / 7) - i), 0, 1); pre += y[(t - A) % L] * w
out.append(("Brass", norm(np.concatenate([pre * np.minimum(1, t / 500), base])), A, R4))
# 9 panflöjt
L = 8192; base = norm(ens(64, L, lambda h: {1: 1, 2: .1, 3: .22, 5: .05}.get(h, 0), .0004, 2, 8)) + .22 * noise_loop(L, 700, 6500, R4)
A = 2048; t = np.arange(A); pre = base[(t - A) % L] * np.minimum(1, t / 1100) + .6 * noise_loop(A, 900, 9000, R4) * np.exp(-t / 420); out.append(("Panflöjt", norm(np.concatenate([pre, base])), A, R4 / 2))
# 10 marimba
N = 7008; f = 2 * C4; out.append(("Marimba", norm(struck(N, R4, [(f, 1, .075), (f * 3.93, .4, .022), (f * 9.3, .16, .008)], .12)), None, R4 / 2))
# 11 distgitarr
L = 8192; t = np.arange(L); g = sum(np.sin(2 * np.pi * t * h / 128 + h) / h ** .8 for h in range(1, 20)); q = np.sin(2 * np.pi * t * 129 / L * .5 * 0 + 0)
g = np.tanh(3.2 * g / 2 + .5 * norm(ens(128, L, lambda h: 1 / h, .002, 3, 16))); S = np.fft.rfft(g); fr = np.arange(len(S)) * R4 / L
S *= 1 / (1 + (fr / 4200) ** 4) * (fr / (fr + 90)); base = norm(np.fft.irfft(S, L)); A = 1536; t = np.arange(A)
pre = base[(t - A) % L] * np.minimum(1, t / 40) + .5 * rng.normal(size=A) * np.exp(-t / 130); out.append(("Distgitarr", norm(np.concatenate([pre, base])), A, R4))
# 12 puka
N = 14000; R = 16744.; out.append(("Puka", norm(struck(N, R, [(98, 1, .34), (147, .7, .26), (196, .35, .2), (243, .25, .15), (98.9, .4, .3)], .5)), None, R))
# 13 kick
N = 5600; R = 32000.; t = np.arange(N) / R; f = 46 + 230 * np.exp(-t / .016); x = np.sin(2 * np.pi * np.cumsum(f) / R) * np.exp(-t / .062) + .35 * rng.normal(size=N) * np.exp(-t / .0015)
out.append(("Kick", norm(np.tanh(1.6 * x) * np.minimum(1, np.arange(N, 0, -1) / 600)), None, R))
# 14 virvel
N = 7200; t = np.arange(N) / R; nz = rng.normal(size=N); nz = nz - .6 * np.concatenate([[0], nz[:-1]])
x = .8 * np.sin(2 * np.pi * np.cumsum(185 + 120 * np.exp(-t / .01)) / R) * np.exp(-t / .045) + .45 * nz * (np.exp(-t / .055) + .25 * np.exp(-t / .13))
out.append(("Virvel", norm(np.tanh(1.3 * x) * np.minimum(1, np.arange(N, 0, -1) / 800)), None, R))
# 15 glaspad
x = ens(128, 16384, lambda h: {1: 1, 2: .5, 3: .34, 4: .05, 5: .2, 7: .14, 9: .1, 12: .09, 16: .05, 19: .03}.get(h, 0), .0016, 4, 24); out.append(("Glaspad", norm(x), 0, R4))

ROOT = {2: 2, 6: .5, 7: .5}              # inspelad oktav jämfört med C4 för dem som inte redan räknats om
fix = {2: R4 / 2, 6: 256 * C4, 7: 256 * C4}
blob = bytearray(); tab = []
for i, (n, x, lp, r) in enumerate(out):
    r = fix.get(i, r)
    b = brr(x, lp); tab.append((len(blob), len(b) // 9, -1 if lp is None else lp // 16, int(round(r)))); blob += b
    # avkoda och mät felet
    p1 = p2 = 0; y = []
    for k in range(0, len(b), 9):
        d, p1, p2 = decode_block(b[k], [v for c in b[k + 1:k + 9] for v in (c >> 4, c & 15)], p1, p2); y += d
    e = np.array(y[:len(x)]) - x * 15000; print(f"{i:2d} {n:11s} {len(x):6d} sampel {len(b):6d} byte  loop {lp}  takt {r:.0f}  signal/fel {10 * np.log10((x * 15000).var() / e.var()):.0f} dB")
open("data/snes.bin", "wb").write(blob); open("data/snes.tab", "w").write("\n".join(" ".join(map(str, t)) for t in tab) + "\n"); print("totalt", len(blob))
