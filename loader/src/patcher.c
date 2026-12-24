#include "patcher.h"
#include "codes.h"
#include "strings.h"
#include <windows.h>
#include <stdlib.h>
#include <string.h>

enum { SLOT = 30, PUSH_IMM32 = 0x68 };

typedef struct { unsigned *site; const char *original; int key; } Ref;
typedef struct { char *cell; int key; char last[SLOT]; } NameSlot;      /* last: 우리가 마지막으로 넣은 글 */

static Image game;
static Ref *refs; static int ref_count, ref_cap;
static NameSlot slots[128]; static int slot_count;

static void visit(unsigned *site, void *seen) {
    unsigned char *at = (unsigned char *)site, *text = game.base + game.text, *rdata = game.base + game.rdata;
    const char *to = *(const char **)site;
    if (at < text || at >= text + game.text_size) return;
    if ((unsigned char *)to < rdata || (unsigned char *)to >= rdata + game.rdata_size) return;
    /* 앞 바이트가 0인지로 문장의 시작을 가리지 않는다. 앞이 주소이면 ASLR 때문에 0이 아니게 된다. 통째로 같은지만 본다 */
    if (!memchr(to, 0, min(1024u, (unsigned)(rdata + game.rdata_size - (unsigned char *)to)))) return;
    int key = strings_find(to);
    if (key < 0 || (strings_kind(to) == KIND_PUSH && at[-1] != PUSH_IMM32)) return;
    if (ref_count == ref_cap) {
        Ref *more = realloc(refs, (ref_cap + 8192) * sizeof *more);
        if (!more) return;
        refs = more; ref_cap += 8192;
    }
    refs[ref_count++] = (Ref){site, to, key};
    strings_register(key, to);
    ((char *)seen)[key] = 1;
}

/* 던전 이름은 코드가 가리키지 않고 .data의 30바이트 칸에 바로 들어 있다 */
static void find_slots(void) {
    char *at = (char *)game.base + game.data, *end = at + game.data_size;
    while (at < end) {
        if (!*at) { at++; continue; }
        size_t n = strnlen(at, end - at);
        int key = n >= 4 && n < SLOT ? strings_find(at) : -1;               /* 한 글자짜리는 이름 입력용 글자다 */
        if (key >= 0 && slot_count < 128) { slots[slot_count].cell = at; slots[slot_count].key = key; strcpy(slots[slot_count++].last, at); }
        at += n;
    }
}

/* 원문의 90%가 파일에 남아 있는지. 기존 한글판은 원문을 그대로 두고 코드만 다른 글을 가리키게 고쳤다. DATA는 원래 여기에 없다 */
static int originals_remain(char *seen) {
    const char *at = (const char *)game.base + game.rdata, *end = at + game.rdata_size; int found = 0, total = 0;
    memset(seen, 0, strings_count());
    while (at < end) {
        size_t n = strnlen(at, end - at);
        int key = n && at + n < end ? strings_find(at) : -1;
        if (key >= 0) seen[key] = 1;
        at += n + 1;
    }
    for (int key = 0; key < strings_count(); key++)
        if (strings_kind(strings_text(0, key)) != KIND_DATA) { total++; found += seen[key]; }
    return found && found * 10LL >= total * 9LL;
}

int patcher_scan(const Image *im, ScanStats *st) {
    int count = strings_count();
    char *seen = calloc(count + 1, 1);
    game = *im; ref_count = slot_count = 0;
    memset(st, 0, sizeof *st);
    if (!seen) return 0;
    image_each_reloc(im, visit, seen);
    find_slots();
    for (int i = 0; i < slot_count; i++) seen[slots[i].key] = 1;
    for (int lang = 1; lang < strings_languages(); lang++) {
        int found = 0, total = 0;
        for (int key = 0; key < count; key++)
            if (strings_text(lang, key) != strings_text(0, key) && strings_kind(strings_text(0, key)) != KIND_DATA) { total++; found += seen[key]; }
        if (total && (!st->keys_total || (long long)found * st->keys_total > (long long)st->keys_found * total)) { st->keys_found = found; st->keys_total = total; }
    }
    st->refs = ref_count; st->slots = slot_count;
    int known = ref_count && st->keys_found * 10LL >= st->keys_total * 9LL;
    st->already_translated = !known && originals_remain(seen);
    free(seen);
    return known;
}

void patcher_apply(int lang) {
    DWORD old; void *text = game.base + game.text;
    if (!VirtualProtect(text, game.text_size, PAGE_EXECUTE_READWRITE, &old)) return;
    for (int i = 0; i < ref_count; i++) {
        const char *t = strings_text(lang, refs[i].key);
        *refs[i].site = (unsigned)(size_t)(t == strings_text(0, refs[i].key) ? refs[i].original : t);
    }
    VirtualProtect(text, game.text_size, old, &old);
    FlushInstructionCache(GetCurrentProcess(), text, game.text_size);
    for (int i = 0; i < slot_count; i++) {
        NameSlot *s = &slots[i];
        const char *t = strings_text(lang, s->key);
        size_t n = codes_fit(t, SLOT - 1);
        if (strcmp(s->cell, s->last)) continue;                             /* 게임이 바꾼 칸은 두고 본다 */
        memcpy(s->cell, t, n); s->cell[n] = 0; strcpy(s->last, s->cell);
    }
}
