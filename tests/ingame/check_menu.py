"""게임 화면에 넣은 줄들: 타이틀 메뉴의 넷째 줄 「언어」, 설정 화면의 여덟째 줄 「언어」와 한국어에서만 그 아래에 나오는 「글꼴」, 「효과음 글자」

「통신 모드」 줄에서는 결정을 누르지 않고, 그래도 서버에 접속하지 못하게 막아 둔다.
"""
import configparser
import sys

from harness import MENU, Check, Game, available, parallel
import codes

check = Check()
OURS, FONT, EFFECTS = 7, 8, 9                         # 설정 화면에서 우리 줄의 번호
LEFT, RIGHT = 145, 297                                # 줄 이름이 시작하는 x, 값이 끝나는 x


def y_of(row):
    return 90 + 20 * row


def rows(g):
    """자리마다 (글, 색)"""
    return {(x, y): (text, colour) for x, y, colour, _, text in g.texts(0.2)}


def line(t, row):
    """설정 화면의 한 줄: (이름, 이름의 색, 값, 값의 색). 값은 오른쪽 끝을 맞춘다. 없으면 None"""
    y = y_of(row); value = [(text, c) for (x, at), (text, c) in t.items() if at == y and x > LEFT and x + 8 * len(codes.encode(text)) == RIGHT]
    return (*t[LEFT, y], *value[0]) if (LEFT, y) in t and value else None


def saved(g, what):
    """settings.ini에 적힌 한국어의 선택"""
    ini = configparser.ConfigParser(); ini.read(g.dir / 'diavo_lang' / 'settings.ini'); return ini.get(what, 'ko', fallback=None)


def side(im):
    """오른쪽 장비 칸"""
    s = im.width // 420; return im.crop((340 * s, 0, 420 * s, 340 * s)).tobytes()


def arrow(im, row, like=None):
    """그 줄의 화살표 자리에서 화살표처럼 회색인 점들. like를 주면 그 모양과 같은 비율"""
    s = im.width // 420; box = [im.getpixel(((112 + x) * s, (87 + 20 * row + y) * s)) for y in range(20) for x in range(25)]
    grey = {i: p for i, p in enumerate(box) if max(p) - min(p) < 12 and 110 < min(p)}
    return grey if like is None else sum(box[i] == p for i, p in like.items()) / len(like)


def bottom(im):
    """상자의 아래 선의 y. 화살표와 글 사이의 빈 세로줄에서 본다"""
    s = im.width // 420; return [y for y in range(80, 340) if im.getpixel((140 * s, y * s)) == (255, 255, 255)]


def languages(build):
    """타이틀 메뉴와 설정 화면의 「언어」"""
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
        t = rows(g); im = g.shot(f'menu-{build}-system-ko'); white = t[LEFT, y_of(0)][1]; before = side(im)
        ours = [line(t, r) for r in (OURS, FONT, EFFECTS)]
        say(ours == [('언어', white, '한국어', white), ('글꼴', white, '본고딕', white), ('효과음 글자', white, '한국어', white)], '설정 화면에 세 줄이 있다: ' + ', '.join(f'「{o[0]} … {o[2]}」' for o in ours if o))
        say(bottom(im) == [299], f'상자의 아래 선이 세 줄 내려갔다 {bottom(im)}')
        like = arrow(im, 0); say(len(like) > 100 and cursor() == 0, f'첫 줄에 화살표가 있다 (점 {len(like)}개)')
        path = []
        for key in ['UP'] * 11 + ['DOWN'] * 11:
            g.tap(key, gap=0.12); im = g.shot(); path.append((cursor(), [r for r in range(10) if arrow(im, r, like) > 0.9]))
        want = [9, 8, 7, 6, 5, 4, 3, 2, 1, 0, 9, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 0]
        say(path == [(r, [r]) for r in want], '커서와 화살표가 열 줄을 위아래로 돈다: ' + ' '.join(str(r) for r, _ in path))

        heard = g.effects(lambda: g.tap('UP', 'UP', 'UP', 'UP', 'DOWN', 'Z'))
        say(heard == ['이동'] * 5 + ['결정'], f'우리 줄로 들어가고 나오고 고를 때 다른 줄과 같은 소리가 한 번씩 난다 {heard}')
        t = rows(g); im = g.shot(f'menu-{build}-system-ja'); panel = side(im)
        say((t[LEFT, y_of(0)][0], line(t, OURS)) == ('ゲームスピード', ('言語', white, '日本語', white)) and switched(4), '고르면 화면 전체가 일본어로 바뀐다')
        say(bottom(im) == [259] and not line(t, FONT), '일본어에서는 언어 줄만 있고 상자도 그만큼이다')
        g.tap('X', 'X', gap=0.4); say(panel == side(g.shot()) != before, '오른쪽 장비 칸도 바로 일본어로 바뀐다. 메뉴를 닫은 뒤와 같은 모습이다')
        g.open_settings(); g.tap('Z', hold=0.7); t = rows(g); im = g.shot(f'menu-{build}-system-en')
        say((t[LEFT, y_of(0)][0], line(t, OURS)) == ('Game speed', ('Language', white, 'English', white)) and switched(5) and cursor() == OURS, '다시 고르면 영어로 바뀌고, 누르고 있어도 한 번만 바뀐다')
        say(bottom(im) == [259] and not line(t, FONT), '영어에서도 언어 줄만 있다')
        g.tap('Z'); t = rows(g); say(line(t, OURS)[0] == '언어' and line(t, EFFECTS) and bottom(g.shot()) == [299] and switched(6), '한 번 더 고르면 한국어로 돌아오고 세 줄이 된다')

        # ---- 다른 줄과 같은 색 ----
        g.tap('UP', 'UP', 'UP', 'UP', 'UP', 'UP', 'UP', 'Z'); t = rows(g); g.shot(f'menu-{build}-speed'); g.tap('X'); grey = t[LEFT, y_of(0)][1]
        say(grey != white and [line(t, r)[1::2] for r in (OURS, FONT, EFFECTS)] == [(grey, grey)] * 3, '게임 속도를 고르는 동안은 다른 줄처럼 회색이다')
        place = g.read(g.addr['place'], 1); g.write_at(g.base + g.addr['place'], b'\x63'); t = rows(g); g.write_at(g.base + g.addr['place'], place)
        say(t[LEFT, y_of(6)][1] != white == t[LEFT, y_of(OURS)][1], '통신 모드를 쓸 수 없는 곳에서는 통신 모드만 회색이다')
        t = rows(g); say(t[LEFT, y_of(6)][1] == white, '쓸 수 있는 곳에서는 통신 모드도 흰색이다')

        g.tap('UP', 'UP', 'UP', 'X'); closed = (LEFT, y_of(OURS)) not in rows(g); g.tap('Z'); t = rows(g)
        say(closed and cursor() == OURS and t[LEFT, y_of(OURS)][0] == '언어', '취소로 닫힌다. 다시 열면 커서가 「언어」에 남아 있다')
        g.tap('Z'); say(switched(7) and g.untouched(), '원본 파일은 그대로다')

        # ---- 다시 켜기 ----
        code = g.quit(); say(code == 0, f'정상으로 끝난다 (종료 코드 {code})')
        g.start().wait_menu(); say(rows(g)[45, 100][0] == '言語: 日本語', '설정 화면에서 고른 언어로 다시 켜진다')


