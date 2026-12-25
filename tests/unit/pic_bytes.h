/* 시험용 그림 글자 파일(.pic)을 바이트로 적는다 */
#ifndef PIC_BYTES_H
#define PIC_BYTES_H
static unsigned char file[4096]; static int size;
static void b(int v) { file[size++] = (unsigned char)v; }
static void s(int v) { b(v & 255); b(v >> 8 & 255); }
static void l(unsigned v) { s(v & 0xFFFF); s(v >> 16); }
static void start(int count) { size = 0; b('D'); b('P'); b('I'); b('C'); s(1); s(count); }
enum { KEEP, PAINT, COPY };
static void run(int kind, int n, int x, int y) { s(kind << 14 | n); if (kind == PAINT) b(x); if (kind == COPY) { s(x); s(y); } }
#endif
