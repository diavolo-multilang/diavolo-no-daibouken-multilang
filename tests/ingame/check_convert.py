"""세이브 바꾸기가 게임 안에서 맞게 도는지. -10 던전 세이브를 -03에 넣고, -03이 저장한 것을 다시 -10에 넣는다.
창은 한 번만 뜨고 제목은 그 언어의 번역 줄과 같다. 바꾸기 전 파일은 백업 폴더에 바이트 그대로 남고,
같은 폴더에서 다시 바꾸면 백업 폴더가 하나 더 생긴다. 처음 켤 때는 언어 창이 먼저 뜬다.
다른 버전에서 온 세이브는 여섯 짝을 모두 넣어 본다. -10과 -03은 서로 바꾸고, The Run(run)이 끼면 따로 옮긴다. 세이브는 원본 게임 셋이
새 게임을 시작해 만든다. 옆 칸의 자기 세이브는 그대로 남아 불러진다.
한 번에 한 게임만 켠다. 인수로 시험을 고른다: ten_to_three, three_to_ten, first_language, fresh, cross, both, stuck.
인수가 없으면 앞의 넷만 한다. 뒤의 셋(The Run과 섞인 세이브)은 한 파일에서 다 하면 5분을 넘어 check_mixed.py가 한다."""
import re
import shutil
import struct
import sys
import tempfile
import time
from pathlib import Path

import savefile
from harness import DIALOG_WINDOW, LANG_WINDOW, ROOT, VK, Check, Game, available, ini_text, japanese_codepage, u32
import devenv

check = Check()
RECORDS = {'10': (0xC87810, 80), '03': (0xC83810, 76)}      # 게임 메모리에서 칸 300개가 있는 자리와 한 칸의 바이트 수
SIZE = {'10': 299006, '03': 297806}                         # 그 버전이 쓰는 세이브 파일의 크기
SLOT = re.compile(r'0[1-3].*\.dat$')                        # 세이브 칸 파일과 그 짝 파일(01e, 01n)
CHUNK = re.compile(r'0[1-3]\.dat$')                         # 칸 파일만. 바뀌는 것은 이것이다
FOLDER = re.compile(r'\d{4}-\d{2}-\d{2} \d{6}')             # 백업 폴더 이름: saves\<YYYY-MM-DD HHMMSS>
CLAMP = range(36, 40)                                       # 10의 이 네 바이트는 03에서 한 바이트로 줄었다가 돌아온다. 0~255 밖이면 달라질 수 있다
AT = sum(savefile.PIECES[:30])                              # 세이브 파일 안에서 칸 300개가 시작하는 자리
MOVE, DOWN, UP = 0x200, 0x201, 0x202                        # 마우스 메시지 (check_first.py와 같다)


def down(r):
    """10의 80바이트 칸을 03의 76바이트 칸으로 (build/scratch/arch/convert.py와 같다)"""
    v = struct.unpack('<i', r[36:40])[0]
    return r[:36] + r[40:73] + bytes([min(max(v, 0), 255)]) + r[73:79]


def up(r):
    """03의 76바이트 칸을 10의 80바이트 칸으로. 바이트 69가 36에서 네 바이트 수가 된다"""
    return r[:36] + struct.pack('<i', r[69]) + r[36:69] + r[70:76] + b'\0'


def to_three(data):
    """세이브 파일 하나의 칸 300개를 10에서 03 모양으로. 나머지 바이트는 그대로다"""
    return data[:AT] + b''.join(down(data[AT + 80 * i:AT + 80 * (i + 1)]) for i in range(300)) + data[AT + 300 * 80:]


def to_ten(data):
    """세이브 파일 하나의 칸 300개를 03에서 10 모양으로. 나머지 바이트는 그대로다"""
    return data[:AT] + b''.join(up(data[AT + 76 * i:AT + 76 * (i + 1)]) for i in range(300)) + data[AT + 300 * 76:]


def file_records(data):
    """세이브 파일 안의 03 칸 300개를 10의 모양으로"""
    part = data[AT:AT + 300 * 76]
    return [up(part[i:i + 76]) for i in range(0, len(part), 76)]


def records(g, build):
    """게임 메모리의 칸 300개를 10의 모양으로"""
    rva, size = RECORDS[build]
    raw = g.read(rva, 300 * size)
    return [up(r) if size == 76 else r for r in (raw[i:i + size] for i in range(0, len(raw), size))]