def looks(build):
    """설정 화면의 「글꼴」과 「효과음 글자」"""
    def say(ok, text):
        return check(ok, f'-{build} {text}')

    def chosen(row, what, times):
        """그 줄에서 결정을 거듭 눌러 고른 것: [(보이는 이름, 적힌 것)]과 그때의 화면"""
        out = []
        for n in range(times):
            g.tap('Z'); out.append(((line(rows(g), row) or [None] * 3)[2], saved(g, what), g.shot(f'menu-{build}-{what}-{n}')))
        return [o[:2] for o in out], [o[2] for o in out]

    with Game(build, 'menu-looks') as g:
        cursor = lambda: g.read(g.addr['setting'], 1)[0]; words = lambda im: im.crop((120 * s, 80 * s, 300 * s, 240 * s)).tobytes()
        g.start().wait_menu(); g.begin(); g.offline(); g.open_settings(); like = arrow(g.shot(), cursor()); g.tap('X', 'X', 'X'); g.open_settings(FONT); first = g.shot(); s = first.width // 420
        names, shots = chosen(FONT, 'font', 3)
        say(names == [('나눔스퀘어', 'NanumSquareB.ttf'), ('G마켓 산스', 'GmarketSansTTFMedium.ttf'), ('본고딕', 'hangul.otf')] and cursor() == FONT, '「글꼴」에서 고를 때마다 다음 글꼴이 되고 적어 둔다: ' + ' → '.join(str(n) for n, _ in names))
        say(len({side(im) for im in shots}) == len({words(im) for im in shots}) == 3 and side(first) == side(shots[2]), '화면의 글자와 오른쪽 장비 칸이 바로 그 글꼴로 바뀐다')
        say(g.wait(lambda: g.shot().tobytes() == first.tobytes(), 2), '처음 글꼴로 돌아오면 처음과 똑같다')
        g.tap('Z', 'Z', 'DOWN'); names, _ = chosen(EFFECTS, 'effects', 3)
        say(names == [('日本語', 'ja'), ('한국어', 'ko'), ('日本語', 'ja')] and cursor() == EFFECTS, '「효과음 글자」도 고르고 적어 둔다: ' + ' → '.join(str(n) for n, _ in names))
        g.speak('ja'); t = rows(g); im = g.shot(f'menu-{build}-shorter')
        say(cursor() == OURS and arrow(im, OURS, like) > 0.9 and bottom(im) == [259] and t[LEFT, y_of(OURS)][0] == '言語', f'열째 줄에 있을 때 F9로 일본어를 고르면 커서가 마지막 줄로 온다 ({cursor()})')
        code = g.quit(); say(code == 0, f'글꼴을 바꾼 뒤에도 정상으로 끝난다 (종료 코드 {code})')
        g.start().wait_menu(); g.speak('ko'); g.begin(); g.offline(); g.open_settings(OURS); t = rows(g)
        say([(line(t, r) or [None] * 3)[2] for r in (OURS, FONT, EFFECTS)] == ['한국어', 'G마켓 산스', '日本語'] and g.untouched(), '다시 켜도 고른 대로다. 원본 파일은 그대로다')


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


builds = [b for b in ('10', '03', 'run') if available(b)]
if not builds:
    print('건너뜀: 원본 게임이 없음'); sys.exit(0)
parallel(lambda job: job[0](job[1]), [(part, b) for b in builds for part in (languages, looks, one_more)], 6)
check.done()
