"""번역 표를 검사한다.   python tools/check.py [--list 알림이름]
오류가 하나라도 있으면 배포 파일을 만들지 않는다. 알림은 사람이 보고 판단한다."""
import re
import sys
from collections import Counter

import codes
import tsv

FORMAT = re.compile(r'%[-+ #.*0-9hlLqjzt]*.?', re.S)      # 로더의 textfile.c와 같은 규칙
KANA = re.compile('[\u3041-\u3096\u30a1-\u30fa\uff66-\uff9d]')
NAME_BYTES, NUMBER_BYTES = 30, 4      # %s와 %d에 들어갈 수 있는 긴 값의 어림


def _row(r, lang):
    """한 줄, 한 언어의 (오류, 알림)"""
    text = getattr(r, lang)
    if r.kind == 'never':
        return [('never', f'번역하면 안 되는 문장이 {lang}로 번역되어 있다')], []
    try:
        size = len(codes.encode(text)) + 1
    except codes.Unencodable as e:
        return [('character', str(e))], []
    errors, warnings = [], []
    if r.limit and size > r.limit:
        errors.append(('too-long', f'{size}바이트가 필요한데 칸은 {r.limit}바이트다: {text}'))
    formats = FORMAT.findall(r.ja)
    if FORMAT.findall(text) != formats:
        errors.append(('format', f'%s, %d 등이 원문과 다르다 (퍼센트 기호는 전각 ％로 쓴다): {r.ja} → {text}'))
    args = [f for f in formats if f != '%%']
    if r.limit and args and not errors:
        longest = size + sum((NAME_BYTES if f[-1] == 's' else NUMBER_BYTES) - len(f) for f in args)
        if longest > r.limit:
            warnings.append(('may-overflow', f'긴 이름이 들어가면 {longest}바이트, 칸은 {r.limit}바이트다: {text}'))
    if not errors and size > len(codes.encode(r.ja)) + 1:
        warnings.append(('wide', f'원문보다 넓다: {r.ja} → {text}'))
    if KANA.search(text):
        warnings.append(('kana', f'가나가 남아 있다: {text}'))
    return errors, warnings


def run(rows):
    """(오류, 알림). 항목은 (id, 이름, 설명)"""
    errors, warnings, seen = [], [], set()
    for r in rows:
        if r.id != tsv.make_id(r.ja):
            errors.append((r.id, 'id', f'id와 원문이 맞지 않는다. 원문은 고치면 안 된다: {r.ja}'))
        if r.ja in seen:
            errors.append((r.id, 'duplicate', f'같은 문장이 두 번 있다: {r.ja}'))
        seen.add(r.ja)
        for lang in tsv.LANGS:
            if getattr(r, lang):
                e, w = _row(r, lang)
                errors += [(r.id, *x) for x in e]; warnings += [(r.id, *x) for x in w]
    return errors, warnings


def main():
    rows = tsv.load()
    errors, warnings = run(rows)
    for rid, name, text in errors:
        print(f'오류 {name} [{rid}] {tsv.escape(text)}')
    for lang in tsv.LANGS:
        done = sum(1 for r in rows if getattr(r, lang)); todo = sum(1 for r in rows if r.kind != 'never') - done
        print(f'{lang}: 번역 {done}, 남음 {todo}')
    print(f'오류 {len(errors)}개, 알림:', ', '.join(f'{k} {n}' for k, n in Counter(w[1] for w in warnings).items()) or '없음')
    if '--list' in sys.argv:
        wanted = sys.argv[sys.argv.index('--list') + 1]
        for rid, name, text in warnings:
            if name == wanted:
                print(f'알림 {name} [{rid}] {tsv.escape(text)}')
    return 1 if errors else 0


if __name__ == '__main__':
    sys.exit(main())
