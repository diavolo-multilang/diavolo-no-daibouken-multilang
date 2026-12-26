"""배포 묶음을 만든다.   python tools/package.py  →  build/diavolo-multilang-<번역 버전>.zip과, 서명 열쇠가 있으면 build/update.txt
update.txt를 배포판에 함께 올리면 게임 안에서 새 번역을 알리고 받는다. 소식은 docs/news.txt에 적는다"""
import hashlib
import os
import subprocess
import sys
import zipfile
from pathlib import Path

import build
import devenv
import export
import sign
import tsv
from devenv import BUILD, ROOT

FILES = ('winmm.dll', 'diavo_lang/ko.txt', 'diavo_lang/en.txt', 'diavo_lang/ko.pic', 'diavo_lang/en.pic',
         'diavo_lang/hangul.otf', 'diavo_lang/NanumSquareB.ttf', 'diavo_lang/GmarketSansTTFMedium.ttf',
         'diavo_lang/README.txt', 'diavo_lang/README-en.txt', 'diavo_lang/LICENSE-font.txt', 'diavo_lang/LICENSE-MinHook.txt')
NEWS = ROOT / 'docs' / 'news.txt'
LANGUAGES = ('ko', 'en', 'ja')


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


def news(version, path=NEWS):
    """업데이트 창에 보일 소식 줄들. 버전이 다르거나, 빠진 말이 있거나, 창에 넘치면 멈춘다"""
    first, *lines = [s.rstrip() for s in path.read_text(encoding='utf-8-sig').splitlines() if s.strip()] or ['']
    if first != f'version: {version}':
        raise SystemExit(f'{path.name}의 첫 줄이 「version: {version}」이 아니다. 이번 판의 소식을 적을 것')
    said = [s.partition(': ') for s in lines]
    for lang, _, text in said:
        if lang not in LANGUAGES or not text or len(text) > 60:
            raise SystemExit(f'{path.name}: 「ko: 」「en: 」「ja: 」로 시작하고 60자를 넘지 않아야 한다: {lang} {text}')
    for lang in LANGUAGES:
        if not 1 <= sum(s[0] == lang for s in said) <= 4:
            raise SystemExit(f'{path.name}: {lang} 줄은 하나에서 넷까지')
    return lines

def make(rows=None, scan=True, folder=BUILD, notes=NEWS):
    """이미 만들어 둔 build/dist를 묶는다. 번역 표에 오류가 있거나 소식이 없으면 만들지 않는다"""
    header = (ROOT / 'translations' / 'ko.header.txt').read_text(encoding='utf-8')
    export.build(rows or tsv.load(), 'ko', header)
    version = build.version(header)
    news(version, notes)
    year, month, _ = map(int, version.split('.'))
    out = folder / f'diavolo-multilang-{version}.zip'
    files = {name: (build.DIST / name).read_bytes() for name in FILES}
    files['diavo_lang/version.txt'] = build.version_txt(version, files)     # 묶는 바로 그 내용으로 만들어 어긋날 수 없게
    with zipfile.ZipFile(out, 'w', zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for name, data in files.items():                                       # 날짜를 고정해, 같은 소스에서 언제나 같은 파일이 나오게 한다
            info = zipfile.ZipInfo(name, (year, month, 1, 0, 0, 0)); info.compress_type = zipfile.ZIP_DEFLATED
            z.writestr(info, data)
    if scan:
        scan_with_defender(out)
    return out


def announce(zip_path, secret, notes=NEWS):
    """update.txt의 내용: 이 묶음을 게임 안에서 알리고 받게 한다. 로더는 secret으로 서명한 것만 믿는다"""
    data = zip_path.read_bytes()
    with zipfile.ZipFile(zip_path) as z:
        if sign.public(secret) not in z.read('winmm.dll'):
            raise SystemExit('묶음의 winmm.dll에 이 비밀 열쇠의 공개 열쇠가 없다. 이대로 내면 깐 사람이 다음 업데이트를 받지 못한다. loader/src/source.c의 key를 볼 것')
        version = z.read('diavo_lang/version.txt').decode('ascii').split('\n')[0].removeprefix('version: ')
    if len(data) > 32 << 20:
        raise SystemExit('묶음이 32MB를 넘어 로더가 받지 않는다')
    lines = ['diavolo-multilang update 1', f'version: {version}', f'file: {zip_path.name}', f'size: {len(data)}', f'sha256: {hashlib.sha256(data).hexdigest()}']
    body = ''.join(line + '\n' for line in lines + news(version, notes)).encode('utf-8')
    return body + f'sign: {sign.sign(secret, body).hex()}\n'.encode('ascii')

def write_update(zip_path, secret):
    """zip_path 옆에 update.txt를 만든다. 지난번 것은 먼저 지워, 다른 묶음을 가리키는 것이 남지 않게 한다"""
    path = zip_path.with_name('update.txt')
    path.unlink(missing_ok=True)
    if secret is None:
        return print('update.txt를 만들지 않았다: 게임 안 업데이트에는 서명이 필요하다. 열쇠는 python tools/sign.py --new로 만든다')
    path.write_bytes(announce(zip_path, secret))
    print('만듦:', path.name)

def make_starter(zip_path, scan=True, out=BUILD / 'Diavolo-Starter.exe'):
    """완성된 번역 묶음을 품은 Diavolo-Starter.exe를 만들고 백신 검사한다"""
    starter = build.build_starter(zip_path=zip_path, out=out)
    if scan and starter:
        scan_with_defender(starter)
    return starter


def main():
    (BUILD / 'update.txt').unlink(missing_ok=True)                             # 만들다 멈춰도 지난번 것이 남지 않게
    build.generate(); build.build_dll()
    out = make()
    print('만듦:', out.relative_to(ROOT), f'({out.stat().st_size:,}바이트)')
    write_update(out, sign.load())
    starter = make_starter(out)
    if starter:
        print('만듦:', starter.relative_to(ROOT), f'({starter.stat().st_size:,}바이트)')
    items = [(out.name, out), ('winmm.dll', build.DIST / 'winmm.dll')]
    if starter:
        items.append((starter.name, starter))
    for name, path in items:
        print('SHA-256', hashlib.sha256(path.read_bytes()).hexdigest(), name)


if __name__ == '__main__':
    devenv.use_venv()
    main()
