#!/usr/bin/env python3
"""The DLLs a Windows executable imports, read from its own import table (no other tool needed).

  python3 tools/check_imports.py FILE.exe               lists them
  python3 tools/check_imports.py --known-only FILE.exe  fails unless every one is a KnownDLL
  python3 tools/check_imports.py --delay="a b" FILE.exe  fails unless its delay-load directory names
                                                         exactly these (1.5, 12/12: tools/delay_directory.py)

Why (1.5, docs/SECURITY.md): the Windows loader looks for an imported DLL beside the executable
before System32, unless it is one of the KnownDLLs. The installer runs from the Downloads folder,
where a web page can leave files, so it imports only KnownDLLs and loads anything else from
System32 itself (LoadLibraryExW with LOAD_LIBRARY_SEARCH_SYSTEM32).
"""
import struct
import sys

# A conservative subset of HKLM\\SYSTEM\\CurrentControlSet\\Control\\Session Manager\\KnownDLLs on
# Windows 10 and 11 (ntdll and kernelbase are always mapped by the system itself)
KNOWN = {
    'advapi32.dll', 'clbcatq.dll', 'combase.dll', 'comdlg32.dll', 'coml2.dll', 'difxapi.dll', 'gdi32.dll',
    'gdiplus.dll', 'imagehlp.dll', 'imm32.dll', 'kernel32.dll', 'msctf.dll', 'msvcrt.dll', 'normaliz.dll',
    'nsi.dll', 'ole32.dll', 'oleaut32.dll', 'psapi.dll', 'rpcrt4.dll', 'sechost.dll', 'setupapi.dll',
    'shell32.dll', 'shlwapi.dll', 'user32.dll', 'wldap32.dll', 'ws2_32.dll', 'ntdll.dll', 'kernelbase.dll',
}


def imports(data):
    """(imported, delay-loaded) DLL names, lower case."""
    if data[:2] != b'MZ':
        raise ValueError('not an executable (no MZ)')
    pe = struct.unpack_from('<I', data, 0x3C)[0]
    if data[pe:pe + 4] != b'PE\0\0':
        raise ValueError('not a PE file')
    nsec, opt_size = struct.unpack_from('<H', data, pe + 6)[0], struct.unpack_from('<H', data, pe + 20)[0]
    opt = pe + 24
    magic = struct.unpack_from('<H', data, opt)[0]
    dirs = opt + (112 if magic == 0x20B else 96)  # PE32+ or PE32: where the data directories start
    sections = []
    for i in range(nsec):
        s = opt + opt_size + 40 * i
        vsize, va, rsize, raw = struct.unpack_from('<IIII', data, s + 8)
        sections.append((va, max(vsize, rsize), raw))

    def off(rva):
        for va, size, raw in sections:
            if va <= rva < va + size:
                return raw + rva - va
        raise ValueError('address outside every section: 0x%x' % rva)

    def name_at(rva):
        o = off(rva)
        return data[o:data.index(b'\0', o)].decode('ascii', 'replace').lower()

    def table(index, entry, name_field):
        rva, size = struct.unpack_from('<II', data, dirs + 8 * index)
        found = []
        if not rva:
            return found
        o = off(rva)
        while True:
            fields = data[o:o + entry]
            if len(fields) < entry or not any(fields):
                break
            found.append(name_at(struct.unpack_from('<I', fields, name_field)[0]))
            o += entry
        return found

    # IMAGE_IMPORT_DESCRIPTOR: 20 bytes, its name at offset 12; the delay-load one: 32 bytes, name at 4
    return table(1, 20, 12), table(13, 32, 4)


def main(argv):
    known_only = '--known-only' in argv
    delay = None
    for a in argv:
        if a.startswith('--delay='):
            delay = sorted(d.lower() + '.dll' for d in a[len('--delay='):].split())
    files = [a for a in argv if not a.startswith('--')]
    bad = False
    for f in files:
        with open(f, 'rb') as fh:
            direct, delayed = imports(fh.read())
        unknown = [d for d in direct if d not in KNOWN]
        print('%s: imports %s%s' % (f, ', '.join(direct), ('; delay-loads ' + ', '.join(delayed)) if delayed else ''))
        if known_only and unknown:
            print('%s: imports DLLs that are not KnownDLLs (planted beside it, they would load): %s' % (f, ', '.join(unknown)))
            bad = True
        if delay is not None and sorted(delayed) != delay:
            print('%s: its delay-load directory names %s, not %s' % (f, ', '.join(sorted(delayed)) or 'nothing', ', '.join(delay)))
            bad = True
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
