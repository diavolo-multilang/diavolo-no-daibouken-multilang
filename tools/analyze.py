"""원본 실행 파일에서 게임 문장과 들어갈 칸의 크기를 읽는다. 관리자가 자기 PC의 원본으로 돌린다.
    python tools/analyze.py <diavo.exe>            번역 표와 견주기
    python tools/analyze.py <diavo.exe> --update   표에 없는 문장을 더하고, 칸 크기와 줄 순서를 고친다"""
import re
import struct
import sys
from collections import defaultdict
from pathlib import Path
from typing import NamedTuple

import devenv
import tsv

# 가나와 한자, 그리고 전각 숫자·영문·부호(！-～)와 괄호·줄임표. 뒤의 것만으로 된 문장도 화면에 나온다
JAPANESE = re.compile('[\u3041-\u3096\u30a1-\u30fb\u4e00-\u9fff々〆]|(?:[\uff66-\uff9f].*){2}|[\uff01-\uff5e\u300c-\u3011…]', re.S)
ONE_LETTER = re.compile('[\u3041-\u3096\u30a1-\u30fb０-９]')      # 이름 입력과 채팅 명령이 한 글자씩 견주는 데 쓴다. 함수에 넘기면 대사다
NOT_TEXT = {'UUUUUUﾅｿ', 'ﾍ喃3', 'ﾕｫ\x80U+', '陞\n', '`矧', '記', "^ネ?ﾁｨ@5p'?D", 'ﾀﾝq', 'ｩ穩'}       # 숫자 표나 C++의 표인데 글자로도 읽히는 것
GAP = 0xA000            # 게임 문장은 한곳에 모여 있다. 이보다 멀리 떨어진 것은 DxLib 같은 라이브러리의 문장이다
PUSH = 0x68             # push imm32
SLOT = 30               # .data에 바로 들어 있는 던전 이름 한 칸
LOCKED = 40             # 사망 원인, 칭호, 모험 결과는 40바이트씩 암호화되어 있다. 이 열쇠와 XOR하면 풀린다
KEY = struct.pack('<10I', *(0xaa526c95, 0xbd1206f5, 0xad566c13, 0xfd4b1a33) * 2, 0x0132015f, 0x0132015f)
PATTERNS = devenv.ROOT / 'loader' / 'src' / 'patterns.h'


class Found(NamedTuple):
    ja: str
    order: int              # 실행 파일 안의 위치
    limit: int | None       # 복사해 넣는 칸 가운데 가장 작은 것
    in_place: bool = False  # 코드가 가리키지 않고 .data에 바로 들어 있다


class Exe:
    def __init__(self, path):
        self.b = b = Path(path).read_bytes()
        pe = struct.unpack_from('<I', b, 0x3c)[0]; opt = pe + 24
        count, size = struct.unpack_from('<H', b, pe + 6)[0], struct.unpack_from('<H', b, pe + 20)[0]
        self.base = struct.unpack_from('<I', b, opt + 28)[0]
        self.reloc = struct.unpack_from('<II', b, opt + 96 + 5 * 8)
        self.sections = {}
        for i in range(count):
            name, vsize, va, rsize, raw = struct.unpack_from('<8sIIII', b, opt + size + i * 40)
            self.sections[name.rstrip(b'\0').decode()] = (va, vsize, raw, rsize)

    def offset(self, rva):
        for va, vsize, raw, rsize in self.sections.values():
            if va <= rva < va + rsize:
                return raw + rva - va

    def inside(self, name, rva):
        va, vsize, _, _ = self.sections[name]
        return va <= rva < va + vsize

    def relocations(self):
        """주소가 적힌 곳 전부"""
        at = self.offset(self.reloc[0]); end = at + self.reloc[1]
        while at < end:
            page, size = struct.unpack_from('<II', self.b, at)
            if not size:
                break
            for item in struct.unpack_from(f'<{(size - 8) // 2}H', self.b, at + 8):
                if item >> 12 == 3:
                    yield page + (item & 0xfff)
            at += size

    def pointers(self):
        """코드에서 .rdata를 가리키는 곳: (주소가 적힌 위치, 가리키는 위치)"""
        for site in self.relocations():
            if self.inside('.text', site):
                to = struct.unpack_from('<I', self.b, self.offset(site))[0] - self.base
                if self.inside('.rdata', to):
                    yield site, to

    def text(self, rva):
        at = self.offset(rva)
        if self.b[at - 1]:
            return None                                       # 문장의 중간
        try:
            s = self.b[at:self.b.index(b'\0', at)].decode('cp932')
        except UnicodeDecodeError:
            return None
        return s if JAPANESE.search(s) and not re.search('[\x00-\x08\x0b-\x1f\ue000-\uf8ff]', s) else None

    def find(self, pattern):
        want = b''.join(b'.' if x == '??' else re.escape(bytes.fromhex(x)) for x in pattern.split())
        va, _, raw, size = self.sections['.text']
        hits = [m.start() - raw + va for m in re.finditer(want, self.b[:raw + size], re.S) if m.start() >= raw]
        if len(hits) != 1:
            raise ValueError(f'함수를 하나로 정할 수 없다: {len(hits)}곳')
        return hits[0]


