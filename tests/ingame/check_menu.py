"""게임 화면에 넣은 「언어」 줄: 타이틀 메뉴의 넷째 줄과 설정 화면의 여덟째 줄

「통신 모드」 줄에서는 결정을 누르지 않고, 그래도 서버에 접속하지 못하게 막아 둔다.
"""
import sys
import time

from harness import MENU, Check, Game, available, parallel

check = Check()
OURS, LEFT, RIGHT = 7, 145, 297                       # 설정 화면에서 우리 줄의 번호, 줄 이름이 시작하는 x, 값이 끝나는 x


def y_of(row):
    return 90 + 20 * row


def rows(g):
    """자리마다 (글, 색)"""
    return {(x, y): (text, colour) for x, y, colour, _, text in g.texts(0.2)}


def side(im):
    """오른쪽 장비 칸"""
    s = im.width // 420; return im.crop((340 * s, 0, 420 * s, 340 * s)).tobytes()


def arrow(im, row, like=None):
    """그 줄의 화살표 자리에서 화살표처럼 회색인 점들. like를 주면 그 모양과 같은 비율"""
    s = im.width // 420; box = [im.getpixel(((112 + x) * s, (87 + 20 * row + y) * s)) for y in range(20) for x in range(25)]
    grey = {i: p for i, p in enumerate(box) if max(p) - min(p) < 12 and 110 < min(p)}
    return grey if like is None else sum(box[i] == p for i, p in like.items()) / len(like)


def tour(build):
    def say(ok, text):
        return check(ok, f'-{build} {text}')

    def switched(times):
        """시작한 뒤로 언어를 바꾼 횟수. 켤 때 한 번 적힌다"""
        return g.log().count('language: ') == 1 + times

    with Game(build, 'menu') as g:
        # ---- 타이틀 메뉴 ----
        g.start().wait_menu(); g.shot(f'menu-{build}-title-ko'); t = rows(g)
        say(t.get((45, 100)) == ('언어: 한국어', t[45, 40][1]), f'타이틀의 넷째 줄은 다른 줄과 같은 색으로 「{t[45, 100][0]}」')
        heard = g.effects(lambda: g.choose(3)); g.shot(f'menu-{build}-title-ja'); t = rows(g)
        say(heard == ['이동'] * 3 + ['결정'], f'고를 때 오류음이 나지 않는다 {heard}')
        say((t[45, 100][0], t[45, 40][0]) == ('言語: 日本語', '冒険に出る') and switched(1), '고르면 일본어로 바뀐다')
        say('language=ja' in (g.dir / 'diavo_lang' / 'settings.ini').read_text(), '다음에 켤 때도 쓰도록 적는다')
        g.tap('Z', hold=0.7)
        t = rows(g); g.shot(f'menu-{build}-title-en')
        say((t[45, 100][0], t[45, 40][0]) == ('Language', 'Adventure') and switched(2), '다시 고르면 영어로 바뀌고, 누르고 있어도 한 번만 바뀐다. 상자를 넘지 않게 말만 보인다')
        g.tap('Z'); say(rows(g)[45, 100][0] == '언어: 한국어' and switched(3), '한 번 더 고르면 한국어로 돌아온다')
        say((g.state(), g.u32(g.addr['cursor'])) == (MENU, 3), '타이틀 메뉴에 그대로 있다')

        # ---- 설정 화면 ----
        g.begin(); g.offline()
        cursor = lambda: g.read(g.addr['setting'], 1)[0]
        g.open_settings()
        t = rows(g); im = g.shot(f'menu-{build}-system-ko'); white = t[LEFT, y_of(0)][1]; s = im.width // 420; before = side(im)
        say(t.get((LEFT, y_of(OURS))) == ('언어', white) and t.get((RIGHT - 48, y_of(OURS))) == ('한국어', white), '설정 화면의 여덟째 줄: 「언어 … 한국어」')
        say([im.getpixel((200 * s, y * s)) == (255, 255, 255) for y in (239, 258, 259, 260)] == [False, False, True, False], '상자의 아래 선이 한 줄 내려갔다')
        like = arrow(im, 0); say(len(like) > 100 and cursor() == 0, f'첫 줄에 화살표가 있다 (점 {len(like)}개)')
        path = []
        for key in ['UP'] * 9 + ['DOWN'] * 9:
            g.tap(key, gap=0.12); im = g.shot(); path.append((cursor(), [r for r in range(8) if arrow(im, r, like) > 0.9]))
        want = [7, 6, 5, 4, 3, 2, 1, 0, 7, 0, 1, 2, 3, 4, 5, 6, 7, 0]
        say(path == [(r, [r]) for r in want], '커서와 화살표가 여덟 줄을 위아래로 돈다: ' + ' '.join(str(r) for r, _ in path))

        heard = g.effects(lambda: g.tap('UP', 'UP', 'DOWN', 'DOWN', 'UP', 'Z'))
        say(heard == ['이동'] * 5 + ['결정'], f'우리 줄로 들어가고 나오고 고를 때 다른 줄과 같은 소리가 한 번씩 난다 {heard}')
        t = rows(g); panel = side(g.shot(f'menu-{build}-system-ja'))
        say((t[LEFT, y_of(0)][0], t[LEFT, y_of(OURS)][0], t[RIGHT - 48, y_of(OURS)][0]) == ('ゲームスピード', '言語', '日本語') and switched(4), '고르면 화면 전체가 일본어로 바뀐다')
        g.tap('X', 'X', gap=0.4); say(panel == side(g.shot()) != before, '오른쪽 장비 칸도 바로 일본어로 바뀐다. 메뉴를 닫은 뒤와 같은 모습이다')
        g.open_settings(); g.tap('Z', hold=0.7); t = rows(g); g.shot(f'menu-{build}-system-en')
        say((t[LEFT, y_of(0)][0], t[LEFT, y_of(OURS)][0], t[RIGHT - 56, y_of(OURS)][0]) == ('Game speed', 'Language', 'English') and switched(5) and cursor() == OURS, '다시 고르면 영어로 바뀌고, 누르고 있어도 한 번만 바뀐다')
        g.tap('Z'); say(rows(g)[LEFT, y_of(OURS)][0] == '언어' and switched(6), '한 번 더 고르면 한국어로 돌아온다')

        g.tap('DOWN', 'Z'); t = rows(g); g.shot(f'menu-{build}-speed'); g.tap('X')
        say(t[LEFT, y_of(OURS)][1] == t[RIGHT - 48, y_of(OURS)][1] == t[LEFT, y_of(0)][1] != white, '게임 속도를 고르는 동안은 다른 줄처럼 회색이다')
        place = g.read(g.addr['place'], 1); g.write_at(g.base + g.addr['place'], b'\x63'); t = rows(g); g.write_at(g.base + g.addr['place'], place)
        say(t[LEFT, y_of(6)][1] != white == t[LEFT, y_of(OURS)][1], '통신 모드를 쓸 수 없는 곳에서는 통신 모드만 회색이다')
        t = rows(g); say(t[LEFT, y_of(6)][1] == white, '쓸 수 있는 곳에서는 통신 모드도 흰색이다')

        g.tap('UP', 'X'); closed = (LEFT, y_of(OURS)) not in rows(g); g.tap('Z'); t = rows(g)
        say(closed and cursor() == OURS and t[LEFT, y_of(OURS)][0] == '언어', '취소로 닫힌다. 다시 열면 커서가 「언어」에 남아 있다')
        g.tap('Z'); say(switched(7) and g.untouched(), '원본 파일은 그대로다')

        # ---- 다시 켜기 ----
        code = g.quit(); say(code == 0, f'정상으로 끝난다 (종료 코드 {code})')
        g.start().wait_menu(); say(rows(g)[45, 100][0] == '言語: 日本語', '설정 화면에서 고른 언어로 다시 켜진다')


