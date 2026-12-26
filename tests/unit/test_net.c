/* 로컬 HTTP 서버로 net_get을 시험한다. 다른 컴퓨터에는 접속하지 않는다. */
#include <winsock2.h>
#include <ws2tcpip.h>
#include "test.h"
#include "net.h"
#include <stdio.h>
#include <stdlib.h>

static SOCKET listener = INVALID_SOCKET;
static unsigned short server_port;
static HANDLE stop_event, accept_thread;
static CRITICAL_SECTION lock;
static char last_request[4096];
static volatile LONG slow_sent, active_clients;
static unsigned char big_body[40000];

static void send_all(SOCKET s, const void *data, size_t len) {
    const char *p = data;
    while (len > 0) {
        int n = send(s, p, (int)len, 0);
        if (n <= 0) return;
        p += n; len -= (size_t)n;
    }
}

static void send_str(SOCKET s, const char *t) { send_all(s, t, strlen(t)); }

static int read_request(SOCKET s, char *buf, int cap) {
    int total = 0;
    while (total < cap - 1) {
        int n = recv(s, buf + total, cap - 1 - total, 0);
        if (n <= 0) break;
        total += n; buf[total] = 0;
        if ((unsigned char)buf[0] == 0x16) return -1;                                       /* TLS ClientHello: 암호화 시험에서 곧바로 끊는다 */
        if (strstr(buf, "\r\n\r\n")) break;
    }
    buf[total] = 0;
    return total;
}

static DWORD WINAPI handle_client(void *arg) {
    SOCKET s = (SOCKET)(uintptr_t)arg;
    char req[4096] = "", path[256] = "", head[512];
    if (read_request(s, req, sizeof req) <= 0) { closesocket(s); return 0; }
    sscanf(req, "GET %255s", path);
    EnterCriticalSection(&lock);
    strncpy(last_request, req, sizeof last_request - 1); last_request[sizeof last_request - 1] = 0;
    LeaveCriticalSection(&lock);

    if (!strcmp(path, "/base/exact")) {
        send_str(s, "HTTP/1.1 200 OK\r\nContent-Length: 11\r\nConnection: close\r\n\r\nhello world");
    } else if (!strcmp(path, "/base/nolen")) {
        send_str(s, "HTTP/1.1 200 OK\r\nConnection: close\r\n\r\nno length body");
    } else if (!strcmp(path, "/base/empty")) {
        send_str(s, "HTTP/1.1 200 OK\r\nContent-Length: 0\r\nConnection: close\r\n\r\n");
    } else if (!strcmp(path, "/base/big")) {
        snprintf(head, sizeof head, "HTTP/1.1 200 OK\r\nContent-Length: %u\r\nConnection: close\r\n\r\n", (unsigned)sizeof big_body);
        send_str(s, head); send_all(s, big_body, sizeof big_body);
    } else if (!strcmp(path, "/base/big-nolen")) {
        send_str(s, "HTTP/1.1 200 OK\r\nConnection: close\r\n\r\n");
        send_all(s, big_body, sizeof big_body);
    } else if (!strcmp(path, "/base/redir-rel")) {
        send_str(s, "HTTP/1.1 302 Found\r\nLocation: /base/exact\r\nSet-Cookie: sid=leak\r\nContent-Length: 0\r\nConnection: close\r\n\r\n");
    } else if (!strcmp(path, "/base/redir-abs")) {
        snprintf(head, sizeof head, "HTTP/1.1 302 Found\r\nLocation: http://127.0.0.1:%u/base/exact\r\nContent-Length: 0\r\nConnection: close\r\n\r\n", server_port);
        send_str(s, head);
    } else if (!strcmp(path, "/base/loop")) {
        send_str(s, "HTTP/1.1 302 Found\r\nLocation: /base/loop\r\nContent-Length: 0\r\nConnection: close\r\n\r\n");
    } else if (!strcmp(path, "/base/missing")) {
        send_str(s, "HTTP/1.1 404 Not Found\r\nContent-Length: 4\r\nConnection: close\r\n\r\nnope");
    } else if (!strcmp(path, "/base/short")) {
        send_str(s, "HTTP/1.1 200 OK\r\nContent-Length: 100\r\nConnection: close\r\n\r\nonly twelve!");
    } else if (!strcmp(path, "/base/short-chunk")) {
        send_str(s, "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\nConnection: close\r\n\r\n10\r\nhello");
    } else if (!strcmp(path, "/base/overcap-early")) {
        /* Content-Length는 200이지만 본문은 100바이트만 보내고 멈춘다. 헤더에서 거르지 않으면 읽고 기다리게 된다 */
        char body[100]; memset(body, 'A', sizeof body);
        send_str(s, "HTTP/1.1 200 OK\r\nContent-Length: 200\r\nConnection: close\r\n\r\n");
        send_all(s, body, sizeof body);
        WaitForSingleObject(stop_event, 1500);
    } else if (!strcmp(path, "/base/auth")) {
        send_str(s, "HTTP/1.1 401 Unauthorized\r\nWWW-Authenticate: Basic realm=\"x\"\r\nContent-Length: 0\r\nConnection: close\r\n\r\n");
    } else if (!strcmp(path, "/base/slow")) {
        unsigned char chunk[1000]; memset(chunk, 'S', sizeof chunk);
        InterlockedExchange(&slow_sent, 0);
        send_str(s, "HTTP/1.1 200 OK\r\nContent-Length: 100000\r\nConnection: close\r\n\r\n");
        for (int i = 0; i < 100 && WaitForSingleObject(stop_event, 0) != WAIT_OBJECT_0; i++) {
            int n = send(s, (const char *)chunk, sizeof chunk, 0);
            if (n <= 0) break;
            InterlockedExchangeAdd(&slow_sent, n);
            if (WaitForSingleObject(stop_event, 30) == WAIT_OBJECT_0) break;
        }
    } else if (!strcmp(path, "/base/hang")) {
        WaitForSingleObject(stop_event, 10000);
    } else {
        send_str(s, "HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\nConnection: close\r\n\r\n");
    }
    closesocket(s);
    InterlockedDecrement(&active_clients);
    return 0;
}