class _Code:
    """문장 주소를 쓰는 명령을 읽는다"""
    def __init__(self, exe):
        from capstone import CS_ARCH_X86, CS_MODE_32, Cs
        self.exe, self.md = exe, Cs(CS_ARCH_X86, CS_MODE_32); self.md.detail = True

    def at(self, rva):
        o = self.exe.offset(rva)
        return next(self.md.disasm(self.exe.b[o:o + 16], rva), None)

    def is_pointer(self, site):
        """주소 자체를 쓰면 참. 글자를 바로 읽어 가는 명령이면 거짓이고, 그런 문장은 바꿀 수 없다"""
        value = struct.unpack_from('<I', self.exe.b, self.exe.offset(site))[0]
        for back in (1, 2, 3, 4, 6, 7):
            ins = self.at(site - back)
            if ins and ins.size >= back + 4:
                for op in ins.operands:
                    if op.type == 2 and op.imm & 0xffffffff == value:
                        return True
                    if op.type == 3 and op.mem.disp & 0xffffffff == value:
                        return False
        return False

    def room(self, site, copies):
        """push 문장 / push 크기 / push 목적지 / call 복사함수 → 크기"""
        if self.exe.b[self.exe.offset(site) - 1] != PUSH:
            return None
        at, pushed = site + 4, []
        for _ in range(40):
            ins = self.at(at)
            if not ins or ins.mnemonic in ('ret', 'pop') or ins.op_str.startswith('esp'):
                return None
            at += ins.size
            op = ins.operands[0] if ins.operands else None
            if ins.mnemonic == 'push':
                pushed.append(op.imm if op.type == 2 else None)
            elif ins.mnemonic == 'jmp' and op.type == 2:
                at = op.imm
            elif ins.mnemonic == 'call':
                return pushed[0] if op.type == 2 and op.imm in copies and len(pushed) == 2 else None


def scan(path, names=()):
    """게임이 화면에 쓰는 일본어 문장 전부. names는 .data에서 찾아볼 문장"""
    exe = Exe(path); code = _Code(exe)
    sites = defaultdict(list)
    for site, to in exe.pointers():
        sites[to].append(site)
    texts = {to: s for to in sorted(sites) if (s := exe.text(to))}
    groups, last = [[]], None
    for to in texts:
        if last is not None and to - last > GAP:
            groups.append([])
        groups[-1].append(to); last = to
    pattern = dict(re.findall(r'#define PATTERN_(\w+)\s+"([^"]+)"', PATTERNS.read_text(encoding='utf-8')))
    copies = {exe.find(pattern['STRCPY_S']), exe.find(pattern['SPRINTF_S'])}
    out = {}
    for to in max(groups, key=len):
        if ONE_LETTER.fullmatch(texts[to]) and not all(exe.b[exe.offset(s) - 1] == PUSH for s in sites[to]):
            continue
        if texts[to] not in NOT_TEXT and all(code.is_pointer(s) for s in sites[to]):
            rooms = [r for s in sites[to] if (r := code.room(s, copies))]
            old = out.get(texts[to])
            rooms += [old.limit] if old and old.limit else []
            out[texts[to]] = Found(texts[to], old.order if old else to, min(rooms, default=None))
    va, _, raw, size = exe.sections['.data']; data = exe.b[raw:raw + size]
    wanted = {n.encode('cp932'): n for n in names if len(n) >= 2}
    for m in re.finditer(rb'[^\0]+', data):
        name = wanted.get(m[0])
        if name:
            old = out.get(name)
            out[name] = Found(name, old.order if old else va + m.start(), min(SLOT, old.limit or SLOT) if old else SLOT, True)
    return sorted(out.values(), key=lambda f: f.order)


def locked(path):
    """코드가 네 조각의 상수로 갖고 있는 암호화된 문장. movaps 두 쌍과 mov 둘로 칸에 옮긴 뒤 푼다"""
    exe = Exe(path); out = []
    for m in re.finditer(rb'\x0f\x28\x05(....)\x0f\x29\x05....' * 2 + rb'\xc7\x05....(....)' * 2, exe.b, re.S):
        a, b = (exe.offset(struct.unpack('<I', x)[0] - exe.base) for x in m.groups()[:2])
        text = bytes(x ^ y for x, y in zip(exe.b[a:a + 16] + exe.b[b:b + 16] + m[3] + m[4], KEY)).split(b'\0')[0]
        if not text.isascii():                                    # 영문은 함수 이름이다
            out.append(text.decode('cp932'))
    return list(dict.fromkeys(out))


def main():
    rows = {r.ja: r for r in tsv.load()}
    found = {f.ja: f for f in scan(sys.argv[1], rows)}
    new, gone = [f for f in found.values() if f.ja not in rows], [r for r in rows.values() if r.ja not in found and r.kind != 'data']
    changed = [f for f in found.values() if f.ja in rows and rows[f.ja].limit != f.limit]
    hidden = [ja for ja in locked(sys.argv[1]) if ja not in rows]
    print(f'실행 파일 {len(found)}문장, 표 {len(rows)}문장: 표에 없는 문장 {len(new)}, 표에 없는 암호화된 문장 {len(hidden)}, '
          f'실행 파일에 없는 문장 {len(gone)}, 칸 크기가 다른 문장 {len(changed)}')
    if '--update' in sys.argv:
        for f in new:
            rows[f.ja] = tsv.Row(tsv.make_id(f.ja), f.ja)
        for f in found.values():
            rows[f.ja] = rows[f.ja]._replace(limit=f.limit)
        for ja in hidden:
            rows[ja] = tsv.Row(tsv.make_id(ja), ja, limit=LOCKED, kind='data')
        tsv.save(tsv.STRINGS, sorted(rows.values(), key=lambda r: found[r.ja].order if r.ja in found else 1 << 32))
        print('고침:', tsv.STRINGS.name)
    else:
        for ja in [f.ja for f in new][:50] + hidden:
            print('표에 없음:', tsv.escape(ja))
        for r in gone[:50]:
            print('실행 파일에 없음:', tsv.escape(r.ja))


if __name__ == '__main__':
    devenv.use_venv()
    main()
