"""모든 시험을 돌린다.
    python tests/run.py                  단위 시험과 도구 시험
    python tests/run.py --ingame [이름…]  게임을 실제로 켜는 시험 (원본 게임이 있는 PC에서만)
"""
import argparse
import os
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / 'tools'))
import devenv


def run(name, cmd, timeout=300):
    try:
        p = subprocess.run([str(c) for c in cmd], cwd=ROOT, capture_output=True, text=True, encoding='utf-8', errors='replace', timeout=timeout)
        code, out = p.returncode, p.stdout + p.stderr
    except subprocess.TimeoutExpired as e:
        code, out = 'timeout', (e.stdout or b'').decode('utf-8', 'replace') if isinstance(e.stdout, bytes) else str(e.stdout)
    return name, code, out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--ingame', nargs='*', help='게임을 켜는 시험')
    ap.add_argument('-v', action='store_true', help='통과한 시험의 출력도 보여 준다')
    opt = ap.parse_args()

    import build
    own = Path(tempfile.gettempdir()) / f'diavo-{ROOT.name}'; own.mkdir(exist_ok=True)       # 다른 작업 폴더에서 함께 돌려도 임시 파일이 섞이지 않게
    os.environ['TMP'] = os.environ['TEMP'] = str(own)
    for name, folder in devenv.GAMES.items():   # 단위 시험이 읽어 보는 진짜 실행 파일. 없으면 그 시험은 건너뛴다
        os.environ['DIAVO_EXE_' + name.upper()] = str(folder / 'diavo.exe')
    build.generate()
    results = []
    if (build.SRC / 'main.c').exists():
        build.build_dll()
    build.build_starter()
    build.build_tests()
    with ThreadPoolExecutor(4) as pool:
        python = [sys.executable, '-X', 'utf8', '-m', 'unittest', 'discover', '-s', 'tests/tools', '-t', 'tests/tools', '-p']
        jobs = [pool.submit(run, 'tools/' + t.stem, python + [t.name]) for t in sorted((ROOT / 'tests' / 'tools').glob('test_*.py'))]     # 오래 걸리는 쪽부터. PC가 바쁘면 숨긴 데스크톱에서 ShowWindow가 창마다 2초쯤 걸려 창을 쓰는 단위 시험이 1분을 넘긴다
        jobs += [pool.submit(run, 'unit/' + e.stem, [e], 150) for e in sorted(build.TESTS.glob('test_*.exe'))
                 if (ROOT / 'tests' / 'unit' / (e.stem + '.c')).exists()]
        results = [j.result() for j in jobs]
    if opt.ingame is not None:
        checks = sorted((ROOT / 'tests' / 'ingame').glob('check_*.py'))
        checks.sort(key=lambda c: c.stem not in ('check_sound', 'check_save'))   # 오래 걸리는 것부터 시작해야 전체가 빨리 끝난다
        if opt.ingame:
            checks = [c for c in checks if c.stem.removeprefix('check_') in opt.ingame]
        with ThreadPoolExecutor(4) as pool:   # 저마다 보이지 않는 데스크톱과 복사본을 따로 쓴다
            results += pool.map(lambda c: run('ingame/' + c.stem, [sys.executable, '-X', 'utf8', c]), checks)

    bad = [r for r in results if r[1] != 0]
    for name, code, out in results:
        lines = out.strip().splitlines()
        print(('PASS' if code == 0 else 'FAIL'), name, '|', lines[-1] if lines else '')
        if code != 0 or opt.v:
            shown = lines[-200:] if opt.v else [s for s in lines[:-14] if s.startswith('FAIL')] + lines[-14:]     # 앞쪽에서 실패한 줄도 빠뜨리지 않는다
            print('\n'.join('    ' + s for s in shown))
    print(f'{len(results) - len(bad)}/{len(results)} 통과')
    return 1 if bad or not results else 0


if __name__ == '__main__':
    devenv.use_venv()
    sys.exit(main())
