import struct, sys
# Original input recorder format: per frame a little-endian double clock (low dword >= 20),
# then {int32 channel, float value} records for channels that changed (device 1).
# Scenario for the frame-rate measurements: A taps through the intro and briefing until 1200,
# then walk, turn, sweep the torso (the chase camera follows it), pitch the view, fire.
#
# --mouse: the torso sweep and the pitch come from OpenMA's direct mouse aim instead of the right
# stick (docs/controls.md), in OpenMA's extension of the format (docs/parity/input.md): from the first
# frame with aim the 8-byte tag "OpenMA01", clocks raised to a low dword of at least 32, and per frame
# {int32 id, float value} records 20 (yaw, degrees, + right) and 21 (pitch, degrees, + up).
args = [a for a in sys.argv[1:] if not a.startswith('--')]
mouse = '--mouse' in sys.argv[1:]
out = args[0]; frames = int(args[1])
A, RT, LX, LY, RX, RY = 8, 15, 16, 17, 18, 19
AIM_YAW, AIM_PITCH = 20, 21
TAG = b'OpenMA01'
state = {}
buf = bytearray()
extended = False
for i in range(frames):
    want = {}
    aim = {}
    want[A] = 1.0 if (i % 60) < 3 and i < 1200 else 0.0
    if i >= 1200:
        j = i - 1200
        want[LY] = 1.0 if j < 600 else 0.6
        want[LX] = 0.5 if 100 <= j < 250 else (-0.5 if 400 <= j < 550 else 0.0)
        rx = 0.6 if 50 <= j < 150 else (-0.6 if 200 <= j < 300 else (0.3 if 700 <= j < 900 else 0.0))
        ry = 0.5 if 300 <= j < 350 else (-0.5 if 500 <= j < 550 else 0.0)
        if mouse:
            # Degrees a game frame: 3 is 90 a second, within the torso's speed.
            if rx != 0.0:
                aim[AIM_YAW] = rx * 5.0
            if ry != 0.0:
                aim[AIM_PITCH] = ry * 2.0
        else:
            want[RX] = rx
            want[RY] = ry
        want[RT] = 1.0 if (j % 90) < 20 else 0.0
    if aim and not extended:
        buf += TAG
        extended = True
    limit = 32 if extended else 20
    b = bytearray(struct.pack('<d', 1.0 + i * (1001.0 / 30000.0)))
    lo = struct.unpack_from('<I', b, 0)[0]
    if lo < limit:
        struct.pack_into('<I', b, 0, limit)
    buf += b
    for ch, v in sorted(want.items()):
        if state.get(ch, 0.0) != v:
            buf += struct.pack('<if', ch, v)
            state[ch] = v
    for rid, v in sorted(aim.items()):
        buf += struct.pack('<if', rid, v)
open(out, 'wb').write(buf)
print('wrote', len(buf), 'bytes,', frames, 'frames' + (' (mouse aim)' if mouse else ''))
