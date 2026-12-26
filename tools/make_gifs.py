"""docs/images의 GIF를 다시 만든다.

    "$LOCALAPPDATA/diavolo-dev/venv/Scripts/python.exe" -X utf8 tools/make_gifs.py            # 전부
    "$LOCALAPPDATA/diavolo-dev/venv/Scripts/python.exe" -X utf8 tools/make_gifs.py language   # 언어 전환만
    "$LOCALAPPDATA/diavolo-dev/venv/Scripts/python.exe" -X utf8 tools/make_gifs.py install    # 설치 도우미만

- language.gif: 원본 0.16-10을 시험용 복사본에서 실행해 타이틀의 「言語」 줄을 누른다. 화면은 harness가 찍는다.
- install-{ja,ko,en}.gif: 자동 설치 도우미의 화면. 원본 게임 화면은 쓰지 않는다. tools/build.py --tests로 만든
  build/tests/test_starter.exe가 숨긴 데스크톱에서 찍은 그림(build/shots/starter_*.png)을 쓴다.
  대상 줄은 그 시험과 같은 방법으로 「C:\\Games\\Diavolo」를 넣는다. 설치 장면은 실제로 실행하지 않는다.
  놓는 장면의 폴더 그림만 여기서 그린다.

원본은 devenv.GAMES에서 읽기만 하고, 게임은 임시 복사본에서 실행한다. 창은 숨은 데스크톱에 있다. 게임은 한 번에 하나만 돌린다.
"""
import re
import subprocess
import sys
import time
from pathlib import Path

from PIL import Image, ImageChops, ImageDraw

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / 'tests' / 'ingame'))
import harness  # noqa: E402

OUT = ROOT / 'docs' / 'images'
SHEET = harness.SHOTS / 'gif-sheet.png'
SCALE = 2                       # 정수 배율. 이웃 보간이라 흐려지지 않는다
TITLE_LANGUAGE_ROW = 3          # 타이틀 메뉴의 넷째 줄 「言語」 (loader/src/menu.c)
START = 'ja'                    # 처음 언어. settings.ini에 적어 둔다
TEST_EXE = ROOT / 'build' / 'tests' / 'test_starter.exe'
STARTER_LANGS = ['ja', 'ko', 'en']
BORDER = 20                     # 창 둘레의 빈칸
MARGIN = 130                    # 놓는 장면에서 폴더가 들어오는 왼쪽 빈칸
BACKGROUND = (40, 40, 40)
FOLDER = (245, 205, 90)
FOLDER_EDGE = (120, 80, 20)


def changed(a, b):
    """두 화면이 눈에 띄게 다른지. 밝기 차이가 큰 점이 200개를 넘는지로 본다"""
    diff = ImageChops.difference(a.convert('L'), b.convert('L'))
    return sum(diff.histogram()[61:]) > 200


def still(g):
    """화면이 두 번 연속 같을 때 그 화면을 돌려준다"""
    last = g.shot()
    for _ in range(40):
        time.sleep(0.15)
        now = g.shot()
        if now.tobytes() == last.tobytes():
            return now
        last = now
    raise AssertionError('화면이 멈추지 않는다')


def loader_language(g):
    """로더 기록에 남은 마지막 언어"""
    return re.findall(r'language: (\w+)', g.log())[-1]


def capture_language(build='10'):
    """타이틀에서 언어를 세 번 바꾸어 (언어, 화면) 목록을 돌려준다. 처음과 끝은 같은 일본어다"""
    def prepare(folder):
        ini = folder / 'diavo_lang' / 'settings.ini'
        ini.write_bytes(f'[loader]\r\nlanguage={START}\r\n[update]\r\ncheck=off\r\n'.encode())

    frames = []
    with harness.Game(build, 'gif', prepare=prepare) as g:
        g.start().wait_menu()
        for _ in range(TITLE_LANGUAGE_ROW):
            g.tap('DOWN', gap=0.15)
        g.wait(lambda: g.u32(g.addr['cursor']) & 0xFF == TITLE_LANGUAGE_ROW, 5, 0.05)
        frames.append((START, still(g)))
        for _ in range(3):
            before = frames[-1][1]
            g.tap('Z')
            g.wait(lambda: changed(before, g.shot()), 5, 0.05)
            frames.append((loader_language(g), still(g)))
    return frames


def previews():
    """도우미의 화면 그림을 다시 찍는다. 단위 시험 실행 파일이 숨긴 데스크톱에서 starter_ui_preview로 그린다.
    이 시험은 다른 검사도 함께 돌리므로 그 일부가 실패해도 그림은 찍힌다. 그림이 없을 때만 멈춘다"""
    if not TEST_EXE.exists():
        raise SystemExit('build/tests/test_starter.exe가 없다. tools/build.py --tests를 먼저 실행한다')
    subprocess.run([str(TEST_EXE)], cwd=ROOT, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=600)
    need = [harness.SHOTS / f'starter_{n}_{lang}.png' for lang in STARTER_LANGS for n in SCENES]
    missing = [p.name for p in need if not p.exists()]
    if missing:
        raise SystemExit(f'그림이 없다: {missing}')


def scaled(im):
    return im.resize((im.width * SCALE, im.height * SCALE), Image.NEAREST)


def write_gif(images, holds, path):
    """화면마다 머무는 시간을 주고, 모든 화면이 같은 색표를 쓴다. 점무늬(디더링)는 넣지 않는다"""
    w, h = images[0].size
    stack = Image.new('RGB', (w, h * len(images)))
    for i, im in enumerate(images):
        stack.paste(im, (0, i * h))
    palette = stack.quantize(colors=256, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)
    frames = [im.quantize(palette=palette, dither=Image.Dither.NONE) for im in images]
    frames[0].save(path, save_all=True, append_images=frames[1:], loop=0, optimize=False, disposal=1,
                   duration=[round(s * 1000) for s in holds])