def one_more(build):
    """이용자가 번역 파일을 하나 더 넣었을 때"""
    def add(folder):
        (folder / 'diavo_lang' / 'fr.txt').write_text('# language: fr\n# name: Francais\n冒険に出る\tPartir\nゲームスピード\tVitesse du jeu\n', encoding='utf-8')
        (folder / 'diavo_lang' / 'settings.ini').write_text('[loader]\nlanguage=ja\n')

    with Game(build, 'menu-more', prepare=add) as g:
        g.start().wait_menu(); g.choose(3); g.tap('Z'); t = rows(g)
        check((t[45, 100][0], t[45, 40][0]) == ('Language', 'Partir'), f'-{build} 번역 파일을 더 넣으면 그 언어로도 바뀐다. 없는 말은 영어로 보인다')
        g.begin(); g.offline(); g.open_settings(OURS); seen = []
        for _ in range(4):
            t = rows(g); seen.append((t[LEFT, y_of(0)][0], t[LEFT, y_of(OURS)][0], next((v for (x, y), (v, _) in t.items() if y == y_of(OURS) and x > LEFT), ''))); g.tap('Z')
        check(seen == [('Vitesse du jeu', 'Language', 'Francais'), ('게임 속도', '언어', '한국어'), ('ゲームスピード', '言語', '日本語'), ('Game speed', 'Language', 'English')],
              f'-{build} 설정 화면에서 네 언어가 차례로 돈다: ' + ' → '.join(v for *_, v in seen))
        check(g.quit() == 0, f'-{build} 언어가 넷일 때도 정상으로 끝난다')


builds = [b for b in ('10', '03') if available(b)]
if not builds:
    print('건너뜀: 원본 게임이 없음'); sys.exit(0)
parallel(lambda job: job[0](job[1]), [(part, b) for b in builds for part in (tour, one_more)])
check.done()