static DWORD WINAPI accept_loop(void *arg) {
    for (;;) {
        SOCKET c = accept(listener, NULL, NULL);
        if (c == INVALID_SOCKET) break;
        InterlockedIncrement(&active_clients);
        HANDLE t = CreateThread(NULL, 0, handle_client, (void *)(uintptr_t)c, 0, NULL);
        if (t) CloseHandle(t); else { closesocket(c); InterlockedDecrement(&active_clients); }
    }
    return 0;
}

static Source local_source(unsigned short port) {
    Source s = {L"127.0.0.1", port, 0, {0}, L"/base/"};
    return s;
}

static void start_server(void) {
    WSADATA wsa; CHECK_INT(WSAStartup(MAKEWORD(2, 2), &wsa), 0);
    InitializeCriticalSection(&lock);
    stop_event = CreateEventW(NULL, TRUE, FALSE, NULL);
    for (size_t i = 0; i < sizeof big_body; i++) big_body[i] = (unsigned char)((i * 37 + 11) & 0xFF);
    listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP); CHECK(listener != INVALID_SOCKET);
    struct sockaddr_in addr = {.sin_family = AF_INET, .sin_addr.s_addr = htonl(INADDR_LOOPBACK), .sin_port = 0};
    int len = sizeof addr;
    CHECK_INT(bind(listener, (struct sockaddr *)&addr, len), 0);
    CHECK_INT(getsockname(listener, (struct sockaddr *)&addr, &len), 0);
    server_port = ntohs(addr.sin_port);
    CHECK_INT(listen(listener, 16), 0);
    accept_thread = CreateThread(NULL, 0, accept_loop, NULL, 0, NULL); CHECK(accept_thread != NULL);
}

static void source_contract(void) {
    CHECK_INT((long long)sizeof(Source), 516);
    CHECK(!wcscmp(update_source.host, L"github.com"));
    CHECK_INT(update_source.port, 443);
    CHECK_INT(update_source.secure, 1);
    CHECK(!wcscmp(update_source.path, L"/diavolo-multilang/diavolo-no-daibouken-multilang/releases/"));
    int nonzero = 0; for (int i = 0; i < 64; i++) nonzero |= update_source.key[i];
    CHECK(nonzero);                       /* 열쇠를 비워 둔 채 내면 아무도 다음 업데이트를 받지 못한다 */
}

