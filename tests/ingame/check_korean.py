"""한국어로 켜지는지 본다. 글꼴은 PC에 등록하지 않은 상태다"""
import sys

from harness import Check, Game, available, parallel

check = Check()


def run(build):
    with Game(build, 'korean') as g:
        g.start().wait_menu()
        g.shot(f'korean-menu-{build}')
        log = (g.dir / 'diavo_lang' / 'log.txt').read_text(encoding='utf-8')
        check('strings' in log, f'-{build} 기록: ' + log.strip().replace('\r', '').replace('\n', ' / '))
        site = {'10': 0x15ffc8, 'run': 0x161168}.get(build)
        if site:
            text = g.read_at(g.u32(site), 20).split(b'\0')[0]
            check(text != '冒険に出る'.encode('cp932'), f'-{build} 메뉴 문장이 번역문을 가리킨다')
        check(g.untouched(), f'-{build} 원본 파일이 그대로다')


builds = [b for b in ('10', '03', 'run') if available(b)]
if not builds:
    print('건너뜀: 원본 게임이 없음'); sys.exit(0)
parallel(run, builds)
check.done()
