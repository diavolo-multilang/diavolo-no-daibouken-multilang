"""번역 표와 그림 속의 글자를 검사한다.   python tools/check.py [--list 알림이름]
오류가 하나라도 있으면 배포 파일을 만들지 않는다. 알림은 사람이 보고 판단한다."""
import re
import sys
import unicodedata
from collections import Counter

import codes
import screen
import tsv

FORMAT = re.compile(r'%[-+ #.*0-9hlLqjzt]*.?', re.S)      # 로더의 textfile.c와 같은 규칙
PARTICLE = re.compile('은\\(는\\)|이\\(가\\)|을\\(를\\)|과\\(와\\)|와\\(과\\)|아\\(야\\)|\\(으\\)로|\\(이\\)')      # 로더의 compose.c가 앞말에 맞춰 줄이는 표시
NAME_BYTES, NUMBER_BYTES = 29, 4      # %s와 %d에 들어갈 수 있는 긴 값의 어림. 아이템 이름 칸은 30바이트다
OTHER_NAMES = {'%s: 적 이름': 19, '%s: 색 이름': 13}      # 줄의 note에 이렇게 적혀 있으면 이 길이로 본다
ODD = {        # 그 언어에 쓰지 않는 글자. 퍼센트 기호만은 어느 언어에서나 전각이다. 반각은 게임이 서식으로 읽는다
    'ko': re.compile('[\x01-\x09\x0b-\x1f\u3041-\u3096\u30a1-\u30fa\uff66-\uff9d\u4e00-\u9fff々〆\uff01-\uff04\uff06-\uff5e]'),      # 탭 같은 제어 문자(네모로 나온다), 가나, 한자, 전각 숫자·영문·부호
    'en': re.compile('[^ -\\[\\]-~\n％★☆♪※→←○]'),      # ASCII(¥로 보이는 역슬래시만 빼고)와 게임의 기호 몇 개를 뺀 모든 글자
}
NAME, MESSAGE = screen.Place('이름', 3, 285), screen.Place('메시지', 3, 312)      # screen.tsv에 없는 글의 자리. 칸이 20이나 30바이트면 이름이다
FRAME = {'사망 목록': '%s死亡'}          # 이 자리의 글은 이 문장에 끼워져 나온다
EXEMPT = {'ko': '용어:', 'en': 'term:'}   # note에 이렇게 시작하는 이유를 적으면 용어표와 달라도 된다
BRACKETS = '「」『』【】'                  # 한국어는 원문의 괄호를 그대로 쓴다. 다르게 쓴 이유는 note에 '괄호:'로 적는다


def _finder(terms):
    """용어를 긴 것부터 찾는다. 가타카나 이름은 다른 낱말의 일부가 아니어야 하고, 사이에 가운뎃점이 있어도 된다"""
    def one(term):
        before, after = ('(?<![ァ-ヺー])' if re.match('[ァ-ヺー]', term) else ''), ('(?![ァ-ヺー])' if re.search('[ァ-ヺー]$', term) else '')
        return before + '・?'.join(map(re.escape, term)) + after
    return re.compile('|'.join(one(t) for t in sorted(terms, key=len, reverse=True)) or '(?!)')


def _drawn(text):
    """화면에 나올 때와 폭이 비슷한 글. 이름은 길이를 모르므로 빼고, 수는 세 자리로, 조사는 하나만 센다"""
    text = PARTICLE.sub(lambda m: m[0].replace('(', '').replace(')', '') if m[0].startswith('(') else m[0][:m[0].index('(')], text)
    return FORMAT.sub(lambda m: '%' if m[0] == '%%' else '' if m[0][-1] == 's' else '000', text)


