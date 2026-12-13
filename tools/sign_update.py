#!/usr/bin/env python3
"""Signs an installer for Cue's updater with the author's key (docs/SECURITY.md, src/core/update_sign.h).

  python3 tools/sign_update.py dist/Cue-1.6-Setup.exe
      signs it with ./update-key.pem (or --key FILE) and writes dist/Cue-1.6-Setup.exe.sig, which is
      published in the release beside the installer, under the same name plus ".sig"
  python3 tools/sign_update.py --check-key [--key FILE]
      says whether the key is one of the two Cue carries (the principal or the reserve)
  python3 tools/sign_update.py --verify dist/Cue-1.6-Setup.exe
      checks a .sig against the keys Cue carries, as the updater will

The version signed is version.h's CUE_VERSION; the release's tag must be "v" + it (Cue reads the
version from the tag). The key is the author's alone: kept off GitHub and out of the repository
(.gitignore keeps /update-key.pem out); a release can be signed with the reserve the same way.
Needs Python's "cryptography" (pip install cryptography).
"""
import argparse
import hashlib
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)


def message(version, asset, sha256, size):
    """As update_message() in src/core/update_sign.cpp: the same bytes, or Cue refuses the update."""
    for part in (version, asset):
        if not part or len(part) > 260 or any(ord(c) < 0x20 or ord(c) == 0x7F for c in part):
            raise ValueError('cannot sign %r' % part)
    if not re.fullmatch(r'[0-9a-f]{64}', sha256) or size <= 0:
        raise ValueError('bad hash or size')
    return ('cue-update-v1\nversion=%s\nasset=%s\nsha256=%s\nsize=%d\n' % (version, asset, sha256, size)).encode('utf-8')


def cue_version():
    text = open(os.path.join(ROOT, 'src', 'core', 'version.h'), encoding='utf-8').read()
    return re.search(r'#define CUE_VERSION "([^"]+)"', text).group(1)


def cue_keys():
    """The two public keys in src/core/update_sign.cpp, as 64 bytes each (X then Y)."""
    text = open(os.path.join(ROOT, 'src', 'core', 'update_sign.cpp'), encoding='utf-8').read()
    body = text[text.index('kUpdateKeys[kUpdateKeyCount] = {'):]
    body = body[:body.index('};')]
    keys = []
    for block in re.findall(r'\{([^{}]*)\}', body):
        b = bytes(int(x, 16) for x in re.findall(r'0x([0-9a-fA-F]{2})', block))
        if len(b) != 64:
            raise ValueError('a key in update_sign.cpp is not 64 bytes')
        keys.append(b)
    return keys


def public_bytes(key):
    n = key.public_key().public_numbers()
    return n.x.to_bytes(32, 'big') + n.y.to_bytes(32, 'big')


def file_facts(path):
    h = hashlib.sha256()
    size = 0
    with open(path, 'rb') as f:
        for chunk in iter(lambda: f.read(1 << 20), b''):
            h.update(chunk)
            size += len(chunk)
    return h.hexdigest(), size


def sign(key, data):
    from cryptography.hazmat.primitives import hashes
    from cryptography.hazmat.primitives.asymmetric import ec, utils
    r, s = utils.decode_dss_signature(key.sign(data, ec.ECDSA(hashes.SHA256())))
    return r.to_bytes(32, 'big') + s.to_bytes(32, 'big')


def verify(public64, data, sig64):
    from cryptography.exceptions import InvalidSignature
    from cryptography.hazmat.primitives import hashes
    from cryptography.hazmat.primitives.asymmetric import ec, utils
    pub = ec.EllipticCurvePublicNumbers(int.from_bytes(public64[:32], 'big'), int.from_bytes(public64[32:], 'big'),
                                        ec.SECP256R1()).public_key()
    der = utils.encode_dss_signature(int.from_bytes(sig64[:32], 'big'), int.from_bytes(sig64[32:], 'big'))
    try:
        pub.verify(der, data, ec.ECDSA(hashes.SHA256()))
        return True
    except InvalidSignature:
        return False


def signature_file(sig64):
    return 'cue-update-v1 ' + sig64.hex() + '\n'


def parse_signature_file(text):
    m = re.fullmatch(r'cue-update-v1 ([0-9a-fA-F]{128})\r?\n?', text)
    return bytes.fromhex(m.group(1)) if m else None


def load_key(path):
    from cryptography.hazmat.primitives import serialization
    with open(path, 'rb') as f:
        return serialization.load_pem_private_key(f.read(), password=None)


def main(argv):
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('installer', nargs='?')
    p.add_argument('--key', default=os.path.join(ROOT, 'update-key.pem'))
    p.add_argument('--version', default=None, help="the version signed (default: version.h's)")
    p.add_argument('--check-key', action='store_true')
    p.add_argument('--verify', action='store_true')
    a = p.parse_args(argv)
    keys = cue_keys()
    names = ['the principal', 'the reserve']
    if a.check_key:
        pub = public_bytes(load_key(a.key))
        if pub in keys:
            print('%s: %s key Cue carries' % (a.key, names[keys.index(pub)]))
            return 0
        print('%s: not a key Cue carries: Cue would refuse what it signs' % a.key)
        return 1
    if not a.installer:
        p.error('which installer?')
    version = a.version or cue_version()
    sha, size = file_facts(a.installer)
    data = message(version, os.path.basename(a.installer), sha, size)
    if a.verify:
        sig = parse_signature_file(open(a.installer + '.sig', encoding='ascii').read())
        good = [names[i] for i, k in enumerate(keys) if sig and verify(k, data, sig)]
        print('%s.sig: %s' % (a.installer, ('signed by ' + good[0] + ' key') if good else 'does NOT check: Cue would refuse it'))
        return 0 if good else 1
    key = load_key(a.key)
    pub = public_bytes(key)
    if pub not in keys:
        print('%s is not a key Cue carries: nothing signed' % a.key)
        return 1
    sig = sign(key, data)
    assert verify(pub, data, sig)
    with open(a.installer + '.sig', 'w', encoding='ascii', newline='\n') as f:
        f.write(signature_file(sig))
    print('%s.sig: version %s, %d bytes, sha256 %s, %s key. Publish it beside the installer; tag v%s'
          % (a.installer, version, size, sha, names[keys.index(pub)].split()[-1], version))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
