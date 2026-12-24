#include "strings.h"
#include "rules.inc"      /* 번역 표의 kind 열에서 만든다 */
#include <stdlib.h>
#include <string.h>

/* 숫자 → 열쇠 표. 문장은 내용의 해시로, 주소는 주소 그대로 찾는다 */
typedef struct { unsigned id; int key; } Slot;                /* key는 1을 더해 적는다. 0은 빈칸 */
typedef struct { Slot *slots; unsigned size, used; } Map;

static const char **japanese;                                 /* 열쇠 → 일본어 */
static int keys;
static struct { const char **text; int count; } langs[64];
static int lang_count = 1;
static Map by_text, by_pointer;

static unsigned spread(unsigned x) { x *= 2654435761u; return x ^ x >> 16; }

static int map_find(const Map *m, unsigned id, const char *ja) {
    if (!m->size) return -1;
    for (unsigned i = spread(id); m->slots[i & (m->size - 1)].key; i++) {
        const Slot *s = &m->slots[i & (m->size - 1)];
        if (s->id == id && (!ja || !strcmp(japanese[s->key - 1], ja))) return s->key - 1;
    }
    return -1;
}

static void map_put(Map *m, unsigned id, int key) {
    if (m->used * 2 >= m->size) {
        Map bigger = {.size = m->size ? m->size * 2 : 16384};
        if (!(bigger.slots = calloc(bigger.size, sizeof(Slot)))) return;
        for (unsigned i = 0; i < m->size; i++) if (m->slots[i].key) map_put(&bigger, m->slots[i].id, m->slots[i].key - 1);
        free(m->slots); *m = bigger;
    }
    unsigned i = spread(id);
    while (m->slots[i & (m->size - 1)].key) i++;
    m->slots[i & (m->size - 1)] = (Slot){id, key + 1};
    m->used++;
}

static unsigned hash(const char *s) {
    unsigned h = 2166136261u;
    while (*s) h = (h ^ (unsigned char)*s++) * 16777619u;
    return h;
}

static int in(const char *const *list, int count, const char *ja) {
    for (int i = 0; i < count; i++) if (!strcmp(list[i], ja)) return 1;
    return 0;
}

int strings_kind(const char *ja) {
    if (!strncmp(ja, "\x98\x62\x95\xB6", 4) || !strncmp(ja, "\x8D\x73\x9E\xF2", 4)) return KIND_NEVER;   /* 話文…, 行橙…: 통신 명령 */
    if (in(NEVER, sizeof NEVER / sizeof *NEVER, ja)) return KIND_NEVER;
    if (in(PUSH, sizeof PUSH / sizeof *PUSH, ja)) return KIND_PUSH;
    return in(DATA, sizeof DATA / sizeof *DATA, ja) ? KIND_DATA : KIND_TEXT;
}

int strings_find(const char *ja) { return map_find(&by_text, hash(ja), ja); }
int strings_languages(void) { return lang_count; }
int strings_count(void) { return keys; }
int strings_key_of(const char *pointer) { return map_find(&by_pointer, (unsigned)(size_t)pointer, NULL); }

void strings_register(int key, const char *original) {
    if (strings_key_of(original) < 0) map_put(&by_pointer, (unsigned)(size_t)original, key);
}

static int key_for(const char *ja) {
    int key = strings_find(ja);
    if (key >= 0) return key;
    if (keys % 4096 == 0) {
        const char **more = realloc(japanese, (keys + 4096) * sizeof *more);
        if (!more) return -1;
        japanese = more;
    }
    japanese[keys] = ja;
    map_put(&by_text, hash(ja), keys);
    strings_register(keys, ja);
    return keys++;
}

int strings_add(const TextFile *file) {
    if (lang_count == 64) return -1;
    const char **text = calloc(keys + file->count + 1, sizeof *text);
    if (!text) return -1;
    for (int i = 0; i < file->count; i++) {
        const TextRow *r = &file->rows[i];
        int key = strings_kind(r->ja) == KIND_NEVER ? -1 : key_for(r->ja);
        if (key < 0) continue;
        text[key] = r->text;
        strings_register(key, r->text);
    }
    langs[lang_count].text = text; langs[lang_count].count = keys;
    return lang_count++;
}

const char *strings_text(int lang, int key) {
    const char *t = lang > 0 && lang < lang_count && key < langs[lang].count ? langs[lang].text[key] : NULL;
    return t ? t : japanese[key];
}

const char *strings_shown(int lang, const char *text) {
    int key = lang ? strings_find(text) : -1;
    return key >= 0 && strings_kind(text) == KIND_DATA ? strings_text(lang, key) : text;
}
