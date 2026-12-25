#include "net.h"
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <winhttp.h>

enum { BLOCK = 16384 };
int net_patience = 10000;

static int cancelled(NetProgress *p) { return p && InterlockedCompareExchange(&p->cancel, 0, 0) != 0; }

static HINTERNET open_session(int secure, int wait) {
    HINTERNET s = NULL;
    if (secure) {
        s = WinHttpOpen(L"diavolo-multilang", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
        if (!s) s = WinHttpOpen(L"diavolo-multilang", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    } else {
        s = WinHttpOpen(L"diavolo-multilang", WINHTTP_ACCESS_TYPE_NO_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    }
    if (!s) return NULL;
    WinHttpSetTimeouts(s, wait, wait, wait, wait);
    DWORD policy = WINHTTP_OPTION_REDIRECT_POLICY_DISALLOW_HTTPS_TO_HTTP;
    WinHttpSetOption(s, WINHTTP_OPTION_REDIRECT_POLICY, &policy, sizeof policy);
    if (secure) {
        /* Windows 7은 TLS 1.2를 켜 주어야 한다. 1.3을 모르는 판에서는 1.2만으로 물러난다 */
        DWORD protos = WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2 | WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_3;
        if (!WinHttpSetOption(s, WINHTTP_OPTION_SECURE_PROTOCOLS, &protos, sizeof protos)) {
            protos = WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2;
            WinHttpSetOption(s, WINHTTP_OPTION_SECURE_PROTOCOLS, &protos, sizeof protos);
        }
    }
    return s;
}

static int parse_length(HINTERNET req, size_t cap, int *known, size_t *length) {
    wchar_t text[32]; DWORD bytes = sizeof text;
    *known = 0; *length = 0;
    if (!WinHttpQueryHeaders(req, WINHTTP_QUERY_CONTENT_LENGTH, WINHTTP_HEADER_NAME_BY_INDEX, text, &bytes, WINHTTP_NO_HEADER_INDEX))
        return GetLastError() == ERROR_WINHTTP_HEADER_NOT_FOUND;
    if (text[0] < L'0' || text[0] > L'9') return 0;
    wchar_t *end = NULL; unsigned long long v = wcstoull(text, &end, 10);
    if (!end || *end || v > (unsigned long long)cap) return 0;
    *known = 1; *length = (size_t)v;
    return 1;
}

static unsigned char *read_body(HINTERNET req, size_t cap, int has_len, size_t expected, size_t *got_out, NetProgress *progress) {
    size_t alloc = has_len && expected < 65536 ? expected : 4096;
    if (alloc > cap) alloc = cap;
    unsigned char *buf = malloc(alloc + 1);
    if (!buf) return NULL;
    size_t got = 0;
    for (;;) {
        if (cancelled(progress)) goto fail;
        DWORD avail = 0;
        if (!WinHttpQueryDataAvailable(req, &avail)) goto fail;
        if (!avail) break;
        while (avail > 0) {
            if (cancelled(progress)) goto fail;
            if (got == cap) {                                                               /* 이미 cap만큼 받았다. 1바이트라도 더 오면 넘친 것이다 */
                unsigned char extra; DWORD n = 0;
                if (!WinHttpReadData(req, &extra, 1, &n) || n > 0) goto fail;
                goto done;
            }
            DWORD want = avail > BLOCK ? BLOCK : avail;
            if (want > cap - got) want = (DWORD)(cap - got);
            if (got + want > alloc) {
                size_t next = alloc ? (alloc <= cap / 2 ? alloc * 2 : cap) : 4096;
                if (next < got + want) next = got + want;
                if (next > cap) next = cap;
                unsigned char *grown = realloc(buf, next + 1);
                if (!grown) goto fail;
                buf = grown; alloc = next;
            }
            DWORD n = 0;
            if (!WinHttpReadData(req, buf + got, want, &n)) goto fail;
            if (!n) goto done;
            got += n; avail -= n;
            if (progress) InterlockedExchange(&progress->got, got > (size_t)LONG_MAX ? LONG_MAX : (LONG)got);
        }
    }
done:
    if (has_len && got != expected) goto fail;
    buf[got] = 0; *got_out = got;
    return buf;
fail:
    free(buf);
    return NULL;
}

unsigned char *net_get(const Source *from, const wchar_t *path, size_t cap, size_t *size, NetProgress *progress) {
    if (size) *size = 0;
    if (!from || !from->host[0] || !path || cap == (size_t)-1) return NULL;
    if (progress) { InterlockedExchange(&progress->got, 0); InterlockedExchange(&progress->total, 0); }
    if (cancelled(progress)) return NULL;

    int wait = net_patience;
    HINTERNET session = open_session(from->secure, wait), conn = NULL, req = NULL;
    unsigned char *out = NULL;
    if (!session) return NULL;
    conn = WinHttpConnect(session, from->host, from->port, 0);
    if (!conn) goto close;

    size_t a = wcsnlen(from->path, sizeof from->path / sizeof *from->path), b = wcslen(path);
    if (wcsnlen(from->host, sizeof from->host / sizeof *from->host) >= sizeof from->host / sizeof *from->host || a >= sizeof from->path / sizeof *from->path) goto close;
    wchar_t *target = malloc((a + b + 1) * sizeof(wchar_t));
    if (!target) goto close;
    memcpy(target, from->path, a * sizeof(wchar_t)); memcpy(target + a, path, (b + 1) * sizeof(wchar_t));
    DWORD flags = WINHTTP_FLAG_REFRESH | (from->secure ? WINHTTP_FLAG_SECURE : 0);
    req = WinHttpOpenRequest(conn, L"GET", target, NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, flags);
    free(target);
    if (!req) goto close;

    DWORD disable = WINHTTP_DISABLE_COOKIES | WINHTTP_DISABLE_AUTHENTICATION, logon = WINHTTP_AUTOLOGON_SECURITY_LEVEL_HIGH, rwait = (DWORD)wait;
    if (!WinHttpSetOption(req, WINHTTP_OPTION_DISABLE_FEATURE, &disable, sizeof disable)) goto close;
    if (!WinHttpSetOption(req, WINHTTP_OPTION_AUTOLOGON_POLICY, &logon, sizeof logon)) goto close;
    WinHttpSetOption(req, WINHTTP_OPTION_RECEIVE_RESPONSE_TIMEOUT, &rwait, sizeof rwait);
    if (cancelled(progress)) goto close;
    if (!WinHttpSendRequest(req, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0)) goto close;
    if (cancelled(progress) || !WinHttpReceiveResponse(req, NULL)) goto close;

    DWORD status = 0, status_bytes = sizeof status;
    if (!WinHttpQueryHeaders(req, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &status, &status_bytes, WINHTTP_NO_HEADER_INDEX) || status != 200)
        goto close;

    int has_len = 0; size_t expected = 0, got = 0;
    if (!parse_length(req, cap, &has_len, &expected)) goto close;
    if (has_len && progress) InterlockedExchange(&progress->total, expected > (size_t)LONG_MAX ? LONG_MAX : (LONG)expected);
    out = read_body(req, cap, has_len, expected, &got, progress);
    if (out && size) *size = got;
close:
    if (req) WinHttpCloseHandle(req);
    if (conn) WinHttpCloseHandle(conn);
    if (session) WinHttpCloseHandle(session);
    return out;
}
