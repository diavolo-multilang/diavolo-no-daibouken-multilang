"""번역 표에서 배포 파일을 만든다.   python tools/export.py ko  →  build/dist/diavo_lang/ko.txt"""
import sys

import check
import tsv
from devenv import BUILD, ROOT


def build(rows, lang, header):
    errors, _ = check.run(rows)
    if errors:
        raise SystemExit('번역 표에 오류가 있어 만들지 않았다. python tools/check.py로 확인할 것\n'
                         + '\n'.join(f'{name} [{rid}] {text}' for rid, name, text in errors[:20]))
    body = [tsv.escape(r.ja) + '\t' + tsv.escape(getattr(r, lang)) for r in rows if getattr(r, lang)]
    return header.rstrip('\n') + '\n\n' + '\n'.join(body) + '\n'


def main(lang):
    header = (ROOT / 'translations' / f'{lang}.header.txt').read_text(encoding='utf-8')
    out = BUILD / 'dist' / 'diavo_lang' / f'{lang}.txt'
    out.parent.mkdir(parents=True, exist_ok=True)
    text = build(tsv.load(), lang, header)
    out.write_bytes(('\ufeff' + text.replace('\n', '\r\n')).encode('utf-8'))   # 오래된 메모장에서도 바르게 열리게
    return out


if __name__ == '__main__':
    print('만듦:', main(sys.argv[1]))