def draw_folder(im, x, y):
    """끌고 오는 폴더와 마우스 화살표를 그린다"""
    d = ImageDraw.Draw(im)
    d.rectangle([x, y, x + 26, y + 14], fill=FOLDER_EDGE)
    d.rectangle([x + 2, y + 2, x + 24, y + 14], fill=FOLDER)
    d.rectangle([x, y + 10, x + 64, y + 50], fill=FOLDER_EDGE)
    d.rectangle([x + 2, y + 12, x + 62, y + 48], fill=FOLDER)
    cx, cy = x + 40, y + 30
    d.polygon([(cx, cy), (cx, cy + 25), (cx + 6, cy + 20), (cx + 10, cy + 29), (cx + 14, cy + 27), (cx + 10, cy + 18), (cx + 18, cy + 18)],
              fill=(255, 255, 255), outline=(0, 0, 0))
    return im


SCENES = ('drop', 'confirm', 'gif_8', 'gif_35', 'progress', 'gif_88', 'gif_100', 'gif_done')


def starter_images(lang, size):
    """도우미의 장면을 같은 크기 바탕의 같은 자리에 놓는다. 장면이 바뀌어도 창의 왼쪽 위가 움직이지 않는다"""
    def panel(name):
        shot = Image.open(harness.SHOTS / f'starter_{name}_{lang}.png').convert('RGB')
        canvas = Image.new('RGB', size, BACKGROUND)
        canvas.paste(shot, (MARGIN, BORDER))
        return canvas
    return {n: panel(n) for n in SCENES}


def make_install(lang):
    """놓기 → 확인 → 진행 → 끝. 놓는 장면은 폴더가 왼쪽에서 창 안으로 들어오는 것을 그린다"""
    sizes = [Image.open(harness.SHOTS / f'starter_{n}_{lang}.png').size for n in SCENES]
    shots = starter_images(lang, (MARGIN + max(w for w, _ in sizes) + BORDER, max(h for _, h in sizes) + 2 * BORDER))
    images, holds = [draw_folder(shots['drop'].copy(), 24, 150)], [1.5]
    steps = 14
    for i in range(1, steps + 1):
        t = i / steps; t = t * t * (3 - 2 * t)      # 천천히 떠나서 천천히 멈춘다
        images.append(draw_folder(shots['drop'].copy(), round(24 + (MARGIN + 176) * t), round(150 - 20 * t)))
        holds.append(0.06)
    holds[-1] = 0.5
    for name, hold in (('confirm', 2.2), ('gif_8', 0.25), ('gif_35', 0.25), ('progress', 0.25), ('gif_88', 0.25), ('gif_100', 0.35), ('gif_done', 2.4)):
        images.append(shots[name]); holds.append(hold)
    return images, holds


def contact_sheet(rows, path, height=170, gap=6):
    """GIF마다 한 줄씩. 각 줄의 장면을 같은 높이로 줄여 이어 붙인다"""
    thumbs = [[im.resize((round(im.width * height / im.height), height), Image.LANCZOS) for im in row] for row in rows]
    width = max(sum(t.width for t in row) + gap * (len(row) - 1) for row in thumbs)
    sheet = Image.new('RGB', (width, len(thumbs) * height + gap * (len(thumbs) - 1)), (255, 255, 255))
    for r, row in enumerate(thumbs):
        x = 0
        for t in row:
            sheet.paste(t, (x, r * (height + gap))); x += t.width + gap
    path.parent.mkdir(parents=True, exist_ok=True); sheet.save(path)


def main(argv):
    which = set(argv) or {'language', 'install'}
    OUT.mkdir(parents=True, exist_ok=True)
    rows, report = [], []

    if 'language' in which:
        if not harness.available('10'):
            print('건너뜀: 원본 게임이 없음 (language.gif)'); which.discard('language')
    if 'language' in which:
        frames = capture_language('10')
        langs = [lang for lang, _ in frames]
        # 로더는 언어 파일을 이름순으로 돈다(FindFirstFileW). 그래서 ja → en → ko → ja이다
        expect = [START, *sorted(harness.LANGS[1:]), START]
        if langs != expect:
            raise AssertionError(f'언어 순서가 예상과 다르다: {langs}, 예상 {expect}')
        holds = [1.6, 1.8, 1.8, 1.6]
        images = [im for _, im in frames]
        write_gif([scaled(im) for im in images], holds, OUT / 'language.gif')
        rows.append(images)
        report.append((OUT / 'language.gif', holds, langs))

    if 'install' in which:
        previews()
        for lang in STARTER_LANGS:
            images, holds = make_install(lang)
            write_gif(images, holds, OUT / f'install-{lang}.gif')     # 글자가 작지 않아 배율 없이 쓴다
            rows.append([images[0], images[7], *images[-7:]])
            report.append((OUT / f'install-{lang}.gif', holds, ['drop'] + ['folder'] * (len(images) - 8) + list(SCENES[1:])))

    contact_sheet(rows, SHEET)
    for path, holds, names in report:
        print(f'{path} {path.stat().st_size} bytes, {sum(holds):.1f} s, frames:',
              ', '.join(f'{i}:{n} {s}s' for i, (n, s) in enumerate(zip(names, holds))))
    print(f'contact sheet: {SHEET}')
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
