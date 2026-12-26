"""개발 도구의 위치. 도구는 저장소 밖(%LOCALAPPDATA%/diavolo-dev)에 둔다. DIAVO_DEV로 바꿀 수 있다."""
import os
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
DEV = Path(os.environ.get('DIAVO_DEV') or Path(os.environ['LOCALAPPDATA']) / 'diavolo-dev')
TOOLCHAIN = DEV / 'toolchain' / 'llvm-mingw-20261215-ucrt-x86_64' / 'bin'
PYTHON = DEV / 'venv' / 'Scripts' / 'python.exe'
BUILD = ROOT / 'build'


def use_venv():
    """개발용 파이썬이 아니면 그것으로 자신을 다시 실행한다."""
    if PYTHON.exists() and Path(sys.executable).resolve() != PYTHON.resolve():
        sys.exit(subprocess.call([str(PYTHON), '-X', 'utf8', *sys.argv]))


# 시험에만 쓰는 게임과 저장 파일. 읽기만 한다
_base = Path(os.environ.get('DIAVO_GAMES') or Path.home() / 'Downloads')
GAMES = {
    '10': _base / 'diavolo-jp-original' / 'extracted-music' / '(PCゲーム) ディアボロの大冒険 0.16 音楽付き (rr10%)',
    '03': _base / 'diavolo-jp-original' / 'extracted',
    'kr': _base / 'diavolo-kr',
}
SAVES = _base / 'diavolo trans'      # 기존 한글판으로 하던 저장 파일
# 0.16-12 The Run의 원본은 주 작업 폴더의 build/run-orig에 풀어 두었다. 작업 트리는 build/wt/ 아래에 있다
GAMES['run'] = (ROOT.parents[2] if ROOT.parent.name == 'wt' else ROOT) / 'build' / 'run-orig' / 'ディアボロの大冒険'


def write(path, text):
    """내용이 달라졌을 때만 쓴다. 그래야 바뀐 것만 다시 컴파일한다"""
    data = text.encode('utf-8')
    if not path.exists() or path.read_bytes() != data:
        path.write_bytes(data)
