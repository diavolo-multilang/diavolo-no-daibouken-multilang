"""배포 묶음을 만든다.   python tools/package.py  →  build/diavolo-multilang-<번역 버전>.zip"""
import hashlib
import os
import subprocess
import sys
import zipfile
from pathlib import Path

import build
import devenv
import export
import tsv
from devenv import BUILD, ROOT

FILES = ('winmm.dll', 'diavo_lang/ko.txt', 'diavo_lang/en.txt', 'diavo_lang/ko.pic', 'diavo_lang/en.pic',
         'diavo_lang/hangul.otf', 'diavo_lang/NanumSquareB.ttf', 'diavo_lang/GmarketSansTTFMedium.ttf',
         'diavo_lang/README.txt', 'diavo_lang/README-en.txt', 'diavo_lang/LICENSE-font.txt', 'diavo_lang/LICENSE-MinHook.txt')


def threats(output):
    """Defender의 검사 결과에서 탐지한 이름"""
    return [line.split(':', 1)[1].strip() for line in output.splitlines() if line.startswith('Threat  ')]


def scan_with_defender(path):
    """Windows Defender로 검사만 한다. 탐지되면 멈춘다. 이용자의 PC에서 격리될 파일을 내보내지 않기 위해서다"""
    tools = sorted(Path(os.environ['ProgramData'], 'Microsoft', 'Windows Defender', 'Platform').glob('*/MpCmdRun.exe'))
    if not tools:
        return print('알림: Windows Defender가 없어 검사하지 못했다')
    done = subprocess.run([str(tools[-1]), '-Scan', '-ScanType', '3', '-File', str(path), '-DisableRemediation'], capture_output=True, text=True, errors='replace')
    if threats(done.stdout) or done.returncode or not path.exists():
        raise SystemExit(f'Windows Defender가 막는다. 배포하지 말 것: {threats(done.stdout) or done.stdout.strip()[-300:]}')
    print('Windows Defender: 탐지 없음')


def make(rows=None, scan=True, folder=BUILD):
    """이미 만들어 둔 build/dist를 묶는다. 번역 표에 오류가 있으면 만들지 않는다"""
    header = (ROOT / 'translations' / 'ko.header.txt').read_text(encoding='utf-8')
    export.build(rows or tsv.load(), 'ko', header)
    version = build.version(header)
    year, month, _ = map(int, version.split('.'))
    out = folder / f'diavolo-multilang-{version}.zip'
    with zipfile.ZipFile(out, 'w', zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for name in FILES:                                                     # 날짜를 고정해, 같은 소스에서 언제나 같은 파일이 나오게 한다
            info = zipfile.ZipInfo(name, (year, month, 1, 0, 0, 0)); info.compress_type = zipfile.ZIP_DEFLATED
            z.writestr(info, (build.DIST / name).read_bytes())
    if scan:
        scan_with_defender(out)
    return out


def main():
    build.generate(); build.build_dll()
    out = make()
    print('만듦:', out.relative_to(ROOT), f'({out.stat().st_size:,}바이트)')
    for name, path in ((out.name, out), ('winmm.dll', build.DIST / 'winmm.dll')):
        print('SHA-256', hashlib.sha256(path.read_bytes()).hexdigest(), name)


if __name__ == '__main__':
    devenv.use_venv()
    main()
