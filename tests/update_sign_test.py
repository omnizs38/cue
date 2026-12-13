#!/usr/bin/env python3
"""(1.5, security) Updates signed by the author, the Python half (tools/sign_update.py):
the message is the same text Cue builds (tests/update_sign_test.cpp holds it too), the two keys
in src/core/update_sign.cpp are points of the P-256 curve, a signature made here checks and a
changed one does not, the Windows test's vector checks here too, and no private key is in the
repository."""
import hashlib
import os
import re
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, 'tools'))
try:
    import cryptography  # noqa: F401
except ImportError:
    print('update_sign_test.py: skipped (no Python cryptography here)')
    sys.exit(0)
import sign_update as su  # noqa: E402
from cryptography.hazmat.primitives.asymmetric import ec  # noqa: E402

n = 0
ab = 'ab' * 32
assert su.message('1.6', 'Cue-1.6-Setup.exe', ab, 4242) == (
    'cue-update-v1\nversion=1.6\nasset=Cue-1.6-Setup.exe\nsha256=' + ab + '\nsize=4242\n').encode()
n += 1
for bad in (('1.6\n', 'a.exe', ab, 1), ('1.6', '', ab, 1), ('1.6', 'a.exe', ab.upper(), 1), ('1.6', 'a.exe', ab, 0)):
    try:
        su.message(*bad)
        raise AssertionError('signed %r' % (bad,))
    except ValueError:
        pass
n += 1

keys = su.cue_keys()
assert len(keys) == 2 and keys[0] != keys[1]
for k in keys:  # (public_key() refuses a point that is not on the curve)
    ec.EllipticCurvePublicNumbers(int.from_bytes(k[:32], 'big'), int.from_bytes(k[32:], 'big'), ec.SECP256R1()).public_key()
n += 1

# a key made here: signs, checks; a changed bit, message or key does not
key = ec.generate_private_key(ec.SECP256R1())
pub = su.public_bytes(key)
data = su.message('1.6', 'Cue-1.6-Setup.exe', ab, 4242)
sig = su.sign(key, data)
assert len(sig) == 64 and su.verify(pub, data, sig)
assert not su.verify(pub, data.replace(b'4242', b'4243'), sig)
assert not su.verify(pub, data, sig[:63] + bytes([sig[63] ^ 1]))
assert not any(su.verify(k, data, sig) for k in keys)
assert su.parse_signature_file(su.signature_file(sig)) == sig and len(su.signature_file(sig)) == 143
assert su.parse_signature_file('cue-update-v1 ' + sig.hex() + ' \n') is None
n += 1

# the Windows test's vector (tests/update_verify_win_test.cpp) checks here too
src = open(os.path.join(ROOT, 'tests', 'update_verify_win_test.cpp'), encoding='utf-8').read()
vkey, vsig = re.findall(r'bytes64\("([0-9a-f]{128})"\)', src)
vhash = re.search(r'== "([0-9a-f]{64})"', src).group(1)
assert hashlib.sha256(data).hexdigest() == vhash
assert su.verify(bytes.fromhex(vkey), data, bytes.fromhex(vsig))
n += 1

# the tool end to end: refuses a key Cue does not carry, signs nothing
with tempfile.TemporaryDirectory() as d:
    from cryptography.hazmat.primitives import serialization
    pem = os.path.join(d, 'k.pem')
    open(pem, 'wb').write(key.private_bytes(serialization.Encoding.PEM, serialization.PrivateFormat.PKCS8,
                                            serialization.NoEncryption()))
    exe = os.path.join(d, 'Cue-1.6-Setup.exe')
    open(exe, 'wb').write(b'MZ' + os.urandom(5000))
    r = subprocess.run([sys.executable, os.path.join(ROOT, 'tools', 'sign_update.py'), '--key', pem, exe], capture_output=True)
    assert r.returncode == 1 and not os.path.exists(exe + '.sig')
    r = subprocess.run([sys.executable, os.path.join(ROOT, 'tools', 'sign_update.py'), '--check-key', '--key', pem], capture_output=True)
    assert r.returncode == 1
n += 1

# no private key in the repository, and the usual place for it is ignored
listed = subprocess.run(['git', 'ls-files'], cwd=ROOT, capture_output=True, text=True).stdout.split('\n')
assert not any(f.endswith(('.pem', '.key')) and f != 'osdb.key' for f in listed)
for f in listed:
    if f and os.path.isfile(os.path.join(ROOT, f)) and os.path.getsize(os.path.join(ROOT, f)) < 4_000_000:
        assert b'PRIVATE KEY-----' not in open(os.path.join(ROOT, f), 'rb').read() or f.startswith('tests/'), f
assert '/update-key.pem' in open(os.path.join(ROOT, '.gitignore'), encoding='utf-8').read()
n += 1
print('Updates signed by the author, Python half: the same message, the keys on the curve, sign and check, '
      "the Windows vector, the tool refuses other keys, no private key kept (%d checks) passed" % n)
