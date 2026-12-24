"""F6을 누르면 게임이 장비를 적는 disc.txt: 한국어면 메모장에서 읽을 수 있는 UTF-8, 일본어면 원본과 똑같은 파일"""
import sys
import time

from harness import Check, Game, available, japanese_codepage, parallel
import devenv

check = Check()
if not (available('10') and devenv.SAVES.exists()):
    print('건너뜀: 원본 게임이나 던전 저장 파일이 없음'); sys.exit(0)


def write(how):
    with Game('10', 'disc-' + how, loader=how != 'none', saves={p.name: p for p in devenv.SAVES.glob('0*.dat')}) as g:
        if how == 'ja':
            (g.dir / 'diavo_lang' / 'settings.ini').write_text('[loader]\nlanguage=ja\n', encoding='ascii')
        g.start(japanese_codepage if how == 'none' else None).wait_menu().begin(); time.sleep(0.8); g.tap('F6')
        path = g.dir / 'disc.txt'; g.wait(path.exists, 3); time.sleep(0.5); return path.read_bytes()


original, japanese, korean = parallel(write, ['none', 'ja', 'ko'])
check(japanese == original and '攻撃'.encode('cp932') in original, f'일본어일 때는 원본과 같은 파일이다 ({len(original)}바이트)')
text = korean.decode('utf-8-sig', 'replace')
check(korean.startswith(b'\xef\xbb\xbf') and '데스 서틴' in text and '\ufffd' not in text and '?' not in text, '한국어일 때는 메모장에서 읽을 수 있다: ' + ' / '.join(text.split()))
check.done()
