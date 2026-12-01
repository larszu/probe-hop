"""Plays Probe Hop headless in PyBoy and checks that it boots, climbs, ends and keeps the best score.

Usage: python tests/play.py build/probe-hop.gb   (screenshots go to shots/)
Reads variable addresses from the linker's .noi file next to the ROM.
"""
import os
import sys

from pyboy import PyBoy

rom = sys.argv[1] if len(sys.argv) > 1 else "build/probe-hop.gb"
noi = os.path.splitext(rom)[0] + ".noi"
os.makedirs("shots", exist_ok=True)


def symbols(path):
    out = {}
    for line in open(path):
        parts = line.split()
        if len(parts) == 3 and parts[0] == "DEF":
            out[parts[1]] = int(parts[2], 16)
    return out


sym = symbols(noi)
for name in ("_state", "_score", "_best", "_plats", "_px", "_py", "_vy"):
    assert name in sym, f"{name} missing from {noi}"


def header_ok(path):
    d = open(path, "rb").read()
    x = 0
    for b in d[0x134:0x14D]:
        x = (x - b - 1) & 0xFF
    g = sum(d) - d[0x14E] - d[0x14F]
    return d[0x14D] == x and ((d[0x14E] << 8) | d[0x14F]) == (g & 0xFFFF) and d[0x147] == 0x03


assert header_ok(rom), "bad cartridge header (checksum or type)"

# PyBoy keeps cartridge RAM in "<rom>.ram": saved by stop(save=True), loaded on the next boot.
ram_path = rom + ".ram"
if os.path.exists(ram_path):
    os.remove(ram_path)


def boot():
    pb = PyBoy(rom, window="null")
    pb.set_emulation_speed(0)
    return pb


def u8(pb, name):
    return pb.memory[sym[name]]


def u16(pb, name):
    a = sym[name]
    return pb.memory[a] | (pb.memory[a + 1] << 8)


def shot(pb, name):
    pb.screen.image.save(f"shots/{name}.png")


pb = boot()
pb.tick(90)
assert u8(pb, "_state") == 0, "not on the title screen"
shot(pb, "title")

best_run = 0
pb.button_press("start")
pb.tick(4)
pb.button_release("start")
for _ in range(300):
    if u8(pb, "_state") == 1:
        break
    pb.tick(1)
assert u8(pb, "_state") == 1, f"START did not begin a game (state {u8(pb, '_state')})"

def s16(pb, name, off=0):
    a = sym[name] + off
    v = pb.memory[a] | (pb.memory[a + 1] << 8)
    return v - 0x10000 if v & 0x8000 else v


def target_x(pb):
    """Where to steer: rising -> the closest platform above the feet that the jump can still reach;
    falling (or nothing above) -> the closest platform below the feet."""
    feet = (s16(pb, "_py") >> 4) + 16
    rising = s16(pb, "_vy") < 0
    above, below = None, None
    for i in range(9):  # Plat = int16 y, uint8 x, type, int8 dx, alive -> 6 bytes
        base = i * 6
        y = s16(pb, "_plats", base)
        x = pb.memory[sym["_plats"] + base + 2]
        if not pb.memory[sym["_plats"] + base + 5]:
            continue
        if feet - 75 < y < feet - 2 and (above is None or y > above[0]):
            above = (y, x + 12)
        if feet - 2 <= y <= feet + 100 and (below is None or y < below[0]):
            below = (y, x + 12)
    pick = above if rising and above else below
    return None if pick is None else pick[1]


# A bot that steers toward the next platform below; skill is capped so it eventually falls.
frames, over, low_shot, high_shot = 0, False, False, False
while frames < 30000:
    tx = target_x(pb)
    px = (s16(pb, "_px") >> 4) + 8
    key = None
    if tx is not None and best_run < 2000:  # play well up to 2000 mV, then let go to reach game over
        if tx > px + 3:
            key = "right"
        elif tx < px - 3:
            key = "left"
    if key:
        pb.button_press(key)
    pb.tick(1)
    if key:
        pb.button_release(key)
    frames += 1
    score = u16(pb, "_score")
    best_run = max(best_run, score)
    if not low_shot and score > 60:
        shot(pb, "play-low")
        low_shot = True
    if not high_shot and score > 1500:
        shot(pb, "play-high")
        high_shot = True
    if u8(pb, "_state") == 2:
        over = True
        break

assert best_run >= 2000, f"the bot did not climb far (score {best_run})"
assert over, "no game over within 30000 frames"
pb.tick(60)
shot(pb, "game-over")
best = u16(pb, "_best")
assert best == best_run, f"best {best} != run {best_run}"
pb.stop(save=True)

# The best score must survive a power cycle through cartridge RAM.
assert os.path.exists(ram_path), "PyBoy wrote no cartridge RAM"
pb = boot()
pb.tick(90)
assert u16(pb, "_best") == best, "best score not restored from SRAM"
pb.stop(save=False)
print(f"ok: climbed {best_run} mV, game over after {frames} frames, best kept across reset")
