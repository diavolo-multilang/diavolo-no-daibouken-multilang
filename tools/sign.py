"""업데이트에 넣는 서명(ECDSA P-256). 로더는 여기서 만든 비밀 열쇠로 서명한 것만 설치한다.
    python tools/sign.py --new               열쇠를 만들고 공개 열쇠를 보여 준다. 이미 있으면 보여 주기만 한다
    python tools/sign.py --backup <파일>      비밀 열쇠를 다른 PC에서도 읽을 수 있게 적는다. 이 파일은 남에게 보이면 안 된다
    python tools/sign.py --restore <파일>     적어 둔 것에서 되살린다
비밀 열쇠는 저장소 밖(%LOCALAPPDATA%/diavolo-dev/sign)에 이 Windows 계정으로만 풀리게 잠가 둔다."""
import argparse
import ctypes as C
import hashlib
from pathlib import Path

import devenv

KEY = devenv.DEV / 'sign' / 'update.key'
HEAD = b'ECS2' + (32).to_bytes(4, 'little')         # Windows의 비밀 열쇠 모양: 머리 8바이트, 공개 열쇠 X와 Y, 비밀 수. 저마다 32바이트
BCRYPT, CRYPT32, KERNEL32 = (C.WinDLL(name, use_last_error=True) for name in ('bcrypt', 'crypt32', 'kernel32'))


class Blob(C.Structure):
    _fields_ = [('size', C.c_ulong), ('data', C.c_void_p)]


def ask(name, *args):
    status = getattr(BCRYPT, name)(*args)
    if status:
        raise OSError(f'{name}: {status & 0xFFFFFFFF:#x}')


def algorithm():
    alg = C.c_void_p()
    ask('BCryptOpenAlgorithmProvider', C.byref(alg), C.c_wchar_p('ECDSA_P256'), None, 0)
    return alg


def new():
    """새 비밀 열쇠"""
    key, out, size = C.c_void_p(), C.create_string_buffer(104), C.c_ulong()
    ask('BCryptGenerateKeyPair', algorithm(), C.byref(key), 256, 0)
    ask('BCryptFinalizeKeyPair', key, 0)
    ask('BCryptExportKey', key, None, C.c_wchar_p('ECCPRIVATEBLOB'), out, len(out), C.byref(size), 0)
    return out.raw


def public(secret):
    """로더에 넣는 공개 열쇠"""
    return secret[8:72]


def sign(secret, data):
    key, out, size = C.c_void_p(), C.create_string_buffer(64), C.c_ulong()
    ask('BCryptImportKeyPair', algorithm(), None, C.c_wchar_p('ECCPRIVATEBLOB'), C.byref(key), secret, len(secret), 0)
    ask('BCryptSignHash', key, None, hashlib.sha256(data).digest(), 32, out, len(out), C.byref(size), 0)
    return out.raw


def locked(name, data):
    """이 Windows 계정으로 잠그거나(CryptProtectData) 푼 것(CryptUnprotectData)"""
    held, out = C.create_string_buffer(data, len(data)), Blob()
    if not getattr(CRYPT32, name)(C.byref(Blob(len(data), C.addressof(held))), None, None, None, None, 1, C.byref(out)):
        raise C.WinError(C.get_last_error())
    try:
        return C.string_at(out.data, out.size)
    finally:
        KERNEL32.LocalFree(C.c_void_p(out.data))


def load():
    """비밀 열쇠. 이 PC에 없으면 None"""
    return locked('CryptUnprotectData', KEY.read_bytes()) if KEY.exists() else None


def save(secret):
    KEY.parent.mkdir(parents=True, exist_ok=True)
    KEY.write_bytes(locked('CryptProtectData', secret))


def main(args=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    do = ap.add_mutually_exclusive_group(required=True)
    do.add_argument('--new', action='store_true'); do.add_argument('--backup', type=Path); do.add_argument('--restore', type=Path)
    opt, secret = ap.parse_args(args), load()
    if opt.backup:
        if secret is None:
            raise SystemExit('이 PC에 비밀 열쇠가 없다')
        opt.backup.write_text(secret.hex() + '\n', encoding='ascii')
        return print('적었다. 이 파일을 가진 사람은 누구나 업데이트에 서명할 수 있다. 인터넷에 올리지 말고 이 PC가 아닌 곳에 둘 것')
    if opt.restore:
        if secret is not None:
            raise SystemExit(f'이미 비밀 열쇠가 있다. 바꾸려면 먼저 옮겨 둘 것: {KEY.name}')
        secret = bytes.fromhex(opt.restore.read_text(encoding='ascii'))
        try:
            sign(secret, b'')                       # 열쇠가 아니면 Windows가 거절한다
        except OSError:
            raise SystemExit('비밀 열쇠를 적은 파일이 아니다')
        save(secret)
    elif secret is None:
        secret = new(); save(secret)
    print('공개 열쇠. loader/src/source.c의 key에 적는다')
    key = [f'0x{b:02x}' for b in public(secret)]
    print('\n'.join(', '.join(key[i:i + 16]) + ',' for i in range(0, 64, 16)))


if __name__ == '__main__':
    devenv.use_venv()
    main()
