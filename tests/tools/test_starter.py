"""Diavolo-Starter.exe의 PE 구조·권한·매니페스트·리소스·재현성·패키징 불변식을 검증한다"""
import ctypes as C
import ctypes.wintypes as W
import hashlib
import io
import re
import struct
import tempfile
import unittest
import zipfile
from pathlib import Path

import common
import build
import package
from devenv import BUILD

STARTER = BUILD / 'Diavolo-Starter.exe'
FORBIDDEN_NAME_WORDS = ('setup', 'install', 'update', 'patch')
FORBIDDEN_DLLS = {'winhttp.dll', 'ws2_32.dll', 'wininet.dll', 'urlmon.dll', 'dnsapi.dll', 'wsock32.dll'}
FORBIDDEN_FUNCS = ('RegSet', 'RegCreate', 'RegDelete', 'ShellExecute', 'WinExec', 'URLDownload', 'WinHttp', 'InternetOpen')


def pe_imports(data):
    """32비트 PE의 가져오기 표 {dll_lower: [func, ...]}"""
    pe = struct.unpack_from('<I', data, 0x3c)[0]
    nsec = struct.unpack_from('<H', data, pe + 6)[0]
    opt = struct.unpack_from('<H', data, pe + 20)[0]
    imp_rva, _ = struct.unpack_from('<II', data, pe + 24 + 96 + 8)
    secs = [struct.unpack_from('<IIII', data, pe + 24 + opt + i * 40 + 8) for i in range(nsec)]

    def rva2off(rva):
        for vs, va, rs, rp in secs:
            if va <= rva < va + max(vs, rs):
                return rp + (rva - va)
        raise ValueError(hex(rva))

    def cstr(off):
        return data[off:data.index(b'\0', off)].decode('ascii', 'replace')

    out = {}
    pos = rva2off(imp_rva)
    while True:
        ilt, _, _, name_rva, ft = struct.unpack_from('<IIIII', data, pos)
        if not name_rva:
            break
        dll = cstr(rva2off(name_rva)).lower()
        funcs, tpos = [], rva2off(ilt or ft)
        while True:
            val, = struct.unpack_from('<I', data, tpos)
            if not val:
                break
            funcs.append(f'ord#{val & 0xFFFF}' if val & 0x80000000 else cstr(rva2off(val) + 2))
            tpos += 4
        out[dll] = funcs
        pos += 20
    return out


def version_info(path, name):
    v = C.WinDLL('version'); n = v.GetFileVersionInfoSizeW(str(path), None)
    if not n:
        return None
    buf = C.create_string_buffer(n); v.GetFileVersionInfoW(str(path), 0, n, buf)
    at, size = C.c_wchar_p(), C.c_uint()
    return at.value if v.VerQueryValueW(buf, f'\\StringFileInfo\\040904B0\\{name}', C.byref(at), C.byref(size)) else None


def load_rcdata(path, res_id, res_type=10):
    k32 = C.WinDLL('kernel32', use_last_error=True)
    k32.LoadLibraryExW.restype = W.HMODULE
    k32.FindResourceW.restype = W.HRSRC
    k32.FindResourceW.argtypes = [W.HMODULE, C.c_void_p, C.c_void_p]
    k32.LoadResource.restype = W.HGLOBAL
    k32.LoadResource.argtypes = [W.HMODULE, W.HRSRC]
    k32.LockResource.restype = C.c_void_p
    k32.LockResource.argtypes = [W.HGLOBAL]
    k32.SizeofResource.restype = W.DWORD
    k32.SizeofResource.argtypes = [W.HMODULE, W.HRSRC]
    k32.FreeLibrary.argtypes = [W.HMODULE]
    mod = k32.LoadLibraryExW(str(path), None, 0x2)  # LOAD_LIBRARY_AS_DATAFILE
    assert mod
    try:
        r = k32.FindResourceW(mod, C.c_void_p(res_id), C.c_void_p(res_type))
        if not r:
            return None
        sz = k32.SizeofResource(mod, r)
        ptr = k32.LockResource(k32.LoadResource(mod, r))
        return C.string_at(ptr, sz)
    finally:
        k32.FreeLibrary(mod)


