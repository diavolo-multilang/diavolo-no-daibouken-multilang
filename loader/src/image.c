#include "image.h"
#include <windows.h>
#include <stdlib.h>
#include <string.h>

static const IMAGE_NT_HEADERS32 *headers(const unsigned char *b) {
    const IMAGE_DOS_HEADER *dos = (const void *)b;
    if (!b || dos->e_magic != IMAGE_DOS_SIGNATURE || dos->e_lfanew < (LONG)sizeof *dos || dos->e_lfanew > 0x1000) return NULL;
    const IMAGE_NT_HEADERS32 *nt = (const void *)(b + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE || nt->OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR32_MAGIC) return NULL;
    return nt;
}

int image_open(Image *im, void *module) {
    memset(im, 0, sizeof *im);
    const IMAGE_NT_HEADERS32 *nt = headers(module);
    if (!nt) return 0;
    im->base = module; im->entry = nt->OptionalHeader.AddressOfEntryPoint; im->built = nt->FileHeader.TimeDateStamp;
    const IMAGE_SECTION_HEADER *s = IMAGE_FIRST_SECTION(nt);
    for (int i = 0; i < nt->FileHeader.NumberOfSections; i++, s++) {
        struct { const char *name; unsigned *at, *size; } want[] = {
            {".text", &im->text, &im->text_size}, {".rdata", &im->rdata, &im->rdata_size},
            {".data", &im->data, &im->data_size}, {".reloc", &im->reloc, &im->reloc_size}};
        for (int k = 0; k < 4; k++)
            if (!strncmp((const char *)s->Name, want[k].name, 8)) { *want[k].at = s->VirtualAddress; *want[k].size = s->Misc.VirtualSize; }
    }
    return im->text && im->rdata && im->data && im->reloc;
}

void *image_find(const Image *im, const char *pattern, int *count) {
    unsigned char want[256], any[256]; int n = 0;
    for (const char *p = pattern; *p && n < 256; p += 2) {
        while (*p == ' ') p++;
        any[n] = *p == '?';
        want[n] = any[n] ? 0 : (unsigned char)strtoul((char[3]){p[0], p[1], 0}, NULL, 16);
        n++;
    }
    unsigned char *at = im->base + im->text, *end = at + im->text_size - n, *first = NULL;
    *count = 0;
    for (; at <= end; at++) {
        if (!(at = memchr(at, want[0], end - at + 1))) break;      /* 모양의 첫 바이트는 늘 정해져 있다 */
        int i = 1;
        while (i < n && (any[i] || at[i] == want[i])) i++;
        if (i == n && !(*count)++) first = at;
    }
    return first;
}

void **image_import(const Image *im, const char *dll, const char *name) {
    const IMAGE_DATA_DIRECTORY *dir = &headers(im->base)->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (!dir->VirtualAddress) return NULL;
    for (const IMAGE_IMPORT_DESCRIPTOR *d = (void *)(im->base + dir->VirtualAddress); d->Name; d++) {
        if (_stricmp((char *)im->base + d->Name, dll) || !d->OriginalFirstThunk) continue;
        const IMAGE_THUNK_DATA32 *names = (void *)(im->base + d->OriginalFirstThunk);
        for (unsigned i = 0; names[i].u1.AddressOfData; i++)
            if (!(names[i].u1.Ordinal & IMAGE_ORDINAL_FLAG32)
                && !strcmp((char *)((IMAGE_IMPORT_BY_NAME *)(im->base + names[i].u1.AddressOfData))->Name, name))
                return (void **)(im->base + d->FirstThunk) + i;
    }
    return NULL;
}

void image_each_reloc(const Image *im, void (*fn)(unsigned *site, void *arg), void *arg) {
    const IMAGE_DATA_DIRECTORY *dir = &headers(im->base)->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_BASERELOC];
    unsigned char *at = im->base + dir->VirtualAddress, *end = at + dir->Size;
    while (dir->VirtualAddress && at + sizeof(IMAGE_BASE_RELOCATION) <= end) {
        const IMAGE_BASE_RELOCATION *block = (void *)at;
        if (block->SizeOfBlock < sizeof *block) break;
        const WORD *item = (const void *)(block + 1), *last = (const void *)(at + block->SizeOfBlock);
        for (; item < last; item++)
            if (*item >> 12 == IMAGE_REL_BASED_HIGHLOW) fn((unsigned *)(im->base + block->VirtualAddress + (*item & 0xFFF)), arg);
        at += block->SizeOfBlock;
    }
}

int image_poke(void *where, const void *bytes, unsigned size) {
    DWORD old;
    if (!VirtualProtect(where, size, PAGE_EXECUTE_READWRITE, &old)) return 0;
    memcpy(where, bytes, size);
    VirtualProtect(where, size, old, &old);
    FlushInstructionCache(GetCurrentProcess(), where, size);
    return 1;
}

int image_call(unsigned char *site, unsigned size, const void *to) {
    unsigned char code[7] = {0xE8, 0, 0, 0, 0, 0x90, 0x90};
    int distance = (int)((const unsigned char *)to - (site + 5));
    memcpy(code + 1, &distance, 4);
    return image_poke(site, code, size);
}
