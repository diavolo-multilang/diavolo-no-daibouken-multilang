"""번역 없이, 메모리에 있는 메뉴 문장만 한글 코드로 바꿔 넣어 한글이 제대로 그려지는지 본다"""
import struct
import sys

from harness import Check, Game, available
import codes

check = Check()
SITE = 0x15ffc8            # 「冒険に出る」의 주소가 적힌 명령
TEXT = '모험을 떠난다 Aあ冒'


def hangul_menu(g):
    room = g.inj + 0x800
    g.write_at(room, codes.encode(TEXT) + b'\0')
    g.write_at(g.base + SITE, struct.pack('<I', room))


if not available('10'):
    print('건너뜀: 원본 게임이 없음'); sys.exit(0)
with Game('10', 'glyph') as g:
    g.start(patch=hangul_menu).wait_menu()
    check(True, '로더를 넣고 메뉴까지 간다')
    im = g.shot('glyph-menu')
    log = (g.dir / 'diavo_lang' / 'log.txt').read_text(encoding='utf-8')
    check('not found' not in log and 'nothing' not in log, '기록: ' + log.strip().replace('\n', ' / '))
    check(g.untouched(), '원본 파일이 그대로다')
check.done()
