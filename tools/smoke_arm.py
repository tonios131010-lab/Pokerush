"""Exécute le .bin lié par nwlink sur un Cortex-M simulé. LCD, touches et stockage privés."""
import struct
import sys
from pathlib import Path
from collections import Counter
import unicorn as u
from unicorn.arm_const import UC_ARM_REG_PC, UC_ARM_REG_LR, UC_ARM_REG_SP, UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2
from PIL import Image

FLASH = 0x90000000
RAM = 0x20000000
KEYS = dict(left=0, up=1, down=2, right=3, ok=4, back=5, home=6, var=15, toolbox=16, shift=12, xnt=14, exe=52)
STOP = FLASH + 0x3f0000


def run(tokens, out, storage=None):
    binary = Path("build/pokerush.bin").read_bytes()
    magic, _, _, _, _, entry, _, tail = struct.unpack_from("<8I", binary)
    assert magic == tail == 0xdec0beba and entry < len(binary)
    arm = u.Uc(u.UC_ARCH_ARM, u.UC_MODE_THUMB | u.UC_MODE_MCLASS)
    arm.mem_map(FLASH, 0x500000, u.UC_PROT_READ | u.UC_PROT_EXEC)
    arm.mem_write(FLASH, binary)
    arm.mem_map(RAM, 0x40000, u.UC_PROT_READ | u.UC_PROT_WRITE)
    # Un tampon de scripts indépendant dans la RAM simulée.
    disk = 0x24010000
    arm.mem_map(disk, 0x9000)
    arm.mem_write(FLASH + 0x410000, struct.pack("<I8s4I", 0xdec0edfe, b"sim", disk, 0x8000, FLASH, STOP))
    for pos in (disk, disk + 0x8004):
        arm.mem_write(pos, struct.pack("<I", 0xee0bddba))
    if storage:
        arm.mem_write(disk + 4, storage)
    arm.mem_map(0x24000000, 0x4000)
    arm.mem_write(0x24000000, bytes([0xA5])*0x4000)
    arm.reg_write(UC_ARM_REG_SP, 0x24004000)
    arm.reg_write(UC_ARM_REG_LR, STOP | 1)
    screen = bytearray(320 * 240 * 2)
    counts = Counter()
    ticks = 0
    inputs = []
    for token in tokens.split():
        name, _, n = token.partition("*")
        inputs.extend([name] * int(n or 1))
    inputs = iter(inputs)
    shots = {}
    out = Path(out)
    out.mkdir(exist_ok=True, parents=True)

    def interrupt(cpu, number, user):
        nonlocal ticks
        pc = cpu.reg_read(UC_ARM_REG_PC)
        code = cpu.mem_read(pc - 2, 1)[0]
        counts[code] += 1
        a, b, ptr = (cpu.reg_read(reg) for reg in (UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2))
        if number != 2:
            raise RuntimeError(f"Interruption {number} vers {pc:#x}")
        if code in (18, 19):
            x, y, w, h = a & 65535, a >> 16, b & 65535, b >> 16
            assert w and h and x + w <= 320 and y + h <= 240
            assert RAM <= ptr and ptr + 2 * w * h <= RAM + 0x20000
            if code == 19:
                pixels = cpu.mem_read(ptr, 2 * w * h)
            else:
                pixels = bytearray()
            for j in range(h):
                pos = ((y + j) * 320 + x) * 2
                if code == 19:
                    screen[pos:pos + w*2] = pixels[j*w*2:(j+1)*w*2]
                else:
                    pixels.extend(screen[pos:pos + w*2])
            if code == 18:
                cpu.mem_write(ptr, bytes(pixels))
        elif code == 34:
            token = next(inputs, "_")
            while token.startswith("shot:"):
                name = token[5:]
                rgb = bytearray()
                for (p,) in struct.iter_unpack("<H", screen):
                    rgb.extend((p >> 11 << 3, (p >> 5 & 63) << 2, (p & 31) << 3))
                im = Image.frombytes("RGB", (320, 240), bytes(rgb))
                im.save(out / (name + ".png"))
                shots[name] = bytes(rgb)
                token = next(inputs, "_")
            state = 0 if token == "_" else 1 << KEYS[token]
            cpu.reg_write(UC_ARM_REG_R0, state & 0xffffffff)
            cpu.reg_write(UC_ARM_REG_R1, state >> 32)
            if counts[34] > 20000:
                raise RuntimeError("Le jeu ne quitte pas le scénario")
        elif code == 45:
            cpu.reg_write(UC_ARM_REG_R0, 723471715)
        elif code == 48:
            cpu.reg_write(UC_ARM_REG_R0, ticks)
            cpu.reg_write(UC_ARM_REG_R1, 0)
        elif code == 49:
            ticks += a
        elif code not in (10, 13):
            raise RuntimeError(f"Service EADK inconnu {code}")
    arm.hook_add(u.UC_HOOK_INTR, interrupt)
    try:
        arm.emu_start(FLASH + entry + 1, STOP, timeout=120_000_000)
    except Exception:
        print(hex(arm.reg_read(UC_ARM_REG_PC)), counts)
        raise
    print("Cortex-M", counts, list(shots))
    assert arm.reg_read(UC_ARM_REG_PC) == STOP and counts[10] == counts[13] == 1
    assert not any(arm.mem_read(RAM, 0x40000)), "RAM non restituée"
    assert len(shots) == tokens.count("shot:")
    stack=bytes(arm.mem_read(0x24000000,0x4000)).lstrip(bytes([0xA5]))
    print("Stack watermark",len(stack),"/ 16384")
    assert len(stack)<16384
    return shots, bytes(arm.mem_read(disk + 4, 0x8000))


if __name__ == "__main__":
    run(" ".join(sys.argv[1:]) or "shot:titre _ down _ ok _ shot:duel ok _ ok _ shot:passage ok _ shot:draft home _", "build/arm-lcd")
