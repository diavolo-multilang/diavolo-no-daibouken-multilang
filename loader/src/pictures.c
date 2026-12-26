#include "pictures.h"
#include "file.h"
#include "log.h"
#include "patterns.h"
#include "picfile.h"
#include <MinHook.h>
#include <stdlib.h>

enum { LANGS = 64, SPOTS = 4096 };
static const PicFile *files[LANGS];
static struct Spot { int lang, effect, sheet, x, y, w, h, ours; } spots[SPOTS];      /* 게임의 그림 sheet의 네모 → 우리 그림 */
static int count, now, with_effects;

int pictures_load(int lang, const wchar_t *path) {
    size_t size; void *bytes = file_read(path, &size);
    if (lang < 0 || lang >= LANGS || !bytes) return 0;
    files[lang] = picfile_parse(bytes, size); free(bytes);
    const wchar_t *name = wcsrchr(path, L'\\');
    if (files[lang]) log_line("%ls: %d texts in pictures, %d of them sound effects", name ? name + 1 : path, files[lang]->count, pictures_effects(lang));
    else log_line("%ls cannot be used: pictures stay as they are", name ? name + 1 : path);
    return files[lang] != NULL;
}
int pictures_effects(int lang) {
    int n = 0;
    if (lang >= 0 && lang < LANGS && files[lang]) for (int i = 0; i < files[lang]->count; i++) n += files[lang]->pics[i].effect;
    return n;
}
void pictures_use(int lang, int effects) { now = lang; with_effects = effects; }

/* 투명색 등은 원래 그림의 것을 그대로 쓴다. 색표에는 없는 색만 더한다 */
static int copy(const Pic *p, const BaseImage *im, const unsigned char *from, int (*make)(const BaseImage *)) {
    BaseImage own = *im;
    own.w = own.pitch = p->w; own.h = p->h; own.pixels = malloc((size_t)p->w * p->h);
    if (!own.pixels) return -1;
    picfile_colours(p, from, im->pitch, own.palette);
    picfile_draw(p, from, im->pitch, own.palette, own.pixels);
    int graph = make(&own);
    free(own.pixels);
    return graph;
}

/* 뒤 버전은 같은 그림 아래에 줄을 더 붙이기도 한다(0.16-12: 2800 → 3000). 글자는 내용으로 다시 확인하므로 키가 가장 가까운 그림의 자리를 쓴다 */
static void find_texts(int lang, int graph, const BaseImage *im, int (*make)(const BaseImage *)) {
    int places = 0, known = 0, tall = 0;
    for (const Pic *p = files[lang]->pics; p < files[lang]->pics + files[lang]->count; p++)
        if (p->sheet_w == im->w && p->sheet_h <= im->h && p->sheet_h > tall) tall = p->sheet_h;
    for (int i = 0; i < files[lang]->count; i++) {
        const Pic *p = files[lang]->pics + i; int ours = -1;
        if (p->sheet_w != im->w || p->sheet_h != tall) continue;
        for (int k = 0; k < p->places; k++, places++) {
            const unsigned char *from = im->pixels + p->at[k].y * im->pitch + p->at[k].x;
            if (count == SPOTS || !picfile_knows(p, picfile_sum(from, im->pitch, p->w, p->h, im->palette))) continue;
            if (ours < 0 && (ours = copy(p, im, from, make)) < 0) break;      /* 내용이 같은 네모는 그림 하나를 함께 쓴다 */
            spots[count++] = (struct Spot){lang, p->effect, graph, p->at[k].x, p->at[k].y, p->w, p->h, ours}; known++;
        }
    }
    if (known || (places && tall == im->h)) log_line("picture %dx%d: %d of %d texts, language %d", im->w, im->h, known, places, lang);
}
void pictures_freed(int graph, int (*release)(int)) {
    int kept = 0, last = -1;
    for (int i = 0; i < count; i++) {
        struct Spot s = spots[i];
        if (s.sheet != graph && s.ours != graph) { spots[kept++] = s; continue; }
        if (s.sheet == graph && s.ours != last) release(last = s.ours);         /* 그림 하나를 함께 쓰는 네모는 이어져 있다 */
    }
    count = kept;
}
void pictures_made(int graph, const BaseImage *im, int (*make)(const BaseImage *), int (*release)(int)) {
    pictures_freed(graph, release);                                             /* 같은 번호를 다시 쓰는 다른 그림일 수 있다 */
    if (im->kind[4] != 1 || im->kind[5] != 8) return;                          /* 표의 그림은 모두 8비트 색표다 */
    for (int lang = 0; lang < LANGS; lang++) if (files[lang]) find_texts(lang, graph, im, make);
}

