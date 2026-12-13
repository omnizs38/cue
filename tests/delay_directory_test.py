#!/usr/bin/env python3
"""(1.5, 12/12) tools/delay_directory.py on a small PE made here: it points the delay-import directory
at exactly the descriptors asked, ended by the zero record; it refuses a set that is not exactly
the one asked, a run without its end, or a directory already set elsewhere; the checksum is the one
Windows computes; and tools/check_imports.py reads the DLLs back from it.
"""
import os
import struct
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', 'tools'))
import check_imports  # noqa: E402
import delay_directory  # noqa: E402

TEXT_RVA, DATA_RVA = 0x1000, 0x2000
TEXT_RAW, DATA_RAW = 0x400, 0x600


def make_pe(dlls, terminator=True, extra_after=False):
    data = bytearray(0x800)
    data[0:2] = b'MZ'
    struct.pack_into('<I', data, 0x3C, 0x80)
    data[0x80:0x84] = b'PE\0\0'
    struct.pack_into('<HHIIIHH', data, 0x84, 0x8664, 2, 0, 0, 0, 240, 0x22)
    opt = 0x98
    struct.pack_into('<H', data, opt, 0x20B)
    struct.pack_into('<I', data, opt + 108, 16)  # NumberOfRvaAndSizes
    sec = opt + 240
    for i, (name, rva, raw, flags) in enumerate([(b'.text', TEXT_RVA, TEXT_RAW, 0x60000020), (b'.data', DATA_RVA, DATA_RAW, 0xC0000040)]):
        s = sec + 40 * i
        data[s:s + 8] = name.ljust(8, b'\0')
        struct.pack_into('<IIII', data, s + 8, 0x200, rva, 0x200, raw)
        struct.pack_into('<I', data, s + 36, flags)
    # names, handles, tables in .data; descriptors in .text, 16-aligned
    o = DATA_RAW
    descs = []
    for i, d in enumerate(dlls):
        name_rva = DATA_RVA + (o - DATA_RAW)
        nb = (d + '.dll').encode() + b'\0'
        data[o:o + len(nb)] = nb
        o += 32
        hmod = DATA_RVA + 0x100 + 8 * i
        iat = DATA_RVA + 0x140 + 8 * i
        int_ = DATA_RVA + 0x1A0 + 8 * i
        descs.append(struct.pack('<8I', 1, name_rva, hmod, iat, int_, 0, 0, 0))
    t = TEXT_RAW + 0x40
    data[TEXT_RAW:t] = b'\x90' * 0x40  # (code before them)
    for d in descs:
        data[t:t + 32] = d
        t += 32
    if terminator:
        t += 32  # (the zero record)
    if extra_after or not terminator:
        data[t:t + 16] = b'\xcc' * 16  # (code right after)
    return data


def run(data, dlls):
    with tempfile.NamedTemporaryFile(suffix='.exe', delete=False) as f:
        f.write(data)
        path = f.name
    try:
        code = delay_directory.main([path] + list(dlls))
        with open(path, 'rb') as f:
            return code, f.read()
    finally:
        os.unlink(path)


def main():
    n = 0
    dlls = ['dwmapi', 'shcore', 'winmm', 'winhttp', 'bcrypt', 'iphlpapi', 'crypt32']
    pe = make_pe(dlls, extra_after=True)
    code, out = run(pe, dlls)
    assert code == 0; n += 1
    _, dirs, _ = delay_directory.pe_layout(out)
    rva, size = struct.unpack_from('<II', out, dirs + 8 * 13)
    assert rva == TEXT_RVA + 0x40 and size == 32 * (len(dlls) + 1); n += 1
    direct, delayed = check_imports.imports(out)
    assert sorted(delayed) == sorted(d + '.dll' for d in dlls); n += 1
    # the checksum: as Windows computes it, and set in the file
    opt = 0x98
    assert struct.unpack_from('<I', out, opt + 64)[0] == delay_directory.checksum(out, opt + 64) != 0; n += 1
    # run again: nothing changes
    code2, out2 = run(out, dlls)
    assert code2 == 0 and out2 == out; n += 1
    # the order asked does not matter, the set does
    code, _ = run(make_pe(dlls), list(reversed(dlls)))
    assert code == 0; n += 1
    # one DLL more or less than asked: nothing written, the build fails
    code, out = run(make_pe(dlls), dlls[:-1])
    assert code == 1 and struct.unpack_from('<II', out, dirs + 8 * 13) == (0, 0); n += 1
    code, out = run(make_pe(dlls[:-1]), dlls)
    assert code == 1 and struct.unpack_from('<II', out, dirs + 8 * 13) == (0, 0); n += 1
    # no zero record after them (the end object missing): refused
    code, out = run(make_pe(dlls, terminator=False), dlls)
    assert code == 1 and struct.unpack_from('<II', out, dirs + 8 * 13) == (0, 0); n += 1
    # a directory already elsewhere: left alone
    other = make_pe(dlls)
    struct.pack_into('<II', other, dirs + 8 * 13, 0x1234, 64)
    code, out = run(other, dlls)
    assert code == 1 and struct.unpack_from('<II', out, dirs + 8 * 13) == (0x1234, 64); n += 1
    # check_imports --delay: the same set passes, another fails
    with tempfile.NamedTemporaryFile(suffix='.exe', delete=False) as f:
        f.write(run(make_pe(dlls), dlls)[1])
        path = f.name
    try:
        ok = subprocess.run([sys.executable, os.path.join(HERE, '..', 'tools', 'check_imports.py'), '--delay=' + ' '.join(dlls), path],
                            capture_output=True)
        bad = subprocess.run([sys.executable, os.path.join(HERE, '..', 'tools', 'check_imports.py'), '--delay=winhttp', path],
                             capture_output=True)
    finally:
        os.unlink(path)
    assert ok.returncode == 0 and bad.returncode == 1; n += 1
    print('delay_directory_test: the delay-import directory set on exactly the descriptors asked, refused otherwise, its checksum (%d checks) passed' % n)


if __name__ == '__main__':
    main()
