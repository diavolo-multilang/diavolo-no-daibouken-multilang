"""일부러 너무 긴 문장: 모든 번역을 길게 늘려도 게임이 꺼지지 않고, 자른 문장이 기록에 남는지"""
import sys

from harness import Check, Game, available, parallel

check = Check()


def longer(size):
    def prepare(folder):
        path = folder / 'diavo_lang' / 'ko.txt'; lines = path.read_text(encoding='utf-8-sig').splitlines()
        path.write_text('\n'.join(x + '가나다라마' * (size // 10) if '\t' in x and x[0] != '#' else x for x in lines), encoding='utf-8-sig')
    return prepare


def play(job):
    build, size = job; what = f'-{build} 모든 문장을 {size}바이트씩 늘려도'
    with Game(build, f'long-{size}', prepare=longer(size)) as g:
        try:
            g.start().wait_menu(); g.begin()                              # 도입부의 대사를 지나 집까지
            for keys in ('A Z X X', 'A RIGHT Z X X', 'A DOWN Z X X', 'A RIGHT DOWN Z DOWN Z X X', 'A RIGHT DOWN Z DOWN DOWN Z X X X', 'A RIGHT DOWN Z UP UP Z X X X', 'S', 'LEFT LEFT Z', 'DOWN Z Z'):
                g.tap(*keys.split(), hold=0.05, gap=0.12)
            g.shot(f'long-{build}-{size}'); code = g.quit()
        except AssertionError as e:
            code = e
        check(code == 0, f'{what} 도입부와 메뉴를 지나 정상으로 끝난다 ({code})')
        cut = g.log().count('too long, cut to'); check(0 < cut <= 256, f'{what} 기록에 남는다: 자른 문장 {cut}개')


jobs = [(b, n) for b in ('10', '03', 'run') if available(b) for n in (30, 2000)]
if not jobs:
    print('건너뜀: 원본 게임이 없음'); sys.exit(0)
parallel(play, jobs)
check.done()
