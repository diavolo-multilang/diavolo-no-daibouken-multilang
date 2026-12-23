"""게임에 넣을 한글 글꼴을 만든다. 원본에서 우리가 쓰는 글자만 남기고 이름을 바꾼다.
   python tools/make_font.py <Noto Sans CJK KR 계열 OTF>  →  assets/hangul.otf"""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import devenv

NAME = 'DiavoHangul'


def main(source):
    import codes
    from fontTools import subset
    from fontTools.ttLib import TTFont
    font = TTFont(source)
    opt = subset.Options(layout_features=[], name_IDs=['*'], name_languages=['*'], notdef_outline=True, hinting=True,
                         drop_tables=['BASE', 'GDEF', 'GPOS', 'GSUB', 'VORG', 'vhea', 'vmtx', 'DSIG'])
    sub = subset.Subsetter(opt); sub.populate(text=''.join(codes.TABLE)); sub.subset(font)
    old, table = font['name'], font['name']
    table.names = [n for n in old.names if n.nameID in (0, 5, 7, 8, 9, 10, 13, 14) and n.langID == 0x409]
    for name_id, text in ((1, NAME), (2, 'Regular'), (3, NAME + ' 1'), (4, NAME), (6, NAME)):
        table.setName(text, name_id, 3, 1, 0x409)
    cff = font['CFF '].cff; cff.fontNames = [NAME]
    top = cff.topDictIndex[0]; top.FullName = top.FamilyName = NAME
    font['OS/2'].ulCodePageRange1 = 1 | 1 << 19        # 라틴, 한국어
    out = devenv.ROOT / 'assets' / 'hangul.otf'
    out.parent.mkdir(exist_ok=True); font.save(out)
    print(out.name, out.stat().st_size, '바이트')


if __name__ == '__main__':
    devenv.use_venv()
    main(sys.argv[1])
