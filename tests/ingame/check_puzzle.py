"""창 제목과 「마소년의 문제」의 폴더·파일 이름을 본다"""
import sys
import tempfile
import time
from pathlib import Path

from harness import PUZZLES, Check, Game, available, parallel
from codes import encode

check = Check()
HINT = '  [F9: 언어 / Language]'
VERSION = {'10': ' ver0.16 -10', '03': ' ver0.16 -03'}


def open_puzzles(g):
    g.choose(2)
    return g.wait(lambda: g.state() == PUZZLES, 5)


def listed(g):
    """게임이 만든 목록. 글자는 게임의 바이트 그대로다"""
    n, at = g.u32(g.addr['puzzles']), g.u32(g.addr['puzzle_names'])
    return [g.read_at(at + 0x104 * i, 0x104).split(b'\0')[0] for i in range(n)]


def new_folder(build):
    with Game(build, 'puzzle') as g:
        g.start().wait_menu()
        check(g.title() == '디아볼로의 대모험' + VERSION[build] + HINT, f'-{build} 제목: {g.title()}')
        check(open_puzzles(g), f'-{build} 「마소년의 문제」가 열린다')
        made = sorted(p.name for p in g.dir.iterdir() if p.is_dir())
        check(made == ['data', 'diavo_lang', '問題'], f'-{build} 만들어진 폴더: {made}')
        g.open_window(); g.press('UP', 'ENTER'); g.closed()
        check(g.title() == 'ディアボロの大冒険' + VERSION[build] + HINT, f'-{build} 일본어로 바꾼 제목: {g.title()}')


def with_files(build, slot='puzzle-list', folder=None):
    def put(d):
        (d / '問題').mkdir()
        for name in ('シ問題.btq', '한글문제.btq', 'abc.btq', '뷁☃.btq'):      # 마지막은 게임이 열 수 없는 이름이다
            (d / '問題' / name).write_bytes(b'')

    with Game(build, slot, prepare=put, folder=folder) as g:
        g.start().wait_menu(); open_puzzles(g); time.sleep(0.3)
        names = listed(g); g.shot(f'{slot}-{build}')
        check(sorted(names) == sorted(encode(n) for n in ('シ問題', '한글문제', 'abc')), f'-{build} {slot}: 목록 {names}')
        check(g.untouched(), f'-{build} {slot}: 원본 파일이 그대로다')


def hangul_path(build):
    """게임 폴더의 경로에 한글이 있어도 켜지고 파일을 읽는다"""
    with_files(build, '한글 이름', Path(tempfile.gettempdir()) / 'diavo-test' / '한글 폴더')


builds = [b for b in ('10', '03') if available(b)]
if not builds:
    print('건너뜀: 원본 게임이 없음'); sys.exit(0)
parallel(lambda job: job[0](job[1]), [(test, b) for test in (new_folder, with_files, hangul_path) for b in builds])
check.done()