void pictures_redirect(int *graph, int *sx, int *sy, int w, int h) {
    for (const struct Spot *s = spots; s < spots + count; s++)
        if (s->sheet == *graph && s->lang == now && s->effect <= with_effects && *sx >= s->x && *sy >= s->y && *sx + w <= s->x + s->w && *sy + h <= s->y + s->h) {
            *graph = s->ours; *sx -= s->x; *sy -= s->y; return;
        }
}

/* ---- 가로채기 */
static int (__cdecl *real_create)(void *, int, int, const BaseImage *, const BaseImage *, int, int);
static int (__cdecl *make_graph)(const BaseImage *);
static int (__cdecl *real_draw)(int, int, int, int, int, int, int, int, int, int), (__cdecl *real_extend)(int, int, int, int, int, int, int, int, int, int);
static int (__cdecl *real_free)(int);

static int __cdecl on_create(void *info, int again, int graph, const BaseImage *colours, const BaseImage *alpha, int flag, int later) {
    static int making; int failed = real_create(info, again, graph, colours, alpha, flag, later);
    if (!failed && !making && colours) { making = 1; pictures_made(graph, colours, make_graph, real_free); making = 0; }      /* 우리가 만드는 그림도 이리로 온다 */
    return failed;
}
static int __cdecl on_draw(int x, int y, int sx, int sy, int w, int h, int graph, int clear, int turn_x, int turn_y) {
    pictures_redirect(&graph, &sx, &sy, w, h);
    return real_draw(x, y, sx, sy, w, h, graph, clear, turn_x, turn_y);
}
static int __cdecl on_extend(int left, int top, int right, int bottom, int sx, int sy, int w, int h, int graph, int clear) {      /* 크게 늘려 그린다 */
    pictures_redirect(&graph, &sx, &sy, w, h);
    return real_extend(left, top, right, bottom, sx, sy, w, h, graph, clear);
}
static int __cdecl on_free(int handle) { pictures_freed(handle, real_free); return real_free(handle); }

int pictures_install(const Image *im) {
    const struct { const char *pattern; void *ours, *real; } HOOKS[] = {
        {PATTERN_DRAW_RECT, (void *)on_draw, &real_draw}, {PATTERN_DRAW_EXTEND, (void *)on_extend, &real_extend},
        {PATTERN_FREE_HANDLE, (void *)on_free, &real_free}, {PATTERN_CREATE_GRAPH, (void *)on_create, &real_create}};
    enum { ALL = sizeof HOOKS / sizeof *HOOKS };
    void *at[ALL]; int found, ok = 1;
    *(void **)&make_graph = image_find(im, PATTERN_GRAPH_FROM_IMAGE, &found); ok &= found == 1;
    for (int i = 0; i < ALL; i++) { at[i] = image_find(im, HOOKS[i].pattern, &found); ok &= found == 1; }
    for (int i = 0; ok && i < ALL; i++) ok = MH_CreateHook(at[i], HOOKS[i].ours, HOOKS[i].real) == MH_OK;
    for (int i = 0; ok && i < ALL; i++) ok = MH_EnableHook(at[i]) == MH_OK;      /* 우리 그림을 만드는 것은 그릴 곳과 지울 곳이 모두 된 다음이다 */
    return ok;
}
