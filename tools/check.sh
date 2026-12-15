#!/bin/bash
# Builds and runs the tests, with the memory and undefined-behaviour checkers on. Run from the project folder:  make check
set -u
cd "$(dirname "$0")/.."
P=$HOME/prophet-deps; O=build/tests; mkdir -p $O/wav
FLAGS="-std=c++14 -g -O1 -w -fsanitize=address,undefined -fno-sanitize-recover=all -Isrc -I$P/include -I$P/rtmidi"
WX="$($P/bin/wx-config --cxxflags)"; BASE="$($P/bin/wx-config --libs base)"
fail=0
python3 -I - $O/wav <<'PY'
import math, struct, sys
for name, bits, ch in (("mono8", 8, 1), ("mono16", 16, 1), ("stereo24", 24, 2)):
    d = b""
    for i in range(2000):
        for c in range(ch):
            x = math.sin(i * 0.03 * (c + 1)) * 0.9
            d += bytes([128 + int(x * 127)]) if bits == 8 else int(x * ((1 << (bits - 1)) - 1)).to_bytes(bits // 8, "little", signed=True)
    body = b"WAVEfmt " + struct.pack("<IHHIIHH", 16, 1, ch, 31250, 31250 * ch * bits // 8, ch * bits // 8, bits) + b"data" + struct.pack("<I", len(d)) + d
    open("%s/%s.wav" % (sys.argv[1], name), "wb").write(b"RIFF" + struct.pack("<I", len(body)) + body)
PY
run() { # name, arguments for the test, then: sources and libraries
   local name=$1 args=$2; shift 2
   if ! c++ $FLAGS "$@" -o $O/$name 2>$O/$name.log; then echo "BUILD FAILED  $name (see $O/$name.log)"; fail=1; return; fi
   if $O/$name $args >$O/$name.log 2>&1; then echo "ok            $name"; else echo "FAILED        $name (see $O/$name.log)"; fail=1; fi
}
run test_wavedesign "" tests/test_wavedesign.cpp src/wavedesign.cpp
run test_pitch      "" tests/test_pitch.cpp src/wavedesign.cpp
run test_drumstyles "" tests/test_drumstyles.cpp src/drumsynth.cpp src/drummachines.cpp src/drumvoices.cpp src/drummodel.cpp
run test_wave       "fuzz $O/wav/mono8.wav $O/wav/mono16.wav $O/wav/stereo24.wav" $WX tests/test_wave.cpp src/wave.cpp src/audiofile.cpp src/logger.cpp $BASE
run fuzz_audio      "$O/wav/mono16.wav $O/wav/stereo24.wav" $WX tests/fuzz_audio.cpp src/audiofile.cpp $BASE
# disk readers: give DISKS="a.hfe b.hfe" to fuzz them with your own images
[ -n "${DISKS:-}" ] && run fuzz_disks "$DISKS" tests/fuzz_disks.cpp src/floppyimage.cpp src/disk440.cpp src/seq440.cpp src/p2000disk.cpp
exit $fail
