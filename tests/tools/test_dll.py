import ctypes as C
import struct
import unittest
from pathlib import Path

import common
from devenv import BUILD

DLL = BUILD / 'dist' / 'winmm.dll'


def info(name):
    """파일 속성의 「자세히」에 보이는 값"""
    v = C.WinDLL('version'); n = v.GetFileVersionInfoSizeW(str(DLL), None)
    if not n:
        return None
    data = C.create_string_buffer(n); v.GetFileVersionInfoW(str(DLL), 0, n, data)
    at, size = C.c_wchar_p(), C.c_uint()
    return at.value if v.VerQueryValueW(data, f'\\StringFileInfo\\040904B0\\{name}', C.byref(at), C.byref(size)) else None


class Dll(unittest.TestCase):
    """이름도 설명도 없는 winmm.dll은 백신이 악성으로 의심한다 (Defender가 실제로 Wacatac.H!ml로 격리했다)"""

    def test_says_what_it_is(self):
        self.assertIn('Diavolo no Daibouken', info('FileDescription') or '')
        self.assertEqual(info('OriginalFilename'), 'winmm.dll')

    def test_version_is_the_one_in_the_log(self):
        source = (common.ROOT / 'loader' / 'src' / 'version.h').read_text(encoding='utf-8')
        self.assertIn(f'#define VERSION "{info("FileVersion")}"', source)

    def test_has_nothing_about_this_pc(self):
        data = DLL.read_bytes().lower()
        for word in ('\\users\\', '/users/', Path.home().name, common.ROOT.name):
            for code in ('utf-8', 'utf-16-le'):
                self.assertNotIn(word.lower().encode(code), data)

    def test_symbols_are_kept(self):
        data = DLL.read_bytes(); pe = struct.unpack_from('<I', data, 0x3c)[0]
        self.assertGreater(struct.unpack_from('<I', data, pe + 16)[0], 100)
