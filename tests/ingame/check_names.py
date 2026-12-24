"""데이터 파일에서 읽는 이름(미확인 DISC의 색, 처음부터 있는 이름 후보): 화면에는 지금 언어로 나오고, 저장되는 칸은 일본어 그대로다"""
import sys
import time

from harness import Check, Game, available, japanese
import devenv
import tsv

COLOURS, GIVEN, NAMED = 0xcc6008, 0xcbf3d8, 0xca88d8      # -10의 색 이름 칸(10바이트), 지은 이름 칸(40바이트), 이름을 지었는지. 모두 물건 번호 순서다
IDS = range(100, 600)

check = Check()
if not (available('10') and devenv.SAVES.exists()):
    print('건너뜀: 원본 게임이나 던전 저장 파일이 없음'); sys.exit(0)

korean = {r.ja: r.ko for r in tsv.load() if r.kind == 'data'}
with Game('10', 'names', saves={p.name: p for p in devenv.SAVES.glob('0*.dat')}) as g:
    def cells():
        return g.read(COLOURS + IDS[0] * 10, len(IDS) * 10), g.read(GIVEN + IDS[0] * 40, len(IDS) * 40)

    def bag():
        """아이템 목록을 열었다 닫으며 읽은 물건 이름과, 그동안 그린 글 전부"""
        texts = [t for t in g.texts(0.3, lambda: g.tap('A', 'Z', gap=0.35)) if t[4].strip()]; g.tap('X', 'X', gap=0.3)
        return [t[4] for t in texts if t[0] == 40 and 45 <= t[1] <= 243], [t[4] for t in texts]

    g.start().wait_menu().begin(); time.sleep(1); kept = cells()
    colours = {kept[0][i:i + 10].split(b'\0')[0].decode('cp932') for i in range(0, len(IDS) * 10, 10)} - {''}
    items, texts = bag()
    check(any(i.startswith(tuple(korean[c] for c in colours)) for i in items), f'미확인 DISC가 한국어 색 이름으로 나온다: {items}')
    check(not japanese(texts), f'아이템 화면에 일본어가 없다 {japanese(texts) or ""}')
    check(cells() == kept, '저장되는 색 이름 칸은 일본어 그대로다')

    for i in IDS:
        g.write_at(g.base + GIVEN + i * 40, 'ほぞん'.encode('cp932') + b'\0'); g.write_at(g.base + NAMED + i, b'\1')
    items, _ = bag(); check(any('보존' in i for i in items), f'후보에서 고른 이름 ほぞん이 한국어로 나온다: {items}')
    g.open_window(); g.press('UP', 'ENTER'); g.closed(); items, _ = bag()
    check('language: ja' in g.log() and any('ほぞん' in i for i in items), f'F9로 일본어를 고르면 일본어로 나온다: {items}')
check.done()
