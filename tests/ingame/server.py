"""게임 시험의 업데이트 서버. 시험에서는 진짜 GitHub에 접속하지 않는다: 게임 폴더에 복사한 winmm.dll의 주소(update_source)를 바꾼다."""
import struct

SIZE = 516                              # net.h의 Source: host[64], port, secure, key[64바이트], path[160]
NOWHERE = ('127.0.0.1', 1, 0)           # 아무도 듣지 않아 거절되는 자리
MARK = 'Diavolo multi-language loader'.encode('utf-16-le')     # version.rc의 ProductName. 우리 로더를 알아본다


def _wide(text, n):
    data = text.encode('utf-16-le'); assert len(data) < n * 2, text
    return data + bytes(n * 2 - len(data))


def locate(data):
    """update_source가 있는 자리. 꼭 한 곳이어야 한다"""
    found = []
    for host in ('github.com', NOWHERE[0]):
        want = _wide(host, 64); at = data.find(want)
        while at >= 0:
            if data[at + 130:at + 132] in (b'\0\0', b'\1\0') and data[at + 196:at + 198] == b'/\0':
                found.append(at)
            at = data.find(want, at + 1)
    if len(found) != 1:
        raise AssertionError(f'winmm.dll에서 업데이트 주소를 {len(found)}곳 찾았다')
    return found[0]


def source(data):
    """(host, port, secure, key, path)"""
    at = locate(data)
    text = lambda a, b: data[at + a:at + b].decode('utf-16-le').split('\0')[0]
    return (text(0, 128), *struct.unpack_from('<HH', data, at + 128), data[at + 132:at + 196], text(196, SIZE))


def patched(data, host, port, secure, key=None, path=None):
    """주소를 바꾼 사본. key와 path를 안 주면 있던 것을 둔다"""
    at = locate(data); out = bytearray(data)
    out[at:at + 132] = _wide(host, 64) + struct.pack('<HH', port, secure)
    if key is not None:
        assert len(key) == 64
        out[at + 132:at + 196] = key
    if path is not None:
        out[at + 196:at + SIZE] = _wide(path, 160)
    return bytes(out)


def cut_off_all(folder):
    """folder 아래의 우리 로더가 진짜 주소를 가리키면 거절되는 자리로 바꾼다. 서버를 정해 둔 것은 그대로다"""
    for dll in folder.rglob('winmm.dll'):
        data = dll.read_bytes()
        if (MARK in data or 'github.com'.encode('utf-16-le') in data) and source(data)[0] == 'github.com':
            dll.chmod(0o666)
            dll.write_bytes(patched(data, *NOWHERE))
