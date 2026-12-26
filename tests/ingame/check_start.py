"""대리 DLL만 넣어도 두 빌드가 켜지고 타이틀 메뉴까지 가는지"""
from harness import Check, Game, available, parallel

check = Check()


def run(build):
    with Game(build, 'start') as g:
        g.start().wait_menu()
        colours = len(g.shot(f'start_{build}').resize((84, 68)).getcolors(100000) or [])
        check(g.alive(), f'-{build} 켜짐, 메뉴 도달')
        check(colours > 100, f'-{build} 화면이 그려짐 (색 {colours}가지)')
        g.close()
        check(g.untouched(), f'-{build} 원본 파일이 그대로')


parallel(run, [b for b in ('10', '03', 'run') if available(b)])
check.done()
