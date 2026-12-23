"""로더를 넣어도 음악과 효과음이 원본과 같이 나는지. 로더가 winmm.dll 자리에 들어가므로 음악 명령은 모두 로더를 지나간다"""
import time

from harness import Check, Game, available

check = Check()


def listen(build, loader, music):
    """타이틀 메뉴에서 가만히 있을 때와 커서를 움직일 때의 가장 큰 소리, 메뉴까지 걸린 시간"""
    with Game(build, 'sound', loader=loader, music=music) as g:
        t = time.time(); g.start().wait_menu(); t = time.time() - t
        still = max(g.loudness(4)); moving = max(g.loudness(1.5, lambda: g.tap('DOWN', 'UP', gap=0.4)))
        check(g.quit() == 0, f'-{build} {"로더" if loader else "원본"}: 정상으로 끝남')
        return still, moving, t


for build in ('10', '03'):          # 음악을 켠 게임은 한 번에 하나만. 여럿이면 서로 음악 장치를 기다린다
    if available(build):
        original, _, before = listen(build, False, True)
        still, _, after = listen(build, True, True)
        silent, effect, _ = listen(build, True, False)
        # 같은 원본도 곡의 어느 4초를 재느냐에 따라 0.81~1.01로 달라진다. 소리가 없거나 크게 달라진 것만 잡는다
        check(min(original, still) > 0.03 and 0.67 < still / original < 1.5, f'-{build} 음악 크기: 원본 {original:.2f}, 로더 {still:.2f}')
        check(silent < 0.001 and effect > 0.003, f'-{build} 음악을 끄면 조용하고({silent:.3f}) 커서를 움직이면 효과음이 난다({effect:.3f})')
        check(after < before + 10, f'-{build} 음악을 켠 채 메뉴까지: 원본 {before:.1f}초, 로더 {after:.1f}초')
check.done()
