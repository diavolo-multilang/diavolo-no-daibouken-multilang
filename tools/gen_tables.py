"""로더에 넣을 표를 translations/의 파일에서 만든다."""
import codes
import tsv
from devenv import ROOT, write

FIRST = 0xE040   # 코드 → 한글 표가 시작하는 코드
LAST = 0xF9FC
VERSIONS = ROOT / 'docs' / 'versions.tsv'


def _rows(values, fmt='0x%04X'):
    v = [fmt % x for x in values]
    return ',\n'.join('    ' + ', '.join(v[i:i + 16]) for i in range(0, len(v), 16))


def _user_area(code):
    """F040~F9FC → DxLib이 넘겨주는 유니코드(E000~)"""
    lead, trail = code >> 8, code & 0xff
    return 0xE000 + (lead - 0xF0) * 188 + trail - 0x40 - (trail >= 0x80)


def _strings(name, items):
    rows = ''.join('    "' + ''.join(f'\\{b:03o}' for b in s.encode('cp932')) + '",\n' for s in items)
    return f'static const char *const {name}[] = {{\n{rows}}};\n'


def build_rows(path=VERSIONS):
    """버전 표의 줄들(버전, 날짜, 크기, MD5, 파일, 번역). 머리말과 #으로 시작하는 줄은 뺀다"""
    lines = [line.split('\t') for line in path.read_text(encoding='utf-8-sig').splitlines() if line and not line.startswith('#')]
    if lines[0] != ['버전', '날짜', '크기', 'MD5', '파일', '번역']:
        raise ValueError(f'{path.name}의 머리말이 다르다: {lines[0]}')
    for number, cells in enumerate(lines[1:], 2):
        if len(cells) != 6:
            raise ValueError(f'{path.name} {number}번째 줄: 칸이 6개여야 하는데 {len(cells)}개다')
    return lines[1:]


def _build_line(version, date, md5, translated):
    hexes = ', '.join(f'0x{b:02x}' for b in bytes.fromhex(md5))
    return f'    {{{{{hexes}}}, "{version}", "{date}", {int(translated == "o")}}},\n'


def builds_text(rows):
    """shelf.c가 넣는 버전 표. 번역 칸이 o인 버전만 로더가 번역을 넣을 수 있다"""
    body = ''.join(_build_line(version, date, md5, translated) for version, date, _, md5, _, translated in rows)
    return ('/* tools/gen_tables.py가 만든 파일 */\n'
            f'#define BUILD_COUNT {len(rows)}\n'
            'static const Build BUILDS[BUILD_COUNT] = {\n' + body + '};\n')


def generate(out):
    rows = tsv.load()
    write(out / 'builds.inc', builds_text(build_rows()))
    write(out / 'rules.inc', '/* tools/gen_tables.py가 만든 파일 */\n'
          + ''.join(_strings(kind.upper(), [r.ja for r in rows if r.kind == kind]) for kind in ('never', 'push', 'data')))
    table = {ord(k): int.from_bytes(v, 'big') for k, v in codes.TABLE.items()}
    by_code = {v: k for k, v in table.items()}
    wide = {_user_area(c) if c >= 0xF040 else ord(c.to_bytes(2, 'big').decode('cp932')): h for c, h in by_code.items()}
    kanji = sorted((w, h) for w, h in wide.items() if w < 0xE000)
    similar = sorted((ord(a), ord(b)) for a, b in codes.SIMILAR.items())
    write(
        out / 'codes_table.inc', '/* tools/gen_tables.py가 만든 파일 */\n'
        f'static const unsigned short CODE_OF_HANGUL[11172] = {{\n{_rows(table.get(0xAC00 + i, 0) for i in range(11172))}\n}};\n'
        f'#define CODE_FIRST 0x{FIRST:04X}\n#define CODE_LAST 0x{LAST:04X}\n'
        f'static const unsigned short HANGUL_OF_CODE[] = {{\n{_rows(by_code.get(c, 0) for c in range(FIRST, LAST + 1))}\n}};\n'
        f'static const unsigned short HANGUL_OF_USER_AREA[1880] = {{\n{_rows(wide.get(0xE000 + i, 0) for i in range(1880))}\n}};\n'
        f'static const unsigned short HANGUL_OF_KANJI[][2] = {{\n{_rows((x for p in kanji for x in p))}\n}};\n'
        f'static const unsigned short SIMILAR[][2] = {{\n{_rows((x for p in similar for x in p))}\n}};\n')
