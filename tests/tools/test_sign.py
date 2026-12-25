import contextlib
import hashlib
import io
import re
import tempfile
import unittest
from pathlib import Path
from unittest import mock

import common
import sign

# P-256에서 서명을 확인하는 식. sign.py가 쓰는 Windows의 함수와 따로 계산해 본다
P, N = 2**256 - 2**224 + 2**192 + 2**96 - 1, 0xffffffff00000000ffffffffffffffffbce6faada7179e84f3b9cac2fc632551
G = 0x6b17d1f2e12c4247f8bce6e563a440f277037d812deb33a0f4a13945d898c296, 0x4fe342e2fe1a7f9b8ee7eb4a7c0f9e162bce33576b315ececbb6406837bf51f5


def add(a, b):
    if a is None or b is None:
        return a or b
    if a[0] == b[0] and (a[1] + b[1]) % P == 0:
        return None
    m = ((3 * a[0]**2 - 3) * pow(2 * a[1], -1, P) if a == b else (b[1] - a[1]) * pow(b[0] - a[0], -1, P)) % P
    x = (m * m - a[0] - b[0]) % P
    return x, (m * (a[0] - x) - a[1]) % P


def times(k, a):
    out = None
    while k:
        out = add(out, a) if k & 1 else out
        k, a = k >> 1, add(a, a)
    return out


def number(data):
    return int.from_bytes(data, 'big')


def verify(key, data, signature):
    r, s, w = number(signature[:32]), number(signature[32:]), pow(number(signature[32:]), -1, N)
    at = add(times(number(hashlib.sha256(data).digest()) * w % N, G), times(r * w % N, (number(key[:32]), number(key[32:]))))
    return at is not None and at[0] % N == r


class Sign(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory(); self.addCleanup(folder.cleanup)
        self.key = Path(folder.name) / 'sign' / 'update.key'
        patch = mock.patch.object(sign, 'KEY', self.key); patch.start(); self.addCleanup(patch.stop)

    def ask(self, *args):
        """명령을 실행하고 화면에 나온 글을 돌려준다"""
        out = io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(out):
            sign.main(list(args))
        return out.getvalue()

    def test_signature_follows_the_standard(self):
        secret = sign.new(); key, made = sign.public(secret), sign.sign(secret, b'diavolo')
        self.assertEqual((len(secret), len(key), len(made)), (104, 64, 64))
        self.assertTrue(verify(key, b'diavolo', made))
        self.assertFalse(verify(key, b'diavola', made))
        self.assertFalse(verify(sign.public(sign.new()), b'diavolo', made))

    def test_key_on_disk_is_locked(self):
        secret = sign.new(); sign.save(secret)
        self.assertEqual(sign.load(), secret)
        stored = self.key.read_bytes()
        for part in (secret[72:], secret[72:80], secret[72:].hex().encode()):
            self.assertNotIn(part, stored)

    def test_no_key_is_not_an_error(self):
        self.assertIsNone(sign.load())

    def test_new_shows_only_the_public_key_and_never_replaces_one(self):
        first, secret, second = self.ask('--new'), sign.load(), self.ask('--new')
        self.assertEqual(first, second)
        digits = re.sub(r'0x|[,\s]', '', first)
        self.assertIn(sign.public(secret).hex(), digits)
        self.assertNotIn(secret[72:].hex(), digits)
        self.assertEqual(sign.load(), secret)

    def test_backup_can_be_restored(self):
        self.ask('--new'); secret, kept = sign.load(), self.key.parent.parent / 'kept.txt'
        self.assertNotIn(secret[72:].hex(), self.ask('--backup', str(kept)))
        with self.assertRaises(SystemExit):                                 # 쓰는 열쇠가 있으면 덮어쓰지 않는다
            self.ask('--restore', str(kept))
        self.key.unlink(); self.ask('--restore', str(kept))
        self.assertEqual(sign.load(), secret)

    def test_broken_backup_is_refused(self):
        kept = self.key.parent.parent / 'kept.txt'; kept.write_text('00' * 104, encoding='ascii')
        with self.assertRaises(SystemExit):
            self.ask('--restore', str(kept))
        self.assertIsNone(sign.load())


if __name__ == '__main__':
    unittest.main()
