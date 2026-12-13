#!/usr/bin/env python3
"""Points Cue.exe's delay-load directory at its delay-load descriptors, as Microsoft's linker does.

  python3 tools/delay_directory.py FILE.exe dwmapi shcore winmm ...

Why (1.5, 12/12): since 1.5 the Windows DLLs that are not KnownDLLs are delay-loaded, so the loader
never looks for them beside Cue.exe (docs/SECURITY.md). GNU ld links the descriptors that MinGW's
dlltool makes (ImgDelayDescr, in .text$2) but leaves the PE's delay-import directory (data directory
13) empty. Cue then looked, to an antivirus or any PE reader, like a program that names the network
and cryptography functions it uses (WinHttpOpen, BCryptVerifySignature...) but imports none of them:
the shape of a program hiding what it calls, which heuristic and machine-learning scanners flag
(VirusTotal of 12/12: 9 of 68). The descriptors are standard; only the directory was missing. Here
it is set, so every PE reader lists the delay-loaded DLLs and their functions, as for a program
linked by Microsoft's linker. Nothing that runs changes (MinGW's delay-load helper never reads the
directory, and Windows' loader does not use it for these descriptors).

The descriptors are found, not guessed: a run of 32-byte records with attributes 1 (addresses as
RVAs), the module handle in a writable section, the names and the address tables inside the image,
the DLL's name one of those asked, ended by the 32 zero bytes of src/win/delay_end.S (section .text$3,
right after .text$2). Exactly the DLLs asked, once each, or nothing is written and the build fails.
The file's checksum is computed again.
"""
import struct
import sys


def pe_layout(data):
    if data[:2] != b'MZ':
        raise ValueError('not an executable (no MZ)')
    pe = struct.unpack_from('<I', data, 0x3C)[0]
    if data[pe:pe + 4] != b'PE\0\0':
        raise ValueError('not a PE file')
    nsec, opt_size = struct.unpack_from('<H', data, pe + 6)[0], struct.unpack_from('<H', data, pe + 20)[0]
    opt = pe + 24
    if struct.unpack_from('<H', data, opt)[0] != 0x20B:
        raise ValueError('not a 64-bit executable')
    sections = []
    for i in range(nsec):
        s = opt + opt_size + 40 * i
        name = data[s:s + 8].rstrip(b'\0').decode('ascii', 'replace')
        vsize, va, rsize, raw = struct.unpack_from('<IIII', data, s + 8)
        flags = struct.unpack_from('<I', data, s + 36)[0]
        sections.append((name, va, vsize, raw, rsize, flags))
    return opt, opt + 112, sections


def checksum(data, at):
    """The PE checksum (as imagehlp's CheckSumMappedFile), the field at `at` counted as zero."""
    total = 0
    n = len(data)
    padded = data + (b'\0' if n % 2 else b'')
    for i in range(0, len(padded), 2):
        if at <= i < at + 4:
            continue
        total += padded[i] | (padded[i + 1] << 8)
        total = (total & 0xFFFF) + (total >> 16)
    total = (total & 0xFFFF) + (total >> 16)
    return (total + n) & 0xFFFFFFFF


def find_descriptors(data, sections, wanted):
    def where(rva):
        for _, va, vsize, raw, rsize, flags in sections:
            if va <= rva < va + max(vsize, rsize):
                return raw + rva - va if rva - va < rsize else None, flags
        return None, None

    def name_at(rva):
        o, _ = where(rva)
        if o is None:
            return None
        end = data.find(b'\0', o, o + 64)
        if end < 0:
            return None
        try:
            return data[o:end].decode('ascii').lower()
        except UnicodeDecodeError:
            return None

    def is_descriptor(o):
        f = struct.unpack_from('<8I', data, o)
        attrs, name, hmod, iat, int_, bound, unload, stamp = f
        if attrs != 1 or bound or unload or stamp or not (name and hmod and iat and int_):
            return None
        n = name_at(name)
        if not n or not n.endswith('.dll') or n[:-4] not in wanted:
            return None
        _, hflags = where(hmod)
        if hflags is None or not hflags & 0x80000000:  # (the handle is written: a writable section)
            return None
        if where(iat)[1] is None or where(int_)[1] is None:
            return None
        return n

    found = []
    for name, va, vsize, raw, rsize, flags in sections:
        if not flags & 0x20000000:  # (in the code section: .text$2 merges into .text)
            continue
        for o in range(raw, raw + rsize - 64, 16):
            n = is_descriptor(o)
            if not n:
                continue
            run, p = [], o
            while True:
                m = is_descriptor(p)
                if not m:
                    break
                run.append(m)
                p += 32
            if data[p:p + 32] == b'\0' * 32 and sorted(run) == sorted(d + '.dll' for d in wanted):
                found.append((va + o - raw, len(run)))
    return found


def main(argv):
    if len(argv) < 2:
        print(__doc__)
        return 2
    path, wanted = argv[0], {d.lower() for d in argv[1:]}
    with open(path, 'rb') as f:
        data = bytearray(f.read())
    opt, dirs, sections = pe_layout(data)
    rva, size = struct.unpack_from('<II', data, dirs + 8 * 13)
    found = find_descriptors(bytes(data), sections, wanted)
    if len(found) != 1:
        print('%s: the delay-load descriptors of %s were not found once (found %d)' % (path, ', '.join(sorted(wanted)), len(found)))
        return 1
    start, count = found[0]
    if (rva, size) == (start, 32 * (count + 1)):
        print('%s: delay-load directory already set (%d DLLs)' % (path, count))
        return 0
    if rva or size:
        print('%s: a delay-load directory is already there, elsewhere (0x%x, %d): left alone' % (path, rva, size))
        return 1
    struct.pack_into('<II', data, dirs + 8 * 13, start, 32 * (count + 1))
    struct.pack_into('<I', data, opt + 64, checksum(bytes(data), opt + 64))
    with open(path, 'wb') as f:
        f.write(data)
    print('%s: delay-load directory set: %d DLLs at 0x%x' % (path, count, start))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