def sample(g, build):
    """게임 메모리를 여섯 번 읽는다. 첫 번째는 그대로 쓰고, 나머지는 게임이 스스로 바꾸는 자리를 찾는 데 쓴다"""
    snaps = [records(g, build)]
    for _ in range(5):
        time.sleep(0.4); snaps.append(records(g, build))
    return snaps


def volatile(snaps):
    """읽는 사이에 바뀐 (칸, 바이트) 자리"""
    return {(i, j) for s in snaps[1:] for i in range(300) for j in range(80) if s[i][j] != snaps[0][i][j]}


def files_of(folder):
    return {p.name: p for p in folder.iterdir() if p.is_file()}


def slots(files):
    """칸 파일과 짝 파일의 바이트. files는 이름 → 경로"""
    return {n: p.read_bytes() for n, p in files.items() if SLOT.match(n)}


def dialogs(g):
    return [w for w in g.windows() if w[1] == DIALOG_WINDOW]


def header(lang, key):
    """번역 머리글(translations/<언어>.header.txt)에서 그 키의 글. 시험은 글을 따로 적지 않고 머리글을 읽는다"""
    for line in (ROOT / 'translations' / f'{lang}.header.txt').read_text(encoding='utf-8').splitlines():
        found = re.match(rf'# {key}: (.*)$', line)
        if found:
            return found.group(1).strip()
    raise AssertionError(f'{lang} 머리글에 {key}가 없다')


def title_of(lang, key):
    """창의 제목. 일본어는 번역 파일이 없어 loader/src/lang.c에서 읽는다"""
    if lang != 'ja':
        return header(lang, key)
    return re.search(rf'\[LABEL_{key.upper()}\] = L"(.*?)"', (ROOT / 'loader' / 'src' / 'lang.c').read_text(encoding='utf-8'))[1]


def diary(lang, n):
    """n번 칸이 비었을 때 일기 목록에 나오는 줄 (translations/strings.tsv)"""
    ja = f'{"１２３"[n - 1]}： ボス日記を作る'
    if lang == 'ja':
        return ja
    rows = (line.split('\t') for line in (ROOT / 'translations' / 'strings.tsv').read_text(encoding='utf-8').splitlines())
    return next(cells[{'ko': 2, 'en': 3}[lang]] for cells in rows if cells[1:2] == [ja])


