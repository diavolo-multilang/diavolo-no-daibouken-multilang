import ctypes as C
import os
import shutil
import re
import struct
import subprocess
import sys
import tempfile
import time
import unittest
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import common
import devenv
from devenv import BUILD

sys.path.insert(0, str(common.ROOT / 'tests' / 'ingame'))
import harness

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
        address = re.search(r'L"(/[^"]+/releases/)"', (common.ROOT / 'loader/src/source.c').read_text(encoding='utf-8')).group(1)
        data = data.replace(address.lower().encode('utf-16-le'), b'')       # 업데이트 주소에는 저장소 이름이 있다. GitHub에서는 폴더 이름도 그것이다
        for word in ('\\users\\', '/users/', Path.home().name, common.ROOT.name):
            for code in ('utf-8', 'utf-16-le'):
                self.assertNotIn(word.lower().encode(code), data)

    def test_symbols_are_kept(self):
        data = DLL.read_bytes(); pe = struct.unpack_from('<I', data, 0x3c)[0]
        self.assertGreater(struct.unpack_from('<I', data, pe + 16)[0], 100)


# winmm.dll을 가져오는 32비트 프로그램. 0: 그대로다, 1: GetProcAddress가 우리 것으로 바뀌어 있다
HELPER = r'''
#include <windows.h>
#include <mmsystem.h>
int main(void) {
    timeGetTime();
    void *found = (void *)GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "GetOEMCP"); HMODULE at = NULL;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCWSTR)found, &at);
    return at != GetModuleHandleW(L"kernel32.dll") && at != GetModuleHandleW(L"kernelbase.dll");
}
'''


class OtherPrograms(unittest.TestCase):
    """같은 폴더의 다른 32비트 프로그램도 우리 winmm.dll을 올린다. 게임이 아니면 함수를 바꾸지도, 안내창을 띄우지도 않는다"""

    @classmethod
    def setUpClass(cls):
        folder = tempfile.TemporaryDirectory(ignore_cleanup_errors=True); cls.addClassCleanup(folder.cleanup)
        cls.folder = Path(folder.name)
        shutil.copytree(BUILD / 'dist', cls.folder, dirs_exist_ok=True)
        (cls.folder / 'helper.c').write_text(HELPER)
        subprocess.run([str(devenv.TOOLCHAIN / 'i686-w64-mingw32-clang.exe'), '-o', str(cls.folder / 'helper.exe'), str(cls.folder / 'helper.c'), '-lwinmm'], check=True)

    def start(self, name):
        """보이지 않는 데스크톱에서 켠다. (안내창이 떴는지, 종료 코드, 기록)"""
        shutil.copyfile(self.folder / 'helper.exe', self.folder / name)
        g = harness.Game.__new__(harness.Game)
        g.dir, g.exe, g.seen, g.job, g.desktop_name = self.folder, self.folder / name, set(), harness.new_job(), f'diavo-other-{os.getpid()}-{name}'
        g.desktop = harness.u32.CreateDesktopW(g.desktop_name, None, None, 0, 0x10000000, None)

        def watch():                                    # 창을 보는 스레드는 그 데스크톱으로 옮겨 간다
            g.pi = g.spawn(); harness.k32.ResumeThread(g.pi.thread); end = time.time() + 30
            while time.time() < end and g.alive() and not g.window(harness.BOX):
                time.sleep(0.05)
            noticed = g.alive() and bool(g.window(harness.BOX))
            if noticed:
                harness.u32.PostMessageW(g.window(harness.BOX), 0x10, 0, 0)     # 닫으면 바로 끝나므로 dismiss의 기다림은 쓰지 않는다
            done = harness.k32.WaitForSingleObject(g.pi.process, 15000) == 0
            return noticed, g.exit_code() if done else None
        try:
            with ThreadPoolExecutor(1) as pool:
                noticed, code = pool.submit(watch).result()
        finally:
            g.close(); harness.k32.CloseHandle(g.job); harness.u32.CloseDesktop(g.desktop)
        return noticed, code, (self.folder / 'diavo_lang' / 'log.txt').read_text(encoding='utf-8')

    def test_leaves_another_program_alone(self):
        noticed, code, log = self.start('other.exe')
        self.assertEqual((noticed, code), (False, 0))
        self.assertIn('nothing changed', log)

    def test_still_tells_an_unknown_diavo(self):
        """다른 버전의 게임은 지금까지처럼 일본어 코드로 읽게 하고 한 번 알린다"""
        noticed, code, _ = self.start('DIAVO_old.exe')
        self.assertEqual((noticed, code), (True, 1))
