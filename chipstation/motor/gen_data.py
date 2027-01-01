# Bygger data.h ur det som räddades ur den gamla motorn
import sys
R = 'data/'
def arr(name, b, typ='uint8_t'):
    s = ','.join(str(x) for x in b)
    return f'static const {typ} {name}[{len(b)}] = {{{s}}};\n'
def rle(b):
    o = bytearray(); i = 0
    while i < len(b):
        j = i
        while j < len(b) and j - i < 255 and b[j] == b[i]: j += 1
        o += bytes([j - i, b[i]]); i = j
    return o
out = '// Genererad av gen_data.py, ändra inte för hand\n#pragma once\n#include <stdint.h>\n'
out += arr('PRESETS', open(R+'presets.bin','rb').read())
out += 'static const int NUM_PRESETS = %d;\n' % (len(open(R+'presets.bin','rb').read()) // 48)
def base():
    b = bytearray(83536)
    for t in range(8):
        for c in range(16):
            o = 32 + t * 10356 + 52 + c * 644
            b[o] = 16; b[o + 1] = 1
            for s in range(64):
                so = o + 4 + s * 10
                b[so:so + 10] = bytes([0, 100, 2, 100, 0, 0, 255, 255, 255, 255])
    return b
B = base()
def patch(t):
    # (offset u24, längd u8, bytes) för varje område som skiljer sig från ett tomt projekt
    o = bytearray(); i = 0
    while i < len(t):
        if t[i] == B[i]: i += 1; continue
        j = i
        while j < len(t) and j - i < 255 and (t[j] != B[j] or (j + 1 < len(t) and t[j + 1] != B[j + 1] and j + 1 - i < 255)): j += 1
        o += bytes([i & 255, (i >> 8) & 255, i >> 16, j - i]) + t[i:j]; i = j
    return o
for t in (0, 1):
    out += arr(f'TEMPLATE{t}_PATCH', patch(open(R+f'template{t}.bin','rb').read()))
dp = []; tab = []
for k in range(16):
    b = open(R+f'dpcm{k}.bin','rb').read(); tab.append((len(dp), len(b))); dp += b
out += arr('DPCM_DATA', dp)
out += 'static const uint32_t DPCM_TAB[16][2] = {' + ','.join('{%d,%d}' % t for t in tab) + '};\n'
pa = []; tab = []
for k in range(16):
    b = open(R+f'paula{k}.bin','rb').read(); tab.append((len(pa), len(b))); pa += [x - 256 if x > 127 else x for x in b]
out += arr('PAULA_DATA', pa, 'int8_t')
out += 'static const uint32_t PAULA_TAB[16][2] = {' + ','.join('{%d,%d}' % t for t in tab) + '};\n'
out += arr('SNES_BRR', open(R+'snes.bin','rb').read())
st = [l.split() for l in open(R+'snes.tab')]
out += 'static const int32_t SNES_TAB[16][4] = {' + ','.join('{%s}' % ','.join(l) for l in st) + '};\n'   # start, antal block, loopblock (-1 = ingen), takt vid C4
open('data.h','w').write(out)
print(len(out))
