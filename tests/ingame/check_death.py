"""던전에서 쓰러졌을 때: 쓰러진 까닭과 기록이 한국어로 나오고, disc.txt를 읽을 수 있고, 저장 파일에는 한글이 남지 않는다"""
import struct
import sys
import time

from harness import Check, Game, available, japanese
import devenv
import savefile

HP, FOOD = 0xc1e43c, 0xcd282c      # -10의 HP와 포만도

check = Check()
if not (available('10') and devenv.SAVES.exists()):
    print('건너뜀: 원본 게임이나 던전 저장 파일이 없음'); sys.exit(0)

with Game('10', 'death', saves={p.name: p for p in devenv.SAVES.glob('0*.dat')}) as g:
    g.start().wait_menu().begin(); time.sleep(0.8); seen = {}
    g.write_at(g.base + HP, struct.pack('<i', 1)); g.write_at(g.base + FOOD, bytes(4)); end = time.time() + 40

    def look(*keys):
        seen.update((t[4], 1) for t in g.texts(0.1, lambda: g.tap(*keys, hold=0.04, gap=0.08, sure=False)) if t[4].strip())
    while time.time() < end and not any('재기불능' in t for t in seen):
        look('LEFT', 'RIGHT')
    check(any('재기불능' in t for t in seen), '배가 고픈 채로 걸으면 쓰러진다')
    while time.time() < end and not ('굶주려 사망' in seen and g.playing()):      # 기록을 보고 집으로 돌아갈 때까지
        look('Z')
    check('굶주려 사망' in seen, '기록에 까닭이 한국어로 나온다')
    wrong = japanese(seen); check(not wrong, f'그동안 그린 글 {len(seen)}가지에 일본어가 없다 {wrong[:5] or ""}')
    disc = g.dir / 'disc.txt'; check(disc.exists() and '공격 스탠드' in disc.read_text(encoding='utf-8-sig'), 'disc.txt가 한국어로 적힌다')
    check(g.quit() == 0, '저장하고 끝냈다')
    bad = savefile.korean_in(g.dir); check(not bad, f'저장 파일에 한글 코드가 없다 {bad or ""}')
check.done()
