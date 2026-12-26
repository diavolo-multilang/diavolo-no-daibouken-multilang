"""게임 시험의 업데이트 서버. 시험에서는 진짜 GitHub에 접속하지 않는다: 게임 폴더에 복사한 winmm.dll의 주소(update_source)를 바꾼다."""
import http.server
import struct
import sys
import threading
import time
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent

SIZE = 516                              # net.h의 Source: host[64], port, secure, key[64바이트], path[160]
NOWHERE = ('127.0.0.1', 1, 0)           # 아무도 듣지 않아 거절되는 자리
MARK = 'Diavolo multi-language loader'.encode('utf-16-le')     # version.rc의 ProductName. 우리 로더를 알아본다
PATH = '/releases/'
TITLE = '모험 떠나자'                 # 새 판에서 달라지는 타이틀 첫 줄(원래는 「모험 떠나기」)
NOTES = 'ko: 시험으로 만든 새 판입니다.\nko: 타이틀 첫 줄이 바뀝니다.\nen: A release made by the tests.\nen: The first title line changes.\nja: テスト用の版です。\n'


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


class Server:
    """127.0.0.1에서 새 판의 update.txt와 압축 파일을 주고, 받은 요청을 차례대로 적는다. mode로 대답을 바꾼다:
    ok, latest(깔린 것과 같은 버전), drop(대답 없이 끊는다), 404, sign(서명이 틀림), format(다른 형식), slow(압축 파일을 천천히),
    cut(압축 파일을 중간에 끊는다), tamper(압축 파일의 한 바이트가 다르다), hold(update.txt를 go를 켤 때까지 조금씩)"""
    def __init__(self, work):
        self.mode, self.requests, self.go, self.served = 'ok', [], threading.Event(), threading.Event()     # served: update.txt를 다 보냈다
        outer = self

        class Handler(http.server.BaseHTTPRequestHandler):
            def do_GET(self):
                outer.requests.append(self.path); outer._answer(self)

            def log_message(self, *_):
                pass

        class Quiet(http.server.ThreadingHTTPServer):
            daemon_threads = True

            def handle_error(self, request, client_address):       # 로더가 받다가 끊는 것은 시험의 잘못이 아니다
                pass

        self.http = Quiet(('127.0.0.1', 0), Handler); self.port = self.http.server_address[1]
        self._release(Path(work))
        threading.Thread(target=self.http.serve_forever, daemon=True).start()

    def close(self):
        self.go.set(); self.http.shutdown(); self.http.server_close()

    def __enter__(self):
        return self

    def __exit__(self, *_):
        self.close()

    def _release(self, work):
        """build/dist에서 더 새 판을 만든다. 버전을 올리고 타이틀 첫 줄을 바꾸며, winmm.dll도 이 서버를 가리키게 하고 뒤에 몇 바이트를 붙여 바뀌게 한다"""
        if str(ROOT / 'tools') not in sys.path:
            sys.path.insert(0, str(ROOT / 'tools'))
        import build
        import package
        import sign
        self.secret = sign.new(); self.key = sign.public(self.secret)        # 시험에서만 쓰는 열쇠. 저장하지 않는다
        files = {n: (build.DIST / n).read_bytes() for n in package.FILES}
        self.installed = old = build.version(files['diavo_lang/ko.txt'].decode('utf-8-sig'))
        y, m, d = map(int, old.split('.')); self.version = f'{y}.{m}.{d + 1}'
        for n in ('diavo_lang/ko.txt', 'diavo_lang/en.txt'):
            files[n] = files[n].replace(f'# version: {old}'.encode(), f'# version: {self.version}'.encode(), 1)
        line = '冒険に出る\t모험 떠나기'.encode('utf-8'); assert line in files['diavo_lang/ko.txt']
        files['diavo_lang/ko.txt'] = files['diavo_lang/ko.txt'].replace(line, f'冒険に出る\t{TITLE}'.encode('utf-8'), 1)
        files['winmm.dll'] = patched(files['winmm.dll'], '127.0.0.1', self.port, 0, self.key, PATH) + b'a release made by the tests'
        assert source(files['winmm.dll'])[:3] == ('127.0.0.1', self.port, 0)       # 깐 DLL이 진짜 GitHub를 가리키면 안 된다
        files['diavo_lang/version.txt'] = build.version_txt(self.version, files)
        work.mkdir(parents=True, exist_ok=True)
        zip_path = work / f'diavolo-multilang-{self.version}.zip'
        with zipfile.ZipFile(zip_path, 'w', zipfile.ZIP_DEFLATED, compresslevel=1) as z:
            for name, data in files.items():
                z.writestr(name, data)
        notes = work / 'news.txt'; notes.write_text(f'version: {self.version}\n{NOTES}', encoding='utf-8')
        self.files, self.name, self.package, self.update = files, zip_path.name, zip_path.read_bytes(), package.announce(zip_path, self.secret, notes)

    def point(self, folder, language='ko', check=True, alive=True):
        """folder의 로더를 모두 이 서버로 돌리고 settings.ini를 쓴다. 시험이 업데이트 확인을 켜는 길은 이것뿐이다. alive가 아니면 아무도 듣지 않는 자리로"""
        host, port, secure = ('127.0.0.1', self.port, 0) if alive else NOWHERE
        dlls = [d for d in folder.rglob('winmm.dll') if MARK in d.read_bytes()]
        if not dlls:
            raise AssertionError('게임 폴더에 우리 winmm.dll이 없다')
        for dll in dlls:
            data = dll.read_bytes(); dll.chmod(0o666); dll.write_bytes(patched(data, host, port, secure, self.key, PATH))
        (folder / 'diavo_lang').mkdir(exist_ok=True)
        (folder / 'diavo_lang' / 'settings.ini').write_bytes(
            f'[loader]\r\nlanguage={language}\r\n[update]\r\ncheck={"on" if check else "off"}\r\n'.encode())

    def signed(self, body):
        """이 서버의 열쇠로 서명 줄을 붙인다"""
        import sign
        return body + f'sign: {sign.sign(self.secret, body).hex()}\n'.encode('ascii')

    def _answer(self, h):
        mode = self.mode
        if mode == 'drop':
            h.close_connection = True; return
        text = h.path == PATH + 'latest/download/update.txt'
        if mode == '404' or not text and h.path != f'{PATH}download/{self.version}/{self.name}':
            h.send_error(404); return
        body = self.update if text else self.package
        if text and mode == 'sign':
            body = body[:-2] + (b'1' if body[-2:-1] == b'0' else b'0') + b'\n'
        if text and mode in ('format', 'latest'):                # 바꾼 다음 서명을 새로 붙인다
            old, new = ((b'diavolo-multilang update 1', b'diavolo-multilang update 2') if mode == 'format'
                        else (f'version: {self.version}'.encode(), f'version: {self.installed}'.encode()))
            body = self.signed(body[:body.rindex(b'sign: ')].replace(old, new, 1))
        if not text and mode == 'tamper':                     # 길이도 압축 파일로서도 멀쩡하고 첫 파일의 시각만 다르다. 해시로만 알 수 있다
            body = body[:10] + bytes([body[10] ^ 1]) + body[11:]
        h.send_response(200); h.send_header('Content-Length', str(len(body))); h.end_headers()
        try:
            if text and mode == 'hold':                            # 받는 쪽이 기다리다 끊지 않게 조금씩 보낸다
                sent = 0
                while not self.go.wait(0.5) and sent < len(body) - 1:
                    h.wfile.write(body[sent:sent + 1]); h.wfile.flush(); sent += 1
                h.wfile.write(body[sent:])
            elif not text and mode == 'slow':
                step = len(body) // 100 + 1
                for at in range(0, len(body), step):
                    h.wfile.write(body[at:at + step]); h.wfile.flush(); time.sleep(0.3)
            elif not text and mode == 'cut':
                h.wfile.write(body[:len(body) // 2]); h.close_connection = True
            else:
                h.wfile.write(body)
            if text:
                self.served.set()
        except OSError:
            h.close_connection = True