static void gets_exact_bytes_with_and_without_length(void) {
    Source s = local_source(server_port); size_t n = 99; NetProgress p = {0};
    unsigned char *a = net_get(&s, L"exact", 1024, &n, &p);
    CHECK(a != NULL);
    if (a) { CHECK_INT((long long)n, 11); CHECK(!memcmp(a, "hello world", 12)); CHECK_INT(p.total, 11); CHECK_INT(p.got, 11); free(a); }

    NetProgress p2 = {0}; n = 99;
    unsigned char *b = net_get(&s, L"nolen", 1024, &n, &p2);
    CHECK(b != NULL);
    if (b) { CHECK_INT((long long)n, 14); CHECK(!memcmp(b, "no length body", 15)); CHECK_INT(p2.total, 0); CHECK_INT(p2.got, 14); free(b); }

    n = 99;
    unsigned char *e = net_get(&s, L"empty", 1024, &n, NULL);
    CHECK(e != NULL);
    if (e) { CHECK_INT((long long)n, 0); CHECK_INT(e[0], 0); free(e); }

    NetProgress p3 = {0}; n = 0;
    unsigned char *big = net_get(&s, L"big", sizeof big_body, &n, &p3);
    CHECK(big != NULL);
    if (big) {
        CHECK_INT((long long)n, (long long)sizeof big_body);
        CHECK(!memcmp(big, big_body, sizeof big_body)); CHECK_INT(big[n], 0);
        CHECK_INT(p3.total, (long long)sizeof big_body); CHECK_INT(p3.got, p3.total);
        free(big);
    }
}

static int has_ci(const char *hay, const char *needle) {
    size_t n = strlen(needle);
    for (const char *p = hay; *p; p++) if (!_strnicmp(p, needle, n)) return 1;
    return 0;
}

static void follows_redirects_and_checks_headers(void) {
    Source s = local_source(server_port); size_t n = 0;
    unsigned char *a = net_get(&s, L"redir-rel", 1024, &n, NULL);
    CHECK(a != NULL);
    if (a) { CHECK_INT((long long)n, 11); CHECK(!memcmp(a, "hello world", 12)); free(a); }

    /* 방금 응답에 Set-Cookie가 있었지만 다음 요청에 Cookie를 보내지 않아야 한다 */
    char captured[4096];
    EnterCriticalSection(&lock); strcpy(captured, last_request); LeaveCriticalSection(&lock);
    CHECK(strstr(captured, "User-Agent: diavolo-multilang\r\n") != NULL);
    CHECK(!has_ci(captured, "\r\ncookie:"));
    CHECK(!has_ci(captured, "\r\nauthorization:"));

    unsigned char *b = net_get(&s, L"redir-abs", 1024, &n, NULL);
    CHECK(b != NULL);
    if (b) { CHECK_INT((long long)n, 11); CHECK(!memcmp(b, "hello world", 12)); free(b); }
}

static void rejects_errors_and_loops(void) {
    Source s = local_source(server_port); size_t n = 99;
    CHECK(net_get(&s, L"missing", 1024, &n, NULL) == NULL);
    CHECK(net_get(&s, L"loop", 1024, &n, NULL) == NULL);
    CHECK(net_get(&s, L"short", 1024, &n, NULL) == NULL);
    CHECK(net_get(&s, L"short-chunk", 1024, &n, NULL) == NULL);
    CHECK(net_get(&s, L"auth", 1024, &n, NULL) == NULL);
    Source tls = local_source(server_port); tls.secure = 1;
    CHECK(net_get(&tls, L"exact", 1024, &n, NULL) == NULL);                                 /* TLS를 켜고 평문 서버에 붙으면 실패해야 한다 */
    NetProgress pre = {.cancel = 1};
    CHECK(net_get(&s, L"exact", 1024, &n, &pre) == NULL);                                   /* 시작 전 취소 */
}

