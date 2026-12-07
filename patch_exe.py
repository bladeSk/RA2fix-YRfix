"""Adds a YRFix.dll / RA2Fix.dll import to gamemd.exe / game.exe, so the game loads the DLL on startup.
The originals are kept as *.orig.exe and always patched from, so this can be rerun."""
import shutil
import struct
from pathlib import Path

GAME = Path(__file__).resolve().parent.parent
FUNC = b'Init'
SECTION = b'.yrfix'


def align(x, a):
    return (x + a - 1) // a * a


def add_import(exe, dll):
    orig = exe.with_suffix('.orig.exe')
    if not orig.exists():
        shutil.copy2(exe, orig)
    pe = bytearray(orig.read_bytes())

    def u32(offset):
        return struct.unpack_from('<I', pe, offset)[0]

    nt = u32(0x3C)
    assert pe[nt:nt + 4] == b'PE\0\0'
    file_header, opt = nt + 4, nt + 24
    section_count = struct.unpack_from('<H', pe, file_header + 2)[0]
    section_table = opt + struct.unpack_from('<H', pe, file_header + 16)[0]
    section_align, file_align = u32(opt + 32), u32(opt + 36)
    dirs = opt + 96
    # (name, virtual size, rva, raw size, raw pointer)
    sections = [struct.unpack_from('<8sIIII', pe, section_table + 40 * i) for i in range(section_count)]
    assert all(s[0].rstrip(b'\0') != SECTION for s in sections), f'{orig.name} is already patched'
    new_header = section_table + 40 * section_count
    assert pe[new_header:new_header + 40] == bytes(40) and new_header + 40 <= u32(opt + 60), 'no room for a section header'
    assert u32(dirs + 11 * 8) == 0, 'bound imports are not handled'

    def rva_to_offset(rva):
        for _, vsize, va, raw_size, raw_ptr in sections:
            if va <= rva < va + max(vsize, raw_size):
                return rva - va + raw_ptr
        raise ValueError(hex(rva))

    offset = rva_to_offset(u32(dirs + 8))
    descriptors = b''
    while pe[offset:offset + 20] != bytes(20):
        descriptors += pe[offset:offset + 20]
        offset += 20

    # New section: all import descriptors + ours + terminator, then our lookup table, address table, hint/name and DLL name
    last = max(sections, key=lambda s: s[2])
    rva = align(last[2] + last[1], section_align)
    lookup = rva + len(descriptors) + 40
    address_table = lookup + 8
    hint_name = address_table + 8
    dll_name = hint_name + 2 + len(FUNC) + 1
    body = (descriptors + struct.pack('<5I', lookup, 0, 0, dll_name, address_table) + bytes(20)
            + struct.pack('<2I', hint_name, 0) * 2 + bytes(2) + FUNC + b'\0' + dll + b'\0')

    raw_ptr = align(len(pe), file_align)  # after the overlay, if any, which stays where it is
    raw_size = align(len(body), file_align)
    pe += bytes(raw_ptr - len(pe)) + body + bytes(raw_size - len(body))
    pe[new_header:new_header + 40] = struct.pack('<8s6I2HI', SECTION, len(body), rva, raw_size, raw_ptr, 0, 0, 0, 0, 0xC0000040)
    struct.pack_into('<H', pe, file_header + 2, section_count + 1)
    struct.pack_into('<I', pe, opt + 56, align(rva + len(body), section_align))  # SizeOfImage
    struct.pack_into('<I', pe, opt + 64, 0)  # CheckSum
    struct.pack_into('<2I', pe, dirs + 8, rva, len(descriptors) + 40)

    exe.write_bytes(pe)
    print(f'{exe.name}: imports {dll.decode()} (section {SECTION.decode()} at RVA {rva:#x})')


add_import(GAME / 'gamemd.exe', b'YRFix.dll')
add_import(GAME / 'game.exe', b'RA2Fix.dll')
