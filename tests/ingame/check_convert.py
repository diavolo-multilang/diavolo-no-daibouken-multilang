"""세이브 바꾸기가 게임 안에서 맞게 도는지. -10 던전 세이브를 -03에 넣고, -03이 저장한 것을 다시 -10에 넣는다.
창은 한 번만 뜨고, 바꾸기 전 파일은 diavo_lang 밑 saves에 바이트 그대로 남고, 바뀐 파일은 바이트 단위로 맞고,
게임 메모리의 칸은 파일과 원래 게임과 같다. 게임이 스스로 바꾸는 자리는 비교에서 뺀다.
한 번에 한 게임만 켠다. 인수로 시험을 고른다: ten_to_three, three_to_ten, fresh (없으면 셋 다)."""
import re
import shutil
import struct
import sys
import tempfile
import time
from pathlib import Path

import savefile
from harness import DIALOG_WINDOW, VK, Check, Game, available
import devenv

check = Check()
RECORDS = {'10': (0xC87810, 80), '03': (0xC83810, 76)}      # 게임 메모리에서 칸 300개가 있는 자리와 한 칸의 바이트 수
SIZE = {'10': 299006, '03': 297806}                         # 그 버전이 쓰는 세이브 파일의 크기
SLOT = re.compile(r'0[1-3].*\.dat$')                        # 세이브 칸 파일과 그 짝 파일(01e, 01n)
CHUNK = re.compile(r'0[1-3]\.dat$')                         # 칸 파일만. 바뀌는 것은 이것이다
CLAMP = range(36, 40)                                       # 10의 이 네 바이트는 03에서 한 바이트로 줄었다가 돌아온다. 0~255 밖이면 달라질 수 있다
AT = sum(savefile.PIECES[:30])                              # 세이브 파일 안에서 칸 300개가 시작하는 자리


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


def records(g, build):
    """게임 메모리의 칸 300개를 10의 모양으로"""
    rva, size = RECORDS[build]
    raw = g.read(rva, 300 * size)
    return [up(r) if size == 76 else r for r in (raw[i:i + size] for i in range(0, len(raw), size))]


def files_of(folder):
    return {p.name: p for p in folder.iterdir() if p.is_file()}


def slots(files):
    """칸 파일과 짝 파일의 바이트. files는 이름 → 경로"""
    return {n: p.read_bytes() for n, p in files.items() if SLOT.match(n)}


def dialogs(g):
    return [w for w in g.windows() if w[1] == DIALOG_WINDOW]