def different(a, b):
    """화면이 다른 정도(%). 언어에 따라 달라지는 오른쪽 칸은 뺀다"""
    a, b = (im.crop((0, 0, im.width * 340 // 420, im.height)).resize((340, 340)).convert('L').tobytes() for im in (a, b))
    return sum(abs(x - y) > 40 for x, y in zip(a, b)) * 100 / len(a)


def differs(mem, base, vol, allowed):
    """칸 300개를 견준다. 다른 바이트 가운데 allowed와 vol(게임이 스스로 바꾸는 자리) 밖의 것: (칸, 바이트, 메모리 값, 원래 값)"""
    return [(i, j, mem[i][j], base[i][j]) for i in range(300) for j in range(80)
            if mem[i][j] != base[i][j] and j not in allowed and (i, j) not in vol]


def dialog_once(g, name, lang, key='saves_done', then=False):
    """세이브 창이 한 번 뜨고, 제목은 그 언어의 key 줄과 같다. 확인을 누르고 창이 닫힐 때까지 기다린다.
    then이면 다음 창이 이어 뜨므로, 이 창의 제목이 사라질 때까지만 기다린다"""
    if not g.wait(lambda: dialogs(g), 40, 0.05):
        check(False, f'{name}: 세이브 창이 뜨지 않았다')
        return False
    check(len(dialogs(g)) == 1, f'{name}: 세이브 창은 한 번만 뜬다')
    title = g.title(DIALOG_WINDOW)
    check(title == title_of(lang, key), f'{name}: 창의 제목이 {lang}의 {key} 줄과 같다 「{title}」')
    g.shot(f'dialog_{name}', DIALOG_WINDOW)
    g.post_key(VK['ENTER'], DIALOG_WINDOW)
    check(g.wait(lambda: not dialogs(g) or then and g.title(DIALOG_WINDOW) != title, 10, 0.05), f'{name}: 확인을 누르면 창이 닫힌다')
    return True


def open_game(g, name):
    """켜면 세이브 창이 한 번 뜨고, 확인을 누르면 게임이 메뉴까지 간다"""
    g.start()
    if not dialog_once(g, name, 'ko'):
        return False
    g.wait_menu()
    return True


def quiet_start(g, name):
    """켜서 타이틀 메뉴까지 간다. 그동안 세이브 창이 뜨면 실패"""
    g.start()
    g.wait(lambda: dialogs(g) or g.window(), 40, 0.05)
    check(not dialogs(g), f'{name}: 세이브 창이 뜨지 않는다')
    g.wait_menu()


def check_kept(g, saves, build, name, times=1):
    """바꾸기 전 파일은 saves 폴더 밑의 백업 폴더(날짜와 시각 이름)에 바이트 그대로 남고, 로그에 바꾼 수가 그만큼 남는다.
    바뀐 칸의 짝 파일(01e, 01n)도 함께 남는다"""
    chunks = {n[:2] for n, p in saves.items() if CHUNK.match(n) and p.stat().st_size in SIZE.values() and p.stat().st_size != SIZE[build]}
    need = {n for n in saves if SLOT.match(n) and n[:2] in chunks}
    folders = sorted(f for f in (g.dir / 'diavo_lang' / 'saves').glob('*') if f.is_dir())
    names = [f.name for f in folders]
    check(len(folders) == times and all(FOLDER.fullmatch(n) for n in names), f'{name}: 백업 폴더 이름이 날짜와 시각 형식이다 {names}')
    kept = [{p.name: p.read_bytes() for p in f.iterdir()} for f in folders]
    check(kept and all(set(k) == need and all(k[n] == saves[n].read_bytes() for n in need) for k in kept),
          f'{name}: 바꾸기 전 파일이 백업 폴더에 바이트 그대로 남았다 {sorted(need)}')
    count = g.log().count(f'saves: {len(chunks)} converted from the other version')
    check(count == 1, f'{name}: 이번 켜기의 로그에 바꾼 수가 한 줄 남았다 (실제 {count}줄)')


def check_converted(g, saves, build, convert, name):
    """켜자마자 파일 폴더에 있는 바뀐 칸이 바이트 단위로 맞는지. 게임은 아직 읽기 전이다"""
    on_disk = files_of(g.dir)
    need = {n: p.read_bytes() for n, p in saves.items() if CHUNK.match(n) and p.stat().st_size != SIZE[build] and p.stat().st_size in SIZE.values()}
    check(need and all(n in on_disk and on_disk[n].read_bytes() == convert(d) for n, d in need.items()),
          f'{name}: 바뀐 칸 파일이 바이트 단위로 맞다 {sorted(need)}')


def walk_and_save(g, name):
    """몇 걸음 걷고 창을 닫아 저장한다 (check_save.py와 같다). 끝날 때의 화면과 종료 코드를 돌려준다"""
    for k in ('DOWN', 'LEFT', 'UP', 'RIGHT'):
        g.tap(k, gap=0.12, sure=False)
    scene = g.shot(f'convert_{name}_walked')
    return scene, g.quit()


def keep_saves(g, tag):
    """게임이 저장한 세이브 파일을 임시 폴더에 옮겨 둔다. 다시 켠 뒤 같은지 볼 때 쓴다"""
    folder = Path(tempfile.gettempdir()) / f'diavo-convert-{tag}'
    shutil.rmtree(folder, ignore_errors=True); folder.mkdir()
    for p in g.dir.glob('0*.dat'):
        shutil.copyfile(p, folder / p.name)
    return folder


def reference(dungeon):
    """-10 원본이 던전을 이어 한 메모리와 화면. 세이브 창이 뜨지 않고, 저장 파일은 그대로다.
    게임이 스스로 바꾸는 자리(vol)를 여러 번 읽어 찾는다"""
    with Game('10', 'convert-ref', saves=dungeon) as g:
        quiet_start(g, '-10 원본')
        g.begin(); time.sleep(1.5)
        check(slots(files_of(g.dir)) == slots(dungeon), '-10 원본: 같은 버전 세이브는 켜서 이어 해도 바이트가 그대로다')
        snaps = sample(g, '10'); vol = volatile(snaps)
        print(f'     게임이 스스로 바꾸는 자리 {len(vol)}곳은 메모리 비교에서 뺀다: {sorted(vol)[:8]}')
        recs, shot = snaps[0], g.shot('convert_ref_10')
        check(g.quit() == 0, '-10 원본이 정상으로 끝난다')
    return recs, shot, vol


def ten_to_three(dungeon, ref):
    """-10 던전을 -03에 넣는다. 창이 한 번 뜨고, 파일과 메모리가 원래와 같고, 걸어서 저장하면 -03 파일이 된다.
    같은 폴더에 -10 세이브를 다시 넣고 켜면 백업 폴더가 하나 더 생기고 두 번째도 바뀐다.
    저장한 파일의 폴더와 저장할 때의 화면을 돌려준다"""
    ref_recs, ref_shot, vol = ref
    with Game('03', 'convert-to03', saves=dungeon) as g:
        if not open_game(g, 'ten_to_three'):
            return None
        check_kept(g, dungeon, '03', 'ten_to_three')
        check_converted(g, dungeon, '03', to_three, 'ten_to_three')
        g.begin(); time.sleep(1.5)
        recs = records(g, '03'); used = sum(any(r) for r in ref_recs); bad = differs(recs, ref_recs, vol, CLAMP)
        check(used and not bad, f'-10 던전이 -03 메모리에서 원래와 같다 (쓰는 칸 {used}개, 허용 밖 {len(bad)}개 {bad[:4]})')
        check(different(ref_shot, g.shot('convert_ten_to_three')) < 3, '-03이 던전을 그린 화면이 -10 원본과 같다')
        scene, code = walk_and_save(g, 'ten_to_three')
        check(code == 0, '-03에서 걸어 다니고 창을 닫아 저장하고 끝내면 종료 코드가 0이다')
        saved = keep_saves(g, '03')
        sizes = {p.name: p.stat().st_size for p in saved.glob('0[1-3].dat')}
        check(sizes and set(sizes.values()) == {SIZE['03']}, f'-03이 저장한 칸 파일은 모두 -03 크기다 {sizes}')
        quiet_start(g, '-03이 저장한 세이브 다시 켜기')
        check(slots(files_of(g.dir)) == slots(files_of(saved)), '-03: 같은 버전 세이브는 켜도 바이트가 그대로다')
        check(g.quit() == 0, '-03 두 번째 켜기가 정상으로 끝난다')
        for n, p in dungeon.items():                # 원래 -10 세이브를 같은 폴더에 다시 넣는다
            shutil.copyfile(p, g.dir / n)
        g.start()
        if dialog_once(g, 'ten_to_three_again', 'ko'):
            check_kept(g, dungeon, '03', 'ten_to_three_again', times=2)
            check_converted(g, dungeon, '03', to_three, 'ten_to_three_again')
        g.close()
    return saved, scene


def three_to_ten(made):
    """-03이 저장한 세이브를 -10에 넣는다. 파일은 바이트 단위로 맞고, 메모리는 파일과 같아야 한다 (게임이 스스로 바꾸는 자리만 뺀다)"""
    saved, scene = made
    inputs = files_of(saved)
    with Game('10', 'convert-to10', saves=inputs) as g:
        if not open_game(g, 'three_to_ten'):
            return
        check_kept(g, inputs, '10', 'three_to_ten')
        check_converted(g, inputs, '10', to_ten, 'three_to_ten')
        g.begin(); time.sleep(1.5)
        snaps = sample(g, '10'); vol = volatile(snaps); mem = snaps[0]          # 이 게임이 불러온 뒤에 다시 잰다
        print(f'     게임이 스스로 바꾸는 자리 {len(vol)}곳은 이 메모리 비교에서 뺀다: {sorted(vol)[:8]}')
        same = [n for n, p in inputs.items() if CHUNK.match(n) and not differs(mem, file_records(p.read_bytes()), vol, ())]
        check(same, f'-03이 저장한 칸이 -10 메모리에 파일과 같게 올라왔다 {same}')
        check(different(scene, g.shot('convert_three_to_ten')) < 3, '-10이 던전을 그린 화면이 -03에서 저장할 때와 같다')
        _, code = walk_and_save(g, 'three_to_ten')
        check(code == 0, '-10에서 걸어 다니고 창을 닫아 저장하고 끝내면 종료 코드가 0이다')
        saved10 = keep_saves(g, '10')
        sizes = {p.name: p.stat().st_size for p in saved10.glob('0[1-3].dat')}
        check(sizes and set(sizes.values()) == {SIZE['10']}, f'-10이 저장한 칸 파일은 모두 -10 크기다 {sizes}')
        quiet_start(g, '-10이 저장한 세이브 다시 켜기')
        check(slots(files_of(g.dir)) == slots(files_of(saved10)), '-10: 같은 버전 세이브는 켜도 바이트가 그대로다')
        check(g.quit() == 0, '-10 두 번째 켜기가 정상으로 끝난다')


def click_row(g, row):
    """언어 창의 row번째 줄을 마우스로 누르고 놓는다 (check_first.py와 같다)"""
    for message in (DOWN, UP):
        u32.PostMessageW(g.window(LANG_WINDOW), message, int(message == DOWN), (44 + 28 * row + 14) << 16 | 60)


def first_language(dungeon):
    """처음 켜면 언어 창이 변환 창보다 먼저 뜬다. 고르기 전에는 변환 창이 없고, 고른 언어로 변환 창이 뜬다.
    업데이트 확인은 끈다. 이 시험은 언어를 고르지 않은 settings.ini로 시작한다"""
    def update_off(folder):
        (folder / 'diavo_lang' / 'settings.ini').write_bytes(b'[update]\r\ncheck=off\r\n')

    with Game('03', 'convert-first', saves=dungeon, first=True, prepare=update_off) as g:
        g.start()
        g.wait(lambda: g.window(LANG_WINDOW) or dialogs(g), 40, 0.02)
        first = bool(g.window(LANG_WINDOW)) and not dialogs(g)
        check(first, '처음 켜면 언어 창이 먼저 뜨고, 그 동안 변환 창은 없다')
        if not first:
            return
        click_row(g, 0)                                        # 줄은 English, 한국어, 日本語 순서다. 첫 줄이 English
        if not dialog_once(g, 'first_language', 'en'):
            return
        check('language=en' in ini_text(g.dir / 'diavo_lang' / 'settings.ini')[0], '고른 언어를 settings.ini에 적었다')
        check_kept(g, dungeon, '03', 'first_language')
        check_converted(g, dungeon, '03', to_three, 'first_language')
        g.close()


def fresh():
    """세이브가 없는 새 게임은 창을 띄우지 않고, 바꿀 것이 없어 diavo_lang 밑에 saves 폴더도 만들지 않는다"""
    with Game('03', 'convert-fresh') as g:
        quiet_start(g, '세이브 없는 새 게임')
        g.begin(); time.sleep(1.5)
        check(not (g.dir / 'diavo_lang' / 'saves').exists(), '세이브 없는 새 게임은 saves 폴더를 만들지 않는다')
        check(g.quit() == 0, '세이브 없는 새 게임이 정상으로 끝난다')


def home_saves(folder):
    """원본 게임 셋이 새 게임을 시작해 집에서 저장한 1번 칸의 파일. {버전: {이름: 경로}}"""
    shutil.rmtree(folder, ignore_errors=True); folder.mkdir()
    made = {}
    for build in ('10', '03', 'run'):
        with Game(build, f'convert-home-{build}', loader=False) as g:
            g.start(patch=japanese_codepage); g.wait_menu(); g.begin(); time.sleep(1.0)
            check(g.quit() == 0, f'원본 -{build}이 새 게임을 저장하고 끝난다')
            (folder / build).mkdir()
            for n, p in files_of(g.dir).items():
                if SLOT.match(n):
                    shutil.copyfile(p, folder / build / n)
        made[build] = files_of(folder / build)
        sizes = {n: p.stat().st_size for n, p in made[build].items()}
        check(sizes.get('01.dat') == SIZE.get(build, SIZE['10']), f'원본 -{build}의 세이브 {sizes}')
    return made


def slot_as(files, number):
    """1번 칸의 파일(01.dat, 01n.dat)을 number번 칸의 이름으로"""
    return {number + n[2:]: p for n, p in files.items()}


def language(lang):
    def put(folder):
        (folder / 'diavo_lang' / 'settings.ini').write_bytes(f'[loader]\r\nlanguage={lang}\r\n'.encode())
    return put


def kept_folders(g):
    """따로 둔 폴더마다의 파일 바이트"""
    return [{p.name: p.read_bytes() for p in f.iterdir()} for f in sorted((g.dir / 'diavo_lang' / 'saves').glob('*'))]


def settled(g):
    """이번 켜기에 세이브를 바꾸거나 옮긴 로그 줄"""
    return re.findall(r'saves: \d+ (?:converted|set aside)[^\n]*', g.log())


# (세이브를 만든 버전, 넣는 게임, 언어). -10과 -03은 서로 바꾸고, The Run이 끼면 옮긴다. 옮김 창은 세 언어로 본다
PAIRS = (('10', '03', 'ko'), ('03', '10', 'ko'), ('run', '10', 'ko'), ('run', '03', 'en'), ('10', 'run', 'ja'), ('03', 'run', 'ko'))
CONVERT = {('10', '03'): to_three, ('03', '10'): to_ten}


def cross(homes):
    """다른 버전의 세이브를 1번 칸에, 넣는 게임의 세이브를 2번 칸에 둔다"""
    for src, dst, lang in PAIRS:
        name, convert = f'cross_{src}_{dst}', CONVERT.get((src, dst))
        foreign, own = slot_as(homes[src], '01'), slot_as(homes[dst], '02')
        with Game(dst, name, saves={**foreign, **own}, prepare=language(lang)) as g:
            g.start()
            if not dialog_once(g, name, lang, 'saves_done' if convert else 'saves_aside'):
                continue
            g.wait_menu()
            expected = slots(own)
            if convert:
                expected |= slots(foreign) | {'01.dat': convert(foreign['01.dat'].read_bytes())}
            check(slots(files_of(g.dir)) == expected, f'{name}: 게임 폴더에 {"바꾼 1번 칸과 " if convert else ""}2번 칸만 있다 {sorted(slots(files_of(g.dir)))}')
            check(kept_folders(g) == [slots(foreign)], f'{name}: 원래의 1번 칸이 따로 둔 폴더에 바이트 그대로 있다')
            line = f'saves: 1 {"converted from the other" if convert else "set aside from another"} version'
            check(settled(g) == [line], f'{name}: 로그에 한 줄 {settled(g)}')

            g.choose(0); time.sleep(1.0)
            drawn = {t[4] for t in g.texts()}
            empty = [n for n in (1, 2, 3) if diary(lang, n) in drawn]
            check(empty == ([3] if convert else [1, 3]), f'{name}: 일기 목록에서 빈 칸은 {empty}')
            g.tap('DOWN', gap=0.3); g.tap('Z'); g.skip()
            g.shot(f'convert_{name}_slot2')
            check(slots(files_of(g.dir)) == expected, f'{name}: 2번 칸을 불러와도 파일이 바이트 그대로다')
            check(g.quit() == 0, f'{name}: 2번 칸을 저장하고 정상으로 끝난다')
            after = slots(files_of(g.dir))
            check(all(after.get(n) == d for n, d in expected.items() if n[:2] != '02') and ('01.dat' in after) == bool(convert),
                  f'{name}: 저장한 뒤에도 1번 칸은 그대로다 {sorted(after)}')

            quiet_start(g, f'{name} 다시 켜기')
            check(not settled(g) and len(kept_folders(g)) == 1 and slots(files_of(g.dir)) == after, f'{name}: 다시 켜면 아무것도 바꾸거나 옮기지 않는다')
            check(g.quit() == 0, f'{name}: 다시 켠 게임이 정상으로 끝난다')


def both(homes):
    """바꿀 것과 옮길 것이 함께 있으면 바꿈 창이 먼저, 옮김 창이 그다음이다"""
    ten, own, run = slot_as(homes['10'], '01'), slot_as(homes['03'], '02'), slot_as(homes['run'], '03')
    with Game('03', 'convert-both', saves={**ten, **own, **run}) as g:
        g.start()
        if not dialog_once(g, 'both_done', 'ko', 'saves_done', then=True) or not dialog_once(g, 'both_aside', 'ko', 'saves_aside'):
            return
        g.wait_menu()
        expected = slots(ten) | slots(own) | {'01.dat': to_three(ten['01.dat'].read_bytes())}
        check(slots(files_of(g.dir)) == expected, f'둘 다: 1번 칸은 바뀌고 3번 칸은 없다 {sorted(slots(files_of(g.dir)))}')
        check(kept_folders(g) == [slots(ten) | slots(run)], '둘 다: 원래의 1번 칸과 3번 칸이 폴더 하나에 있다')
        check(settled(g) == ['saves: 1 converted from the other version', 'saves: 1 set aside from another version'], f'둘 다: 로그 {settled(g)}')
        check(g.quit() == 0, '둘 다: 정상으로 끝난다')


def stuck(homes):
    """파일이 잡혀 옮길 수 없는 칸은 켤 때마다 창으로 알린다(바꿈, 옮김 창 다음). 게임은 켜지고 파일은 그대로다. 놓고 켜면 옮긴다"""
    held, three, run = slot_as(homes['run'], '01'), slot_as(homes['03'], '02'), slot_as(homes['run'], '03')
    line = 'saves: slot 1 is from another version but could not be set aside'
    with Game('10', 'convert-stuck', saves={**held, **three, **run}) as g:
        left = slots(held) | slots(three) | {'02.dat': to_ten(three['02.dat'].read_bytes())}
        with open(g.dir / '01.dat', 'rb'):                  # 함께 읽고 쓰게만 열어 둔다. 게임은 읽지만 옮길 수는 없다
            for lang, others in (('ko', ('saves_done', 'saves_aside')), ('en', ()), ('ja', ())):
                language(lang)(g.dir)
                g.start()
                if not all(dialog_once(g, f'stuck_{lang}_{key}', lang, key, then=True) for key in others):
                    return
                if not dialog_once(g, f'stuck_{lang}', lang, 'saves_stuck'):
                    return
                g.wait_menu()
                check(slots(files_of(g.dir)) == left, f'못 옮김 {lang}: 잡힌 1번 칸은 바이트 그대로다')
                check(line in g.log() and kept_folders(g) == [slots(three) | slots(run)], f'못 옮김 {lang}: 로그에 남고, 따로 둔 폴더는 그대로다')
                check(g.quit() == 0 and slots(files_of(g.dir)) == left, f'못 옮김 {lang}: 창을 닫으면 게임이 켜지고 정상으로 끝난다')
        g.start()
        if not dialog_once(g, 'stuck_freed', 'ja', 'saves_aside'):
            return
        g.wait_menu()
        expected = {n: d for n, d in left.items() if n[:2] != '01'}
        check(slots(files_of(g.dir)) == expected and kept_folders(g)[1:] == [slots(held)], '못 옮김: 놓고 켜면 1번 칸을 옮긴다')
        check(g.quit() == 0, '못 옮김: 옮긴 뒤 정상으로 끝난다')
        quiet_start(g, '못 옮김: 옮긴 뒤 다시 켜기')
        check(g.quit() == 0, '못 옮김: 다시 켠 게임이 정상으로 끝난다')


MIXED = ('cross', 'both', 'stuck')
CASES = ('ten_to_three', 'three_to_ten', 'first_language', 'fresh') + MIXED
DUNGEON = ('ten_to_three', 'three_to_ten', 'first_language')          # 던전 세이브가 있어야 하는 시험

def main(cases):
    dungeon = {p.name: p for p in devenv.SAVES.glob('0*.dat')}
    if not (available('10') and available('03')):
        print('건너뜀: -10과 -03 원본 게임이 있어야 한다')
        sys.exit(0)
    if [c for c in cases if c not in CASES]:
        print(f'모르는 시험: {[c for c in cases if c not in CASES]}')
        sys.exit(2)
    if not any(CHUNK.match(n) for n in dungeon):
        print('건너뜀: 던전 세이브가 없다')
        cases = [c for c in cases if c not in DUNGEON]
    if not available('run'):
        print('건너뜀: The Run 원본 게임이 없다')
        cases = [c for c in cases if c not in MIXED]
    made = None
    if {'ten_to_three', 'three_to_ten'} & set(cases):
        made = ten_to_three(dungeon, reference(dungeon))        # 한 번만 돌리고, 결과를 three_to_ten에 넘긴다
    for case in cases:
        if case == 'three_to_ten' and made:
            three_to_ten(made)
        elif case == 'first_language':
            first_language(dungeon)
        elif case == 'fresh':
            fresh()
    if set(MIXED) & set(cases):
        homes = home_saves(Path(tempfile.gettempdir()) / 'diavo-convert-home')
        for case in cases:
            if case == 'cross':
                cross(homes)
            elif case == 'both':
                both(homes)
            elif case == 'stuck':
                stuck(homes)
    for tag in ('03', '10', 'home'):
        shutil.rmtree(Path(tempfile.gettempdir()) / f'diavo-convert-{tag}', ignore_errors=True)
    check.done()


if __name__ == '__main__':
    main(sys.argv[1:] or [c for c in CASES if c not in MIXED])