class StarterBinary(unittest.TestCase):
    def test_pe_architecture_gui_symbols_and_safe_name(self):
        self.assertTrue(STARTER.exists())
        for w in FORBIDDEN_NAME_WORDS:
            self.assertNotIn(w, STARTER.name.lower())
        data = STARTER.read_bytes()
        pe = struct.unpack_from('<I', data, 0x3c)[0]
        self.assertEqual(struct.unpack_from('<H', data, pe + 4)[0], 0x014c)          # i386 32-bit
        self.assertEqual(struct.unpack_from('<H', data, pe + 24 + 68)[0], 2)         # IMAGE_SUBSYSTEM_WINDOWS_GUI
        self.assertGreater(struct.unpack_from('<I', data, pe + 16)[0], 100)          # 기호 정보 유지

    def test_no_network_registry_or_shell_exec_imports(self):
        imps = pe_imports(STARTER.read_bytes())
        self.assertEqual(set(imps) & FORBIDDEN_DLLS, set())
        all_funcs = [f for funcs in imps.values() for f in funcs]
        for bad in FORBIDDEN_FUNCS:
            self.assertEqual([f for f in all_funcs if f.startswith(bad)], [], f'금지된 가져오기: {bad}')

    def test_manifest_has_asinvoker_dpi_utf8_and_common_controls(self):
        manifest = load_rcdata(STARTER, 1, 24)
        self.assertIsNotNone(manifest)
        text = manifest.decode('utf-8')
        for want in ('level="asInvoker"', 'Microsoft.Windows.Common-Controls', 'dpiAware', 'PerMonitorV2', 'UTF-8', 'longPathAware'):
            self.assertIn(want, text)

    def test_version_info_and_no_personal_or_pc_paths(self):
        self.assertIn('Diavolo no Daibouken', version_info(STARTER, 'FileDescription') or '')
        self.assertEqual(version_info(STARTER, 'OriginalFilename'), 'Diavolo-Starter.exe')
        for w in FORBIDDEN_NAME_WORDS:
            self.assertNotIn(w, (version_info(STARTER, 'InternalName') or '').lower())
            self.assertNotIn(w, (version_info(STARTER, 'OriginalFilename') or '').lower())
        source = (common.ROOT / 'loader' / 'src' / 'version.h').read_text(encoding='utf-8')
        self.assertIn(f'#define VERSION "{version_info(STARTER, "FileVersion")}"', source)
        data = STARTER.read_bytes().lower()
        for word in ('\\users\\', '/users/', Path.home().name, common.ROOT.name):
            for enc in ('utf-8', 'utf-16-le'):
                self.assertNotIn(word.lower().encode(enc), data)

    def test_embedded_zip_matches_package_and_has_no_game_files(self):
        raw = load_rcdata(STARTER, 101, 10)
        self.assertIsNotNone(raw)
        with zipfile.ZipFile(io.BytesIO(raw)) as z:
            names = set(z.namelist())
        self.assertEqual(names, set(package.FILES) | {'diavo_lang/version.txt'})
        self.assertNotIn('diavo.exe', {n.lower() for n in names})
        self.assertNotIn('data.dat', {n.lower() for n in names})

    def test_package_make_starter_embeds_exact_zip_and_is_reproducible(self):
        with tempfile.TemporaryDirectory() as td:
            d = Path(td)
            z = package.make(scan=False, folder=d)
            s1 = package.make_starter(z, scan=False, out=d / 's1.exe')
            s2 = package.make_starter(z, scan=False, out=d / 's2.exe')
            self.assertEqual(hashlib.sha256(s1.read_bytes()).hexdigest(), hashlib.sha256(s2.read_bytes()).hexdigest())
            self.assertEqual(load_rcdata(s1, 101, 10), z.read_bytes())
            # 일반 업데이트 묶음에는 도우미가 들어 있지 않다 (2026.12.5 호환)
            with zipfile.ZipFile(z) as zf:
                self.assertEqual(set(zf.namelist()), set(package.FILES) | {'diavo_lang/version.txt'})


if __name__ == '__main__':
    unittest.main()