static void enforces_cap_both_ways(void) {
    Source s = local_source(server_port); size_t n = 0;
    CHECK(net_get(&s, L"big", sizeof big_body - 1, &n, NULL) == NULL);                      /* Content-Length로 미리 알림 */
    for (int i = 0; i < 2; i++) {                                                           /* 실제 본문이 cap(100) 또는 그 전(120)에서 멈춰도 알린 길이(200)로 바로 거절 */
        NetProgress over = {0}; DWORD t0 = GetTickCount();
        CHECK(net_get(&s, L"overcap-early", i ? 120 : 100, &n, &over) == NULL);
        CHECK_INT(over.total, 0); CHECK_INT(over.got, 0); CHECK(GetTickCount() - t0 < 500);
    }
    CHECK(net_get(&s, L"big-nolen", sizeof big_body - 1, &n, NULL) == NULL);                /* 길이 없이 넘침 */
    CHECK(net_get(&s, L"exact", 0, &n, NULL) == NULL);
    unsigned char *zero = net_get(&s, L"empty", 0, &n, NULL);
    CHECK(zero != NULL); if (zero) { CHECK_INT((long long)n, 0); free(zero); }
    unsigned char *ok = net_get(&s, L"big-nolen", sizeof big_body, &n, NULL);               /* 딱 맞으면 성공 */
    CHECK(ok != NULL);
    if (ok) { CHECK_INT((long long)n, (long long)sizeof big_body); CHECK(!memcmp(ok, big_body, sizeof big_body)); free(ok); }
}

typedef struct { Source s; NetProgress p; unsigned char *out; size_t size; } SlowJob;
static DWORD WINAPI slow_worker(void *arg) {
    SlowJob *j = arg;
    j->out = net_get(&j->s, L"slow", 200000, &j->size, &j->p);
    return 0;
}
static void cancels_during_slow_body(void) {
    SlowJob j = {.s = local_source(server_port)};
    HANDLE t = CreateThread(NULL, 0, slow_worker, &j, 0, NULL); CHECK(t != NULL);
    for (DWORD start = GetTickCount(); GetTickCount() - start < 2000 && j.p.got == 0; Sleep(10)) {}
    CHECK(j.p.got > 0); CHECK_INT(j.p.total, 100000);
    DWORD cancel_at = GetTickCount();
    InterlockedExchange(&j.p.cancel, 1);
    DWORD waited = WaitForSingleObject(t, 1500);
    DWORD elapsed = GetTickCount() - cancel_at;
    CloseHandle(t);
    CHECK_INT((long long)waited, (long long)WAIT_OBJECT_0);
    CHECK(j.out == NULL);
    CHECK(elapsed < 1000);
    CHECK(slow_sent < 100000);
    if (j.out) free(j.out);
}

static void times_out_and_handles_closed_port(void) {
    Source s = local_source(server_port); size_t n = 0;
    int saved = net_patience; net_patience = 400;
    DWORD t0 = GetTickCount();
    unsigned char *hung = net_get(&s, L"hang", 1024, &n, NULL);
    DWORD elapsed = GetTickCount() - t0;
    /* Windows WinHTTP 수신 시간 제한은 4초 눈금으로 움직인다. 기본 30초나 서버 10초보다 훨씬 먼저 끝나야 한다 */
    CHECK(hung == NULL); CHECK(elapsed >= 300 && elapsed < 6000);

    /* 열려 있지 않은 포트 하나를 골라 바로 닫는다 */
    SOCKET unused = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    struct sockaddr_in addr = {.sin_family = AF_INET, .sin_addr.s_addr = htonl(INADDR_LOOPBACK), .sin_port = 0};
    int len = sizeof addr;
    bind(unused, (struct sockaddr *)&addr, len); getsockname(unused, (struct sockaddr *)&addr, &len);
    unsigned short dead_port = ntohs(addr.sin_port);
    closesocket(unused);

    Source dead = local_source(dead_port);
    t0 = GetTickCount();
    unsigned char *refused = net_get(&dead, L"exact", 1024, &n, NULL);
    elapsed = GetTickCount() - t0;
    net_patience = saved;
    CHECK(refused == NULL); CHECK(elapsed < 3000);
}

static void stop_server(void) {
    SetEvent(stop_event);
    closesocket(listener);
    if (accept_thread) { WaitForSingleObject(accept_thread, 1000); CloseHandle(accept_thread); }
    for (DWORD t0 = GetTickCount(); active_clients > 0 && GetTickCount() - t0 < 1000; Sleep(10)) {}
    CloseHandle(stop_event);
    DeleteCriticalSection(&lock);
    WSACleanup();
}

TEST_MAIN(
    DWORD start_all = GetTickCount();
    start_server();
    RUN(source_contract)
    RUN(gets_exact_bytes_with_and_without_length)
    RUN(follows_redirects_and_checks_headers)
    RUN(rejects_errors_and_loops)
    RUN(enforces_cap_both_ways)
    RUN(cancels_during_slow_body)
    RUN(times_out_and_handles_closed_port)
    stop_server();
    CHECK(GetTickCount() - start_all < 10000);
)