def _row(r, lang, places, frames):
    """한 줄, 한 언어의 (오류, 알림)"""
    text = getattr(r, lang)
    if r.kind == 'never':
        return [('never', f'번역하면 안 되는 문장이 {lang}로 번역되어 있다')], []
    try:
        size = len(codes.encode(text)) + 1
    except codes.Unencodable as e:
        return [('character', str(e))], []
    if odd := ODD[lang].search(text):
        return [('character', f'{lang}에 쓰지 않는 글자 {odd[0]!r}: {text}')], []
    errors, warnings = [], []
    if r.limit and size > r.limit:
        errors.append(('too-long', f'{size}바이트가 필요한데 칸은 {r.limit}바이트다: {text}'))
    formats = FORMAT.findall(r.ja)
    if FORMAT.findall(text) != formats:
        errors.append(('format', f'%s, %d 등이 원문과 다르다 (퍼센트 기호는 전각 ％로 쓴다): {r.ja} → {text}'))
    if lang == 'ko' and '괄호:' not in r.note:
        ja = unicodedata.normalize('NFKC', r.ja)
        if odd := [b for b in BRACKETS if text.count(b) != ja.count(b)]:
            errors.append(('bracket', f'{" ".join(odd)}의 수가 원문과 다르다. 앞뒤 줄의 번역이 섞이지 않았는지 본다: {r.ja} → {text}'))
    args = [f for f in formats if f != '%%']
    mark = PARTICLE.search(text)
    if mark and not any(f != '%%' for f in FORMAT.findall(text[:mark.start()])):
        errors.append(('particle', f'앞에 %s나 %d가 없어 "{mark[0]}"이 화면에 그대로 나온다: {text}'))
    if r.limit and args and not errors:
        name = next((n for words, n in OTHER_NAMES.items() if words in r.note), NAME_BYTES)
        longest = size + sum((name if f[-1] == 's' else NUMBER_BYTES) - len(f) for f in args) \
            + sum((4 if m[0] == '(으)로' else 2) - len(codes.encode(m[0])) for m in PARTICLE.finditer(text))
        if longest > r.limit:
            warnings.append(('may-overflow', f'긴 이름이 들어가면 {longest}바이트, 칸은 {r.limit}바이트라 이름이 줄어든다: {text}'))
    for name, font, room in places.get(r.id) or [NAME if r.limit in (20, 30) else MESSAGE]:
        full = frames[lang, name].replace('%s', text) if (lang, name) in frames else text
        if (width := max(screen.width(font, line) for line in _drawn(full).split('\n'))) > room:
            errors.append(('too-wide', f'화면에서 {width}픽셀인데 자리({name})는 {room}픽셀이다: {full}'))
    return errors, warnings


def run(rows, terms=None, places=None):
    """(오류, 알림). 항목은 (id, 이름, 설명). terms는 언어마다의 용어표, places는 문장마다 그려지는 자리"""
    errors, warnings, seen, called = [], [], set(), {}
    places = screen.places() if places is None else places
    frames = {(lang, name): getattr(r, lang) for r in rows for name, ja in FRAME.items() if r.ja == ja for lang in tsv.LANGS if getattr(r, lang)}
    terms = {lang: tsv.glossary(lang) for lang in tsv.LANGS} if terms is None else terms
    find = {lang: _finder(t) for lang, t in terms.items()}
    for r in rows:
        if r.id != tsv.make_id(r.ja):
            errors.append((r.id, 'id', f'id와 원문이 맞지 않는다. 원문은 고치면 안 된다: {r.ja}'))
        if r.ja in seen:
            errors.append((r.id, 'duplicate', f'같은 문장이 두 번 있다: {r.ja}'))
        seen.add(r.ja)
        for lang in tsv.LANGS:
            if getattr(r, lang):
                e, w = _row(r, lang, places, frames)
                if r.kind == 'data' and called.setdefault((lang, getattr(r, lang)), r) != r:
                    e.append(('same-name', f'{called[lang, getattr(r, lang)].ja}의 번역과 같아 게임에서 구별할 수 없다: {getattr(r, lang)}'))
                if lang in terms and r.kind != 'never' and EXEMPT[lang] not in r.note:
                    for ja in dict.fromkeys(m.replace('・', '') for m in find[lang].findall(unicodedata.normalize('NFKC', r.ja))):
                        if terms[lang][ja].casefold() not in getattr(r, lang).casefold():
                            w.append(('term', f'용어표에서 {ja}는 "{terms[lang][ja]}"다: {r.ja} → {getattr(r, lang)}'))
                errors += [(r.id, *x) for x in e]; warnings += [(r.id, *x) for x in w]
    return errors, warnings


def main():
    rows = tsv.load()
    errors, warnings = run(rows)
    try:
        import pictures                                     # Pillow를 쓴다. 표만 고치는 사람은 파이썬만 있어도 되게 여기서 불러온다
        errors += [('pictures.tsv', 'picture', text) for text in pictures.problems(pictures.load(rows=rows))]
    except ImportError:
        print('알림: Pillow가 없어 그림 속의 글자는 보지 않았다')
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
