#include "pictures.h"
#include "file.h"
#include "log.h"
#include "patterns.h"
#include "picfile.h"
#include <MinHook.h>
#include <stdlib.h>

enum { LANGS = 64, SPOTS = 4096 };
static const PicFile *files[LANGS];
static struct Spot { int lang, sheet, x, y, w, h, ours; } spots[SPOTS];      /* 게임의 그림 sheet의 네모 → 우리 그림 */
static int count, now;

int pictures_load(int lang, const wchar_t *path) {
    size_t size; void *bytes = file_read(path, &size);
    if (lang < 0 || lang >= LANGS || !bytes) return 0;
    files[lang] = picfile_parse(bytes, size); free(bytes);
    const wchar_t *name = wcsrchr(path, L'\\');
    if (files[lang]) log_line("%ls: %d texts in pictures", name ? name + 1 : path, files[lang]->count);
    else log_line("%ls cannot be used: pictures stay as they are", name ? name + 1 : path);
    return files[lang] != NULL;
}
void pictures_use(int lang) { now = lang; }

/* 색표와 투명색 등은 원래 그림의 것을 그대로 쓴다 */
static int copy(const Pic *p, const BaseImage *im, const unsigned char *from, int (*make)(const BaseImage *)) {
    BaseImage own = *im;
    own.w = own.pitch = p->w; own.h = p->h; own.pixels = malloc((size_t)p->w * p->h);
    if (!own.pixels) return -1;
    picfile_draw(p, from, im->pitch, im->palette, own.pixels);
    int graph = make(&own);
    free(own.pixels);
    return graph;
}

static void find_texts(int lang, int graph, const BaseImage *im, int (*make)(const BaseImage *)) {
    int places = 0, known = 0;
    for (int i = 0; i < files[lang]->count; i++) {
        const Pic *p = files[lang]->pics + i; int ours = -1;
        if (p->sheet_w != im->w || p->sheet_h != im->h) continue;
        for (int k = 0; k < p->places; k++, places++) {
            const unsigned char *from = im->pixels + p->at[k].y * im->pitch + p->at[k].x;
            if (count == SPOTS || !picfile_knows(p, picfile_sum(from, im->pitch, p->w, p->h, im->palette))) continue;
            if (ours < 0 && (ours = copy(p, im, from, make)) < 0) break;      /* 내용이 같은 네모는 그림 하나를 함께 쓴다 */
            spots[count++] = (struct Spot){lang, graph, p->at[k].x, p->at[k].y, p->w, p->h, ours}; known++;
        }
    }
    if (places) log_line("picture %dx%d: %d of %d texts, language %d", im->w, im->h, known, places, lang);
}
void pictures_made(int graph, const BaseImage *im, int (*make)(const BaseImage *)) {
    int kept = 0;
    for (int i = 0; i < count; i++) if (spots[i].sheet != graph) spots[kept++] = spots[i];      /* 같은 번호를 다시 쓰는 다른 그림일 수 있다 */
    count = kept;
    if (im->kind[4] != 1 || im->kind[5] != 8) return;                          /* 표의 그림은 모두 8비트 색표다 */
    for (int lang = 0; lang < LANGS; lang++) if (files[lang]) find_texts(lang, graph, im, make);
}

void pictures_redirect(int *graph, int *sx, int *sy, int w, int h) {
    for (const struct Spot *s = spots; s < spots + count; s++)
        if (s->sheet == *graph && s->lang == now && *sx >= s->x && *sy >= s->y && *sx + w <= s->x + s->w && *sy + h <= s->y + s->h) {
            *graph = s->ours; *sx -= s->x; *sy -= s->y; return;
        }
}

/* ---- 가로채기 */
static int (__cdecl *real_create)(void *, int, int, const BaseImage *, const BaseImage *, int, int);
static int (__cdecl *make_graph)(const BaseImage *);
static int (__cdecl *real_draw)(int, int, int, int, int, int, int, int, int, int);

static int __cdecl on_create(void *info, int again, int graph, const BaseImage *colours, const BaseImage *alpha, int flag, int later) {
    static int making; int failed = real_create(info, again, graph, colours, alpha, flag, later);
    if (!failed && !making && colours) { making = 1; pictures_made(graph, colours, make_graph); making = 0; }      /* 우리가 만드는 그림도 이리로 온다 */
    return failed;
}
static int __cdecl on_draw(int x, int y, int sx, int sy, int w, int h, int graph, int clear, int turn_x, int turn_y) {
    pictures_redirect(&graph, &sx, &sy, w, h);
    return real_draw(x, y, sx, sy, w, h, graph, clear, turn_x, turn_y);
}
int pictures_install(const Image *im) {
    int a, b, c;
    void *create = image_find(im, PATTERN_CREATE_GRAPH, &a), *draw = image_find(im, PATTERN_DRAW_RECT, &b);
    *(void **)&make_graph = image_find(im, PATTERN_GRAPH_FROM_IMAGE, &c);
    return a == 1 && b == 1 && c == 1
        && MH_CreateHook(create, (void *)on_create, (void **)&real_create) == MH_OK && MH_CreateHook(draw, (void *)on_draw, (void **)&real_draw) == MH_OK
        && MH_EnableHook(draw) == MH_OK && MH_EnableHook(create) == MH_OK;
}
