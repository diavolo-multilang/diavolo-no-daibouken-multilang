"""대리 winmm.dll의 껍데기 함수, 내보내기 목록, 시험용 이름표를 만든다."""
from devenv import ROOT, write

LIST = ROOT / 'loader' / 'proxy' / 'winmm_exports.txt'
ORDINAL_ONLY = 2   # 이름 없이 번호로만 내보내는 함수


def names():
    lines = LIST.read_text(encoding='utf-8').splitlines()
    return [s.strip() for s in lines if s.strip() and not s.startswith('#')]


def generate(out):
    ns = names()
    count = len(ns) + 1   # 마지막 칸은 번호로만 부르는 함수
    asm = ['    .intel_syntax noprefix', '    .text']
    for i in range(count):
        asm += [f'    .globl _winmm_{i}', f'_winmm_{i}:', f'    jmp dword ptr [_proxy_table + {4 * i}]']
    for i in range(count):
        asm += [f'first_{i}:', f'    push {i}', '    jmp first_call']
    # 처음 불릴 때: 진짜 주소를 찾아 표에 적고 그리로 뛴다. 인자와 돌아갈 주소는 스택에 그대로 있다.
    asm += ['first_call:', '    call _proxy_resolve', '    add esp, 4', '    jmp eax',
            '    .data', '    .globl _proxy_table', '    .p2align 2', '_proxy_table:']
    asm += [f'    .long first_{i}' for i in range(count)]
    write(out / 'proxy_stubs.S', '\n'.join(asm) + '\n')

    df = ['LIBRARY winmm.dll', 'EXPORTS'] + [f'    {n} = winmm_{i}' for i, n in enumerate(ns)]
    df.append(f'    winmm_ordinal_{ORDINAL_ONLY} = winmm_{len(ns)} @{ORDINAL_ONLY} NONAME')
    write(out / 'winmm.def', '\n'.join(df) + '\n')

    rows = ''.join(f'    "{n}",\n' for n in ns)
    write(
        out / 'proxy_names.h', f'#define PROXY_COUNT {len(ns)}\n#define PROXY_ORDINAL {ORDINAL_ONLY}\n'
        f'static const char *const PROXY_NAMES[PROXY_COUNT] = {{\n{rows}}};\n')
