#!/usr/bin/env python3
# Cuts recordings of drum machines (one long AIFF per machine, hits separated by silence) into one WAV per hit.
#   python3 tools/cut_hits.py <folder of AIFFs> <output folder>
# Then tools/measure_drums.cpp measures the hits it names.
import sys, struct, array, os, wave

MACHINES = { '808': '7 Roland Tr808', '909': '21 Roland Tr909', '606': '13 Roland Tr606', 'dmx': '19 Oberheim DMX', 'linn': '15 Linn 2' }

def cut(path, out):
    d = open(path, 'rb').read(); p = 12; c = {}
    while p + 8 <= len(d):
        i = d[p:p+4]; n = struct.unpack('>I', d[p+4:p+8])[0]; c.setdefault(i, d[p+8:p+8+n]); p += 8 + n + (n & 1)
    h = c[b'COMM']; ch, frames, bits = struct.unpack('>hIh', h[:8])
    if bits != 16: sys.exit(path + ': 16-bit AIFF expected')
    a = array.array('h'); a.frombytes(c[b'SSND'][8:8 + frames * ch * 2])
    if not (d[8:12] == b'AIFC' and h[18:22] == b'sowt'): a.byteswap()
    mono = array.array('h', ((a[i*ch] + a[i*ch + ch - 1]) // 2 for i in range(len(a) // ch)))
    top = max(max(mono), -min(mono)); blk = 220                            # 5 ms
    env = [max(map(abs, mono[i:i+blk])) for i in range(0, len(mono) - blk, blk)]
    hits = []; start = None; quiet = 0
    for i, v in enumerate(env):
        if start is None:
            if v > top * 0.02: start = i; quiet = 0
        else:
            quiet = quiet + 1 if v < top * 0.004 else 0
            if quiet >= 10: hits.append((start, i)); start = None
    if start is not None: hits.append((start, len(env)))
    os.makedirs(out, exist_ok=True)
    for n, (s, e) in enumerate(hits):
        w = wave.open(os.path.join(out, '%02d.wav' % n), 'wb'); w.setnchannels(1); w.setsampwidth(2); w.setframerate(44100)
        w.writeframes(mono[max(0, s - 1) * blk:e * blk].tobytes()); w.close()
    return len(hits)

if len(sys.argv) != 3: sys.exit('cut_hits.py <folder of AIFFs> <output folder>')
for key, name in MACHINES.items():
    print(key, cut(os.path.join(sys.argv[1], name + '.aiff'), os.path.join(sys.argv[2], key)), 'hits')