def different(a, b):
    """화면이 다른 정도(%). 언어에 따라 달라지는 오른쪽 칸은 뺀다"""
    a, b = (im.crop((0, 0, im.width * 340 // 420, im.height)).resize((340, 340)).convert('L').tobytes() for im in (a, b))
    return sum(abs(x - y) > 40 for x, y in zip(a, b)) * 100 / len(a)


def differs(mem, base, vol, allowed):
    """칸 300개를 견준다. 다른 바이트 가운데 allowed와 vol(게임이 스스로 바꾸는 자리) 밖의 것: (칸, 바이트, 메모리 값, 원래 값)"""
    return [(i, j, mem[i][j], base[i][j]) for i in range(300) for j in range(80)
            if mem[i][j] != base[i][j] and j not in allowed and (i, j) not in vol]


def open_game(g, name):
    """켜면 세이브 창이 한 번 뜬다. 글은 한국어이고, 확인을 누르면 닫히고 게임이 메뉴까지 간다"""
    g.start()
    if not g.wait(lambda: dialogs(g), 40, 0.05):
        check(False, f'{name}: 세이브 창이 뜨지 않았다')
        return False
    check(len(dialogs(g)) == 1, f'{name}: 세이브 창은 한 번만 뜬다')
    title = g.title(DIALOG_WINDOW)
    check(bool(re.search('[가-힣]', title)), f'{name}: 창의 글이 한국어다 「{title}」')
    g.shot(f'dialog_{name}', DIALOG_WINDOW)
    g.post_key(VK['ENTER'], DIALOG_WINDOW)
    check(g.wait(lambda: not dialogs(g), 10, 0.05), f'{name}: 확인을 누르면 창이 닫힌다')
    g.wait_menu()
    return True


def quiet_start(g, name):
    """켜서 타이틀 메뉴까지 간다. 그동안 세이브 창이 뜨면 실패"""
    g.start()
    g.wait(lambda: dialogs(g) or g.window(), 40, 0.05)
    check(not dialogs(g), f'{name}: 세이브 창이 뜨지 않는다')
    g.wait_menu()


def check_kept(g, saves, build, name):
    """바꾸기 전 파일은 diavo_lang 밑 saves의 한 폴더에 바이트 그대로 남고, 로그에 바꾼 수가 남는다.
    바뀐 칸의 짝 파일(01e, 01n)도 함께 남는다"""
    chunks = {n[:2] for n, p in saves.items() if CHUNK.match(n) and p.stat().st_size in SIZE.values() and p.stat().st_size != SIZE[build]}
    need = {n for n in saves if SLOT.match(n) and n[:2] in chunks}
    folders = list((g.dir / 'diavo_lang' / 'saves').glob('*'))
    kept = {p.name: p.read_bytes() for p in folders[0].iterdir()} if len(folders) == 1 else {}
    check(len(folders) == 1 and set(kept) == need and all(kept[n] == saves[n].read_bytes() for n in need),
          f'{name}: 바꾸기 전 파일이 saves 폴더에 바이트 그대로 남았다 {sorted(need)}')
    check(f'saves: {len(chunks)} converted from the other version' in g.log(), f'{name}: 로그에 바꾼 수 {len(chunks)}가 남았다')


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
    with Game('10', 'ref', saves=dungeon) as g:
        quiet_start(g, '-10 원본')
        g.begin(); time.sleep(1.5)
        check(slots(files_of(g.dir)) == slots(dungeon), '-10 원본: 같은 버전 세이브는 켜서 이어 해도 바이트가 그대로다')
        snaps = [records(g, '10')]
        for _ in range(5):
            time.sleep(0.4); snaps.append(records(g, '10'))
        vol = {(i, j) for s in snaps[1:] for i in range(300) for j in range(80) if s[i][j] != snaps[0][i][j]}
        print(f'     게임이 스스로 바꾸는 자리 {len(vol)}곳은 메모리 비교에서 뺀다: {sorted(vol)[:8]}')
        recs, shot = snaps[0], g.shot('convert_ref_10')
        check(g.quit() == 0, '-10 원본이 정상으로 끝난다')
    return recs, shot, vol


def ten_to_three(dungeon, ref):
    """-10 던전을 -03에 넣는다. 창이 한 번 뜨고, 파일과 메모리가 원래와 같고, 걸어서 저장하면 -03 파일이 된다.
    저장한 파일의 폴더와 저장할 때의 화면을 돌려준다"""
    ref_recs, ref_shot, vol = ref
    with Game('03', 'to03', saves=dungeon) as g:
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
    return saved, scene


def three_to_ten(dungeon, ref):
    """-03이 저장한 세이브를 -10에 넣는다. 파일은 바이트 단위로 맞고, 메모리는 파일과 한 바이트도 다르지 않아야 한다"""
    made = ten_to_three(dungeon, ref)
    if not made:
        return
    saved, scene = made
    inputs = files_of(saved); vol = ref[2]
    with Game('10', 'to10', saves=inputs) as g:
        if not open_game(g, 'three_to_ten'):
            return
        check_kept(g, inputs, '10', 'three_to_ten')
        check_converted(g, inputs, '10', to_ten, 'three_to_ten')
        g.begin(); time.sleep(1.5)
        mem = records(g, '10')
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


def file_records(data):
    """세이브 파일 안의 03 칸 300개를 10의 모양으로"""
    part = data[AT:AT + 300 * 76]
    return [up(part[i:i + 76]) for i in range(0, len(part), 76)]


def fresh():
    """세이브가 없는 새 게임은 창을 띄우지 않고, 바꿀 것이 없어 diavo_lang 밑에 saves 폴더도 만들지 않는다"""
    with Game('03', 'fresh') as g:
        quiet_start(g, '세이브 없는 새 게임')
        g.begin(); time.sleep(1.5)
        check(not (g.dir / 'diavo_lang' / 'saves').exists(), '세이브 없는 새 게임은 saves 폴더를 만들지 않는다')
        check(g.quit() == 0, '세이브 없는 새 게임이 정상으로 끝난다')


if __name__ == '__main__':
    dungeon = {p.name: p for p in devenv.SAVES.glob('0*.dat')}
    if not (available('10') and available('03') and any(CHUNK.match(n) for n in dungeon)):
        print('건너뜀: -10과 -03 원본 게임, 던전 세이브가 있어야 한다')
        sys.exit(0)
    cases = sys.argv[1:] or ['ten_to_three', 'three_to_ten', 'fresh']
    ref = reference(dungeon) if set(cases) & {'ten_to_three', 'three_to_ten'} else None
    for case in cases:
        if case == 'ten_to_three':
            ten_to_three(dungeon, ref)
        elif case == 'three_to_ten':
            three_to_ten(dungeon, ref)
        elif case == 'fresh':
            fresh()
        else:
            print(f'모르는 시험: {case}')
            sys.exit(2)
    for tag in ('03', '10'):
        shutil.rmtree(Path(tempfile.gettempdir()) / f'diavo-convert-{tag}', ignore_errors=True)
    check.done()
