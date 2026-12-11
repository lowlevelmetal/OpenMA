import struct, sys
# Original input recorder format: per frame a little-endian double clock (low dword >= 20),
# then {int32 channel, float value} records for channels that changed (device 1).
# Scenario for the frame-rate measurements: A taps through the intro and briefing until 1200,
# then walk, turn, sweep the torso (the chase camera follows it), pitch the view, fire.
out = sys.argv[1]; frames = int(sys.argv[2])
A, RT, LX, LY, RX, RY = 8, 15, 16, 17, 18, 19
state = {}
buf = bytearray()
for i in range(frames):
    t = 1.0 + i * (1001.0 / 30000.0)
    b = bytearray(struct.pack('<d', t))
    lo = struct.unpack_from('<I', b, 0)[0]
    if lo < 20:
        struct.pack_into('<I', b, 0, 20)
    want = {}
    want[A] = 1.0 if (i % 60) < 3 and i < 1200 else 0.0
    if i >= 1200:
        j = i - 1200
        want[LY] = 1.0 if j < 600 else 0.6
        want[LX] = 0.5 if 100 <= j < 250 else (-0.5 if 400 <= j < 550 else 0.0)
        want[RX] = 0.6 if 50 <= j < 150 else (-0.6 if 200 <= j < 300 else (0.3 if 700 <= j < 900 else 0.0))
        want[RY] = 0.5 if 300 <= j < 350 else (-0.5 if 500 <= j < 550 else 0.0)
        want[RT] = 1.0 if (j % 90) < 20 else 0.0
    buf += b
    for ch, v in sorted(want.items()):
        if state.get(ch, 0.0) != v:
            buf += struct.pack('<if', ch, v)
            state[ch] = v
open(out, 'wb').write(buf)
print('wrote', len(buf), 'bytes,', frames, 'frames')
