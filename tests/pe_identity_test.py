#!/usr/bin/env python3
"""(1.5, 12/12) What Cue.exe and its installer say about themselves (antiviruses read it; 9 of 68
flagged the teste-41): both manifests say "asInvoker" (never more than the person's rights) under
the .tinypeep name and the version of src/core/version.h; Cue.exe's details say who made it, its
license and where its code is, in Portuguese and in English, and the installer's in every language;
the build points the delay-import directory at the delay-loaded DLLs and checks it.
"""
import os
import re

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')


def read(p):
    with open(os.path.join(ROOT, p), encoding='utf-8') as f:
        return f.read()


def main():
    n = 0
    v = read('src/core/version.h')
    parts = [re.search(r'#define CUE_VERSION_%s (\d+)' % k, v).group(1) for k in ('MAJOR', 'MINOR', 'PATCH')]
    want = '.'.join(parts) + '.0'
    for m, name in (('res/cue.manifest', 'tinypeep.Cue'), ('installer/setup.manifest', 'tinypeep.Cue.Setup')):
        s = read(m)
        assert '<requestedExecutionLevel level="asInvoker" uiAccess="false"/>' in s; n += 1
        assert 'requireAdministrator' not in s and 'highestAvailable' not in s; n += 1
        ident = re.search(r'<assemblyIdentity type="win32" name="([^"]+)" version="([^"]+)"', s)
        assert ident and ident.group(1) == name and ident.group(2) == want, (m, ident and ident.groups(), want); n += 1
        assert 'tinyoffice' not in s; n += 1
    assert 'CUE_LEGAL_COPYRIGHT' in v and 'CUE_SOURCE_URL' in v; n += 1
    rc = read('res/cue.rc')
    for block in ('041604B0', '040904B0'):
        b = rc[rc.index('BLOCK "%s"' % block):]
        b = b[:b.index('    END')]
        for key in ('CompanyName', 'FileDescription', 'ProductName', 'OriginalFilename', 'FileVersion', 'LegalCopyright', 'Comments'):
            assert 'VALUE "%s"' % key in b, (block, key); n += 1
    assert 'VALUE "Translation", 0x416, 1200, 0x409, 1200' in rc; n += 1
    assert 'VALUE "FileDescription", "Cue"' in rc; n += 1  # (Task Manager's name stays "Cue")
    setup = read('installer/setup.rc')
    assert setup.count('VALUE "LegalCopyright", CUE_LEGAL_COPYRIGHT') == setup.count('VALUE "ProductVersion"') == 8; n += 1
    mk = read('Makefile')
    assert 'python3 tools/delay_directory.py $@ $(DELAY_DLLS)' in mk; n += 1
    assert 'check_imports.py --known-only --delay="$(DELAY_DLLS)" $@' in mk; n += 1
    assert 'build/obj/win/delay_end.o' in mk and '-Wl,--undefined=__cue_delay_import_end' in mk; n += 1
    s = read('src/win/delay_end.S')
    assert '.section .text$3' in s and '.space 32' in s; n += 1
    print('pe_identity_test: asInvoker manifests under .tinypeep and the version, the details in two languages, the delay-import directory set and checked (%d checks) passed' % n)


if __name__ == '__main__':
    main()
