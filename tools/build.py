"""로더와 단위 시험을 만든다.   python tools/build.py [--tests]"""
import argparse
import hashlib
import re
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import devenv
import export
import gen_proxy
import gen_tables
from devenv import BUILD, ROOT

GEN, OBJ, DIST, TESTS = BUILD / 'gen', BUILD / 'obj', BUILD / 'dist', BUILD / 'tests'
SRC, MINHOOK = ROOT / 'loader' / 'src', ROOT / 'loader' / 'third_party' / 'minhook'
CC = devenv.TOOLCHAIN / 'i686-w64-mingw32-clang.exe'
FLAGS = ['-std=c11', '-O2', '-Wall', '-Wextra', '-Werror', '-Wno-unused-parameter', '-Wno-missing-braces', 
         '-D_WIN32_WINNT=0x0A00', '-DWIN32_LEAN_AND_MEAN',
         '-I', GEN, '-I', SRC, '-I', MINHOOK / 'include']
LINK = ['-static', '-Wl,--no-insert-timestamp', '-luser32', '-lgdi32', '-lshlwapi', '-limm32', '-lbcrypt', '-lwinhttp', '-lws2_32']


def run(*command):
    done = subprocess.run([str(c) for c in command], capture_output=True, text=True, encoding='utf-8', errors='replace')
    if done.returncode:
        raise SystemExit('빌드 실패\n' + done.stdout + done.stderr)


def cc(*args):
    run(CC, *FLAGS, *args)


def generate():
    for d in (GEN, DIST, TESTS):
        d.mkdir(parents=True, exist_ok=True)
    gen_proxy.generate(GEN)
    gen_tables.generate(GEN)


def objects(sources):
    """바뀐 것만 다시 컴파일한다"""
    OBJ.mkdir(parents=True, exist_ok=True)
    shared = max(p.stat().st_mtime for p in [*SRC.glob('*.h'), *GEN.glob('*.inc'), *GEN.glob('*.h'), *(ROOT / 'tests' / 'unit').glob('*.h'), Path(__file__)])

    def one(src):
        out = OBJ / (src.stem + '.o')
        if not out.exists() or out.stat().st_mtime < max(shared, src.stat().st_mtime):
            cc('-c', '-o', out, src, '-I', ROOT / 'tests' / 'unit', *(['-w'] if MINHOOK in src.parents else []))
        return out
    with ThreadPoolExecutor(6) as pool:
        return list(pool.map(one, sources))


def core_sources():
    """시험 실행 파일에도 함께 넣는, DLL 진입 부분을 뺀 소스"""
    return [p for p in sorted(SRC.glob('*.c')) if p.name not in ('main.c', 'proxy.c')] \
        + [MINHOOK / 'src' / n for n in ('buffer.c', 'hook.c', 'trampoline.c', 'hde/hde32.c')]


def build_dll():
    parts = objects([SRC / 'main.c', SRC / 'proxy.c', *core_sources()])
    # 파일에 이름과 설명을 넣고 기호 정보도 남긴다. 둘 다 없으면 Windows Defender가 악성으로 의심해 격리한다
    run(CC.with_name('i686-w64-mingw32-windres.exe'), SRC / 'version.rc', '-O', 'coff', '-o', OBJ / 'version.o')
    cc('-shared', '-o', DIST / 'winmm.dll', *parts, OBJ / 'version.o', GEN / 'proxy_stubs.S', GEN / 'winmm.def', *LINK)
    build_files()


def version(text):
    """머리말이나 version.h에 적힌 버전"""
    return re.search(r'(?:# version: |#define VERSION ")([\d.]+)', text)[1]


def version_txt(translation, files):
    """diavo_lang/version.txt의 내용: 버전과, 함께 배포하는 파일마다의 SHA-256. 로더가 지금 버전과 플레이어가 고친 파일을 이것으로 안다.
    files는 {압축 파일 안의 이름: 내용}"""
    sums = ''.join(f'{hashlib.sha256(data).hexdigest()}  {name}\n' for name, data in sorted(files.items()) if name != 'diavo_lang/version.txt')     # build/dist와 묶음이 같은 순서가 되게
    return f'version: {translation}\n{sums}'.encode('ascii')

def build_files():
    """DLL과 함께 넣는 것: 번역, 그림 속의 글자, 글꼴, 안내문, 라이선스"""
    import pictures                                                                         # Pillow를 쓰므로, use_venv를 부른 다음에야 불러올 수 있다
    folder = DIST / 'diavo_lang'; folder.mkdir(exist_ok=True)
    headers = {p.name.split('.')[0]: p.read_text(encoding='utf-8') for p in (ROOT / 'translations').glob('*.header.txt')}
    loader = version((SRC / 'version.h').read_text(encoding='utf-8'))

    def readme(name, lang):
        text = (ROOT / 'docs' / name).read_text(encoding='utf-8').format(translation=version(headers[lang]), loader=loader)
        return ('\ufeff' + text.replace('\n', '\r\n')).encode('utf-8')                      # 오래된 메모장에서도 바르게 열리게
    made = {'README.txt': readme('README-player.txt', 'ko'), 'README-en.txt': readme('README-player-en.txt', 'en'),
            **{p.name: p.read_bytes() for p in (ROOT / 'assets').glob('*.[ot]tf')}, 'LICENSE-font.txt': (ROOT / 'assets' / 'OFL.txt').read_bytes(),
            'LICENSE-MinHook.txt': (MINHOOK / 'LICENSE.txt').read_bytes(), **pictures.build()}
    for old in folder.iterdir():                                                            # 이름이 바뀐 옛 파일이 남지 않게
        if old.name not in made:
            old.unlink()
    for name, data in made.items():
        (folder / name).write_bytes(data)
    for lang in headers:
        export.main(lang)
    shipped = {'winmm.dll': (DIST / 'winmm.dll').read_bytes(), **{f'diavo_lang/{p.name}': p.read_bytes() for p in folder.iterdir()}}
    (folder / 'version.txt').write_bytes(version_txt(version(headers['ko']), shipped))     # 다른 파일을 모두 만든 뒤에


def build_tests():
    core, tests = objects(core_sources()), objects(sorted((ROOT / 'tests' / 'unit').glob('test_*.c')))
    with ThreadPoolExecutor(6) as pool:
        list(pool.map(lambda o: cc('-o', TESTS / (o.stem + '.exe'), o, *core, *LINK), tests))


if __name__ == '__main__':
    devenv.use_venv()
    ap = argparse.ArgumentParser()
    ap.add_argument('--tests', action='store_true', help='단위 시험도 만든다')
    opt = ap.parse_args()
    generate()
    build_dll()
    if opt.tests:
        build_tests()
    print('만듦:', DIST / 'winmm.dll')
