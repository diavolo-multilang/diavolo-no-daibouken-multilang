#include "archive.h"
#include "crypt.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <wctype.h>
#include "builds.inc"

static const Build *extra_builds;
static int extra_build_count;
static const ExeUnwrap *extra_unwraps;
static int extra_unwrap_count;

/* 팬 모음집의 diavo.exe는 원본의 PE 헤더 21~22바이트만 바꾸고 끝에 512바이트(.dloc)를 붙인 것이다 */
static const BytePatch UNWRAP_10_PATCHES[22] = {
    {302, 0x06}, {377, 0x40}, {384, 0x00}, {385, 0x00}, {386, 0x00}, {424, 0x94}, {425, 0xf4}, {426, 0x4d}, {428, 0xb4},
    {784, 0x00}, {785, 0x00}, {786, 0x00}, {787, 0x00}, {788, 0x00}, {792, 0x00}, {797, 0x00}, {798, 0x00}, {801, 0x00},
    {805, 0x00}, {806, 0x00}, {820, 0x00}, {823, 0x00}
};
static const BytePatch UNWRAP_12_PATCHES[21] = {
    {286, 0x06}, {361, 0xa0}, {368, 0x00}, {370, 0x00}, {408, 0xd4}, {409, 0x38}, {410, 0x4e}, {412, 0xb4},
    {768, 0x00}, {769, 0x00}, {770, 0x00}, {771, 0x00}, {772, 0x00}, {776, 0x00}, {781, 0x00}, {782, 0x00}, {785, 0x00},
    {789, 0x00}, {790, 0x00}, {804, 0x00}, {807, 0x00}
};
static const ExeUnwrap KNOWN_UNWRAPS[2] = {
    {
        {0xf7,0xb8,0xa7,0x5d,0xda,0x19,0xc1,0xd2,0x1d,0x50,0x7c,0xc5,0x3d,0x74,0x2d,0x0b}, 7621120,
        {0xcd,0xab,0xc2,0xa2,0x64,0x40,0x77,0xcf,0xb1,0x1c,0x8f,0x7a,0x36,0x43,0x59,0x99}, 7620608,
        UNWRAP_10_PATCHES, 22
    },
    {
        {0x55,0x42,0xdf,0x6f,0x65,0x77,0xff,0x4c,0x22,0x54,0xf3,0x2e,0x54,0xf1,0x38,0x0d}, 7643648,
        {0x65,0x62,0x94,0x27,0x06,0xe4,0xba,0xcb,0x95,0x40,0x7a,0x11,0x48,0xac,0x3f,0x09}, 7643136,
        UNWRAP_12_PATCHES, 21
    }
};
static const unsigned char SBR_MD5[16] = {
    0xf4,0x57,0xe1,0xb6,0xfa,0xd5,0x0e,0xdf,0xac,0xbf,0xb4,0x94,0xb3,0x41,0x88,0xba
};

void starter_set_extra_builds(const Build *extra, int count) { extra_builds = extra; extra_build_count = count > 0 ? count : 0; }
void starter_set_extra_unwraps(const ExeUnwrap *extra, int count) { extra_unwraps = extra; extra_unwrap_count = count > 0 ? count : 0; }
int starter_build_count(void) { return BUILD_COUNT; }

const Build *starter_find_build(const unsigned char md5[16]) {
    for (int i = 0; i < extra_build_count; i++) if (!memcmp(extra_builds[i].md5, md5, 16)) return &extra_builds[i];
    for (int i = 0; i < BUILD_COUNT; i++) if (!memcmp(BUILDS[i].md5, md5, 16)) return &BUILDS[i];
    return NULL;
}

const ExeUnwrap *starter_find_unwrap(const unsigned char md5[16], size_t size) {
    for (int i = 0; i < extra_unwrap_count; i++)
        if (extra_unwraps[i].wrapped_size == size && !memcmp(extra_unwraps[i].wrapped_md5, md5, 16)) return &extra_unwraps[i];
    for (int i = 0; i < 2; i++)
        if (KNOWN_UNWRAPS[i].wrapped_size == size && !memcmp(KNOWN_UNWRAPS[i].wrapped_md5, md5, 16)) return &KNOWN_UNWRAPS[i];
    return NULL;
}

int starter_unwrap_apply(const ExeUnwrap *u, unsigned char *buf, size_t size, size_t *out_size) {
    if (!u || !buf || size != u->wrapped_size || u->orig_size > size) return 0;
    for (int i = 0; i < u->patch_count; i++) {
        if ((size_t)u->patches[i].offset >= u->orig_size) return 0;
        buf[u->patches[i].offset] = u->patches[i].value;
    }
    unsigned char check[16];
    if (!crypt_md5(buf, u->orig_size, check) || memcmp(check, u->orig_md5, 16)) return 0;
    if (out_size) *out_size = u->orig_size;
    return 1;
}

int starter_is_sbr_md5(const unsigned char md5[16]) { return !memcmp(md5, SBR_MD5, 16); }

static int cancelled(volatile LONG *c) { return c && InterlockedCompareExchange(c, 0, 0) != 0; }

int starter_long_path(const wchar_t *path, wchar_t out[STARTER_PATH_MAX]) {
    if (!path || !*path) return 0;
    wchar_t full[STARTER_PATH_MAX];
    if (!wcsncmp(path, L"\\\\?\\", 4)) {
        size_t n = wcslen(path);
        if (n >= STARTER_PATH_MAX) return 0;
        wmemcpy(out, path, n + 1);
    } else {
        DWORD n = GetFullPathNameW(path, STARTER_PATH_MAX - 10, full, NULL);
        if (!n || n >= STARTER_PATH_MAX - 10) return 0;
        if (full[0] == L'\\' && full[1] == L'\\') swprintf(out, STARTER_PATH_MAX, L"\\\\?\\UNC\\%ls", full + 2);
        else if (full[1] == L':') swprintf(out, STARTER_PATH_MAX, L"\\\\?\\%ls", full);
        else { wmemcpy(out, full, n + 1); }
    }
    size_t len = wcslen(out);
    while (len > 4 && out[len - 1] == L'\\' && !(len == 7 && out[5] == L':')) out[--len] = 0;
    return 1;
}

unsigned char *starter_read_file(const wchar_t *path, size_t max_size, size_t *out_size, int *too_big, volatile LONG *cancel) {
    wchar_t lp[STARTER_PATH_MAX];
    if (out_size) *out_size = 0;
    if (too_big) *too_big = 0;
    if (!starter_long_path(path, lp)) return NULL;
    HANDLE f = CreateFileW(lp, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, NULL);
    if (f == INVALID_HANDLE_VALUE) return NULL;
    LARGE_INTEGER sz;
    if (!GetFileSizeEx(f, &sz) || sz.QuadPart < 0) { CloseHandle(f); return NULL; }
    if ((unsigned long long)sz.QuadPart > (unsigned long long)max_size) {
        if (too_big) *too_big = 1;
        CloseHandle(f); return NULL;
    }
    size_t total = (size_t)sz.QuadPart, at = 0;
    unsigned char *buf = malloc(total + 1);
    if (!buf) { CloseHandle(f); return NULL; }
    while (at < total) {
        if (cancelled(cancel)) { free(buf); CloseHandle(f); return NULL; }
        DWORD chunk = (total - at) > (1u << 20) ? (1u << 20) : (DWORD)(total - at), got = 0;
        if (!ReadFile(f, buf + at, chunk, &got, NULL) || !got) { free(buf); CloseHandle(f); return NULL; }
        at += got;
    }
    CloseHandle(f);
    buf[total] = 0;
    if (out_size) *out_size = total;
    return buf;
}

/* ---- 경로 검증 ---- */
static int is_reserved_name(const wchar_t *seg, size_t n) {
    static const wchar_t *const dev3[] = {L"con", L"prn", L"aux", L"nul"};
    size_t stem = 0;
    while (stem < n && seg[stem] != L'.') stem++;
    if (stem == 3) {
        for (int i = 0; i < 4; i++) if (!_wcsnicmp(seg, dev3[i], 3)) return 1;
    } else if (stem == 4) {
        if ((!_wcsnicmp(seg, L"com", 3) || !_wcsnicmp(seg, L"lpt", 3)) && seg[3] >= L'0' && seg[3] <= L'9') return 1;
    } else if (stem == 6) {
        if (!_wcsnicmp(seg, L"conin$", 6) || !_wcsnicmp(seg, L"clock$", 6)) return 1;
    } else if (stem == 7) {
        if (!_wcsnicmp(seg, L"conout$", 7)) return 1;
    }
    return 0;
}

int starter_clean_relpath(const wchar_t *raw, wchar_t out[260], int *is_dir) {
    if (is_dir) *is_dir = 0;
    if (!raw || !*raw) return 0;
    size_t len = wcslen(raw);
    if (len >= 240) return 0;
    if (raw[0] == L'/' || raw[0] == L'\\') return 0;
    int dir = 0;
    if (raw[len - 1] == L'/' || raw[len - 1] == L'\\') {
        dir = 1; len--;
        if (!len || raw[len - 1] == L'/' || raw[len - 1] == L'\\') return 0;
    }
    for (size_t i = 0; i < len; i++) {
        wchar_t c = raw[i];
        if (c < 0x20 || c == 0x7F || c == L':' || c == L'<' || c == L'>' || c == L'"' || c == L'|' || c == L'?' || c == L'*') return 0;
    }
    size_t out_n = 0; int depth = 0;
    for (size_t i = 0; i < len;) {
        size_t start = i;
        while (i < len && raw[i] != L'/' && raw[i] != L'\\') i++;
        size_t seg = i - start;
        if (!seg || ++depth > 16) return 0;
        if ((seg == 1 && raw[start] == L'.') || (seg == 2 && raw[start] == L'.' && raw[start + 1] == L'.')) return 0;
        if (raw[start + seg - 1] == L' ' || raw[start + seg - 1] == L'.') return 0;
        if (is_reserved_name(raw + start, seg)) return 0;
        if (out_n) out[out_n++] = L'\\';
        if (out_n + seg >= 259) return 0;
        wmemcpy(out + out_n, raw + start, seg);
        out_n += seg;
        if (i < len) {
            i++;
            if (i == len) return 0; /* 슬래시 뒤 비어 있음 */
        }
    }
    out[out_n] = 0;
    if (is_dir) *is_dir = dir;
    return out_n > 0;
}

/* ---- 중복 이름과 파일/폴더 충돌 검사 (대소문자 무시 해시 표) ---- */
typedef struct { wchar_t *key; int kind; /* 1=파일, 2=명시 폴더, 3=조상 폴더 */ } SeenSlot;
typedef struct { SeenSlot *slots; size_t cap; } SeenSet;

static unsigned hash_lower(const wchar_t *s, size_t n) {
    unsigned h = 2166136261u;
    for (size_t i = 0; i < n; i++) h = (h ^ (unsigned)towlower(s[i])) * 16777619u;
    return h;
}
static int eq_lower(const wchar_t *a, const wchar_t *b, size_t n) {
    for (size_t i = 0; i < n; i++) if (towlower(a[i]) != towlower(b[i])) return 0;
    return a[n] == 0;
}
static int seen_init(SeenSet *s, size_t count) {
    size_t cap = 64;
    while (cap < count * 8 + 16) cap *= 2;
    s->slots = calloc(cap, sizeof *s->slots);
    s->cap = s->slots ? cap : 0;
    return s->slots != NULL;
}
static void seen_free(SeenSet *s) {
    for (size_t i = 0; i < s->cap; i++) free(s->slots[i].key);
    free(s->slots); s->slots = NULL; s->cap = 0;
}
/* kind: 1=파일, 2=명시 폴더, 3=조상 폴더. 충돌·중복이면 0 */
static int seen_put(SeenSet *s, const wchar_t *path, size_t n, int kind) {
    unsigned h = hash_lower(path, n);
    size_t mask = s->cap - 1;
    for (size_t i = h & mask; ; i = (i + 1) & mask) {
        if (!s->slots[i].key) {
            s->slots[i].key = malloc((n + 1) * sizeof(wchar_t));
            if (!s->slots[i].key) return 0;
            wmemcpy(s->slots[i].key, path, n); s->slots[i].key[n] = 0;
            s->slots[i].kind = kind;
            return 1;
        }
        if (eq_lower(s->slots[i].key, path, n)) {
            int prev = s->slots[i].kind;
            if (kind == 1 || prev == 1) return 0;              /* 파일 중복 또는 파일↔폴더 충돌 */
            if (kind == 2 && prev == 2) return 0;              /* 같은 폴더 항목 중복 */
            if (kind == 2) s->slots[i].kind = 2;               /* 조상 폴더로 먼저 본 뒤 명시 폴더가 온 것은 정상 */
            return 1;
        }
    }
}
static int seen_add_entry(SeenSet *s, const wchar_t *rel, int is_dir) {
    size_t len = wcslen(rel);
    for (size_t i = 0; i < len; i++) {
        if (rel[i] == L'\\' && !seen_put(s, rel, i, 3)) return 0;
    }
    return seen_put(s, rel, len, is_dir ? 2 : 1);
}

/* ---- 다른 번역으로 고쳐진 diavo.exe 감지 ---- */
static const unsigned char *find_mem(const unsigned char *hay, size_t hlen, const unsigned char *needle, size_t nlen) {
    if (!nlen || hlen < nlen) return NULL;
    for (size_t i = 0; i + nlen <= hlen; i++) {
        if (hay[i] == needle[0] && !memcmp(hay + i, needle, nlen)) return hay + i;
    }
    return NULL;
}
static int find_ascii_ci(const unsigned char *hay, size_t hlen, const char *needle) {
    size_t nlen = strlen(needle);
    if (!nlen || hlen < nlen) return 0;
    for (size_t i = 0; i + nlen <= hlen; i++) {
        size_t k = 0;
        while (k < nlen && tolower(hay[i + k]) == tolower((unsigned char)needle[k])) k++;
        if (k == nlen) return 1;
    }
    return 0;
}

int starter_is_patched_exe(const unsigned char *exe, size_t size, int has_foreign_locale_sibling) {
    if (!exe || size < sizeof(IMAGE_DOS_HEADER) + sizeof(IMAGE_NT_HEADERS32)) return 0;
    const IMAGE_DOS_HEADER *dos = (const void *)exe;
    if (dos->e_magic != IMAGE_DOS_SIGNATURE || dos->e_lfanew < (LONG)sizeof *dos || (size_t)dos->e_lfanew + sizeof(IMAGE_NT_HEADERS32) > size) return 0;
    const IMAGE_NT_HEADERS32 *nt = (const void *)(exe + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE || nt->OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR32_MAGIC) return 0;

    if (find_ascii_ci(exe, size, "diavo_locale.dll")) return 1;

    /* CP932 "ディアボロの大冒険" */
    static const unsigned char title_sjis[] = {0x83,0x66,0x83,0x42,0x83,0x41,0x83,0x7B,0x83,0x8D,0x82,0xCC,0x91,0xE5,0x96,0x60,0x8C,0xAF};
    int has_title = find_mem(exe, size, title_sjis, sizeof title_sjis) != NULL;
    if (!has_title) return 0;
    if (has_foreign_locale_sibling) return 1;

    unsigned nsec = nt->FileHeader.NumberOfSections;
    size_t sec_off = (size_t)dos->e_lfanew + 24 + nt->FileHeader.SizeOfOptionalHeader;
    if (sec_off + (size_t)nsec * sizeof(IMAGE_SECTION_HEADER) > size) return 0;
    const IMAGE_SECTION_HEADER *secs = (const void *)(exe + sec_off);
    static const char *const patch_secs[] = {".kr", ".safe", ".en", ".zh", ".cn", ".trans", ".patch", ".loc"};
    for (unsigned i = 0; i < nsec; i++) {
        char nm[9] = {0}; memcpy(nm, secs[i].Name, 8);
        for (int k = 0; k < (int)(sizeof patch_secs / sizeof *patch_secs); k++)
            if (!_stricmp(nm, patch_secs[k])) return 1;
    }
    if (nsec > 6) return 1;
    return 0;
}

/* ---- 확장자 / 파일 필터 ---- */
static const wchar_t *leaf_of(const wchar_t *rel) {
    const wchar_t *sl = wcsrchr(rel, L'\\');
    return sl ? sl + 1 : rel;
}
static int depth_of(const wchar_t *rel) {
    int d = 0; for (const wchar_t *p = rel; *p; p++) if (*p == L'\\') d++;
    return d;
}
static int is_primary_exe_name(const wchar_t *leaf) { return !_wcsicmp(leaf, L"diavo.exe"); }
static int is_alt_exe_name(const wchar_t *leaf) { return !_wcsicmp(leaf, L"diavoH.exe") || !_wcsicmp(leaf, L"diavoL.exe"); }

static int is_save_filename(const wchar_t *rel) {
    if (wcschr(rel, L'\\')) return 0;
    size_t n = wcslen(rel);
    if (n < 6 || _wcsicmp(rel + n - 4, L".dat") != 0) return 0;
    if (!_wcsicmp(rel, L"00.dat")) return 1;
    return rel[0] == L'0' && (rel[1] == L'1' || rel[1] == L'2' || rel[1] == L'3');
}

static int is_allowed_game_asset(const wchar_t *rel) {
    if (!_wcsnicmp(rel, L"diavo_lang\\", 11) || !_wcsicmp(rel, L"diavo_lang")) return 0;
    if (!_wcsnicmp(rel, L"versions\\", 9) || !_wcsicmp(rel, L"versions")) return 0;
    if (!_wcsnicmp(rel, L"lc\\", 3) || !_wcsicmp(rel, L"lc")) return 0;
    const wchar_t *leaf = leaf_of(rel), *dot = wcsrchr(leaf, L'.');
    if (!_wcsnicmp(leaf, L"diavo_locale.", 13)) return 0;
    if (!dot) return 0;
    static const wchar_t *const ok_ext[] = {
        L".dat", L".mid", L".midi", L".wav", L".ogg", L".mp3", L".bmp", L".png", L".jpg", L".jpeg", L".txt", L".bin"
    };
    for (int i = 0; i < (int)(sizeof ok_ext / sizeof *ok_ext); i++)
        if (!_wcsicmp(dot, ok_ext[i])) return 1;
    return 0;
}

static void record_skipped(StarterSource *src, const wchar_t *rel) {
    if (src->skipped_count >= STARTER_MAX_SKIPPED) return;
    if (!src->skipped) src->skipped = calloc(STARTER_MAX_SKIPPED, sizeof *src->skipped);
    if (!src->skipped) return;
    wcsncpy(src->skipped[src->skipped_count], rel, 259);
    src->skipped[src->skipped_count][259] = 0;
    src->skipped_count++;
}

static int add_source_file(StarterSource *src, const wchar_t *rel, size_t size, int zip_idx, int is_exe) {
    SourceFile *next = realloc(src->files, (size_t)(src->file_count + 1) * sizeof *src->files);
    if (!next) return 0;
    src->files = next;
    SourceFile *f = &src->files[src->file_count++];
    wcsncpy(f->rel, rel, 259); f->rel[259] = 0;
    f->size = size; f->zip_index = zip_idx; f->is_exe = is_exe;
    src->total_bytes += size;
    return 1;
}

/* ---- 비-ZIP 압축 형식 감지 (7z, rar, lzh) ---- */
static int is_nonzip_archive(const wchar_t *path, const unsigned char *head, size_t n) {
    static const unsigned char sig_7z[6] = {0x37, 0x7A, 0xBC, 0xAF, 0x27, 0x1C};
    static const unsigned char sig_rar[7] = {0x52, 0x61, 0x72, 0x21, 0x1A, 0x07, 0x00};
    static const unsigned char sig_rar5[8] = {0x52, 0x61, 0x72, 0x21, 0x1A, 0x07, 0x01, 0x00};
    if (n >= 6 && !memcmp(head, sig_7z, 6)) return 1;
    if (n >= 7 && !memcmp(head, sig_rar, 7)) return 1;
    if (n >= 8 && !memcmp(head, sig_rar5, 8)) return 1;
    if (n >= 7 && head[2] == '-' && head[3] == 'l' && (head[4] == 'h' || head[4] == 'z') && head[6] == '-') return 1;
    if (n >= 4 && head[0] == 'P' && head[1] == 'K' && (head[2] == 3 || head[2] == 5)) return 0;
    const wchar_t *dot = wcsrchr(path, L'.');
    if (dot && (!_wcsicmp(dot, L".7z") || !_wcsicmp(dot, L".rar") || !_wcsicmp(dot, L".lzh") || !_wcsicmp(dot, L".lha"))) return 1;
    return 0;
}

static int decode_zip_name(const ZipItem *it, wchar_t out[260]) {
    if (it->name_len == 0 || it->name_len > 700) return 0;
    UINT cp = (it->flags & 0x800) ? CP_UTF8 : 932;
    int n = MultiByteToWideChar(cp, MB_ERR_INVALID_CHARS, it->name, (int)it->name_len, out, 259);
    if (n <= 0 && !(it->flags & 0x800))
        n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, it->name, (int)it->name_len, out, 259);
    if (n <= 0 || n >= 260) return 0;
    out[n] = 0;
    return 1;
}

typedef struct {
    wchar_t rel[260];
    size_t size;
    int zip_index;
    int is_dir;
} RawEntry;

/* 공통 항목 목록(zip 또는 폴더)에서 게임 루트를 찾고 검증·분류한다 */
static void prefix_of(const wchar_t *rel, wchar_t out[260]) {
    const wchar_t *leaf = leaf_of(rel);
    if (leaf > rel) { size_t n = (size_t)(leaf - rel); wmemcpy(out, rel, n); out[n] = 0; }
    else out[0] = 0;
}

static InputStatus classify_entries(StarterSource *src, const RawEntry *entries, int count, volatile LONG *cancel) {
    /* 1. diavo.exe (없으면 diavoH.exe / diavoL.exe) 찾기 (깊이 0, 1, 2).
       가장 얕은 폴더에 diavo.exe가 하나뿐이면 그 아래 versions\ 안의 실행 파일은 고를 때 무시한다 */
    int cand = -1, alt_mode = 0;
    wchar_t root_prefix[260] = L"";
    for (int pass = 0; pass < 2 && cand < 0; pass++) {
        int min_d = 99;
        for (int i = 0; i < count; i++) {
            if (entries[i].is_dir) continue;
            int d = depth_of(entries[i].rel);
            if (d > 2) continue;
            const wchar_t *leaf = leaf_of(entries[i].rel);
            if (pass == 0 ? is_primary_exe_name(leaf) : is_alt_exe_name(leaf)) {
                if (d < min_d) min_d = d;
            }
        }
        if (min_d > 2) continue;
        for (int i = 0; i < count; i++) {
            if (entries[i].is_dir || depth_of(entries[i].rel) != min_d) continue;
            const wchar_t *leaf = leaf_of(entries[i].rel);
            if (!(pass == 0 ? is_primary_exe_name(leaf) : is_alt_exe_name(leaf))) continue;
            wchar_t pref[260]; prefix_of(entries[i].rel, pref);
            if (cand < 0) { cand = i; alt_mode = pass; wcscpy(root_prefix, pref); }
            else if (_wcsicmp(root_prefix, pref) != 0) return INPUT_MULTIPLE_EXES;
        }
        wchar_t versions_pref[280];
        _snwprintf(versions_pref, 279, L"%lsversions\\", root_prefix); versions_pref[279] = 0;
        size_t vlen = wcslen(versions_pref);
        for (int i = 0; i < count; i++) {
            if (entries[i].is_dir) continue;
            int d = depth_of(entries[i].rel);
            if (d <= min_d || d > 2) continue;
            const wchar_t *leaf = leaf_of(entries[i].rel);
            if (!(pass == 0 ? is_primary_exe_name(leaf) : is_alt_exe_name(leaf))) continue;
            wchar_t pref[260]; prefix_of(entries[i].rel, pref);
            if (_wcsnicmp(pref, versions_pref, vlen) != 0) return INPUT_MULTIPLE_EXES;
        }
    }
    if (cand < 0) return INPUT_NO_EXE;

    size_t pref_len = wcslen(root_prefix);
    int has_data_dat = 0, has_foreign_locale = 0;
    for (int i = 0; i < count; i++) {
        if (entries[i].is_dir) continue;
        if (pref_len && _wcsnicmp(entries[i].rel, root_prefix, pref_len) != 0) continue;
        const wchar_t *sub = entries[i].rel + pref_len;
        if (!_wcsicmp(sub, L"data.dat")) has_data_dat = 1;
        if (!_wcsicmp(sub, L"diavo_locale.dll") || !_wcsicmp(sub, L"DioKR.otf") || !_wcsicmp(sub, L"Play-Korean.exe")) has_foreign_locale = 1;
    }

    /* 2. 후보 exe 내용 읽기 + MD5 확인 (모음집 래퍼 복원 포함) */
    if (cancelled(cancel)) return INPUT_CANCELLED;
    unsigned char *exe_bytes = NULL; size_t exe_size = 0;
    if (src->is_zip) {
        exe_bytes = zip_unpack_item(&src->zip_items[entries[cand].zip_index]);
        if (!exe_bytes) return INPUT_BAD_ARCHIVE;
        exe_size = src->zip_items[entries[cand].zip_index].size;
    } else {
        wchar_t full[STARTER_PATH_MAX];
        swprintf(full, STARTER_PATH_MAX, L"%ls\\%ls", src->input_path, entries[cand].rel);
        int tb = 0;
        exe_bytes = starter_read_file(full, 64u << 20, &exe_size, &tb, cancel);
        if (cancelled(cancel)) { free(exe_bytes); return INPUT_CANCELLED; }
        if (!exe_bytes) return tb ? INPUT_TOO_BIG : INPUT_NOT_FOUND;
    }
    int md5_ok = crypt_md5(exe_bytes, exe_size, src->md5);
    if (md5_ok && starter_is_sbr_md5(src->md5)) { free(exe_bytes); return INPUT_SBR_UNSUPPORTED; }
    const Build *b = md5_ok ? starter_find_build(src->md5) : NULL;
    size_t final_exe_size = exe_size;
    if (!b && md5_ok) {
        const ExeUnwrap *u = starter_find_unwrap(src->md5, exe_size);
        size_t restored_size = 0;
        if (u && starter_unwrap_apply(u, exe_bytes, exe_size, &restored_size)) {
            b = starter_find_build(u->orig_md5);
            if (b) {
                src->unwrap = u;
                memcpy(src->md5, u->orig_md5, 16);
                final_exe_size = restored_size;
            }
        }
    }
    if (!b) {
        int patched = starter_is_patched_exe(exe_bytes, exe_size, has_foreign_locale);
        free(exe_bytes);
        return patched ? INPUT_PATCHED_EXE : INPUT_UNKNOWN_EXE;
    }
    free(exe_bytes);

    src->build = b;
    for (int i = 0; i < 16; i++) sprintf(src->md5_hex + 2 * i, "%02x", src->md5[i]);
    src->md5_hex[32] = 0;
    wcsncpy(src->exe_name, leaf_of(entries[cand].rel), 63); src->exe_name[63] = 0;

    if ((b->translated || !strncmp(b->version, "0.16", 4)) && !has_data_dat) return INPUT_MISSING_DATA;

    if (!src->is_zip) {
        if (pref_len) swprintf(src->game_dir, STARTER_PATH_MAX, L"%ls\\%ls", src->input_path, root_prefix);
        else swprintf(src->game_dir, STARTER_PATH_MAX, L"%ls\\", src->input_path);
    }

    /* 3. 게임 파일만 고르고 나머지는 건너뛴 목록에 적는다 */
    for (int i = 0; i < count; i++) {
        if (entries[i].is_dir) continue;
        if (pref_len && _wcsnicmp(entries[i].rel, root_prefix, pref_len) != 0) {
            record_skipped(src, entries[i].rel);
            continue;
        }
        const wchar_t *sub = entries[i].rel + pref_len;
        if (i == cand) {
            if (!add_source_file(src, sub, final_exe_size, entries[i].zip_index, 1)) return INPUT_BAD_ARCHIVE;
            continue;
        }
        if (alt_mode && !wcschr(sub, L'\\') && is_alt_exe_name(sub)) {
            /* 0.15의 diavoH.exe + diavoL.exe 쌍: 둘 다 표에 있는 원본일 때만 함께 가져온다 */
            unsigned char *other = NULL; size_t osz = 0; unsigned char omd5[16];
            if (src->is_zip) { other = zip_unpack_item(&src->zip_items[entries[i].zip_index]); osz = entries[i].size; }
            else {
                wchar_t full[STARTER_PATH_MAX];
                swprintf(full, STARTER_PATH_MAX, L"%ls\\%ls", src->input_path, entries[i].rel);
                other = starter_read_file(full, 64u << 20, &osz, NULL, cancel);
            }
            int known = other && crypt_md5(other, osz, omd5) && starter_find_build(omd5) != NULL;
            free(other);
            if (known) {
                if (!add_source_file(src, sub, entries[i].size, entries[i].zip_index, 1)) return INPUT_BAD_ARCHIVE;
            } else {
                record_skipped(src, entries[i].rel);
            }
            continue;
        }
        if (is_allowed_game_asset(sub)) {
            if (is_save_filename(sub)) src->has_saves = 1;
            if (!add_source_file(src, sub, entries[i].size, entries[i].zip_index, 0)) return INPUT_BAD_ARCHIVE;
        } else {
            record_skipped(src, entries[i].rel);
        }
    }
    return INPUT_OK;
}

static InputStatus inspect_zip(StarterSource *src, const wchar_t *path, volatile LONG *cancel) {
    /* 앞 16바이트로 7z / rar / lzh를 먼저 가려낸다 */
    wchar_t lp[STARTER_PATH_MAX];
    if (!starter_long_path(path, lp)) return INPUT_NOT_FOUND;
    HANDLE f = CreateFileW(lp, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return INPUT_NOT_FOUND;
    unsigned char head[16] = {0}; DWORD got = 0;
    ReadFile(f, head, sizeof head, &got, NULL);
    CloseHandle(f);
    if (is_nonzip_archive(path, head, got)) return INPUT_NEED_UNPACK;

    int too_big = 0;
    src->is_zip = 1;
    src->zip_buf = starter_read_file(path, STARTER_MAX_ARCHIVE, &src->zip_size, &too_big, cancel);
    if (cancelled(cancel)) return INPUT_CANCELLED;
    if (!src->zip_buf) return too_big ? INPUT_TOO_BIG : INPUT_NOT_FOUND;

    src->zip_items = calloc(STARTER_MAX_ENTRIES, sizeof *src->zip_items);
    if (!src->zip_items) return INPUT_BAD_ARCHIVE;
    ZipStatus st = zip_scan(src->zip_buf, src->zip_size, src->zip_items, STARTER_MAX_ENTRIES, &src->zip_count, STARTER_MAX_TOTAL);
    if (st == ZIP_ENCRYPTED || st == ZIP_UNSUPPORTED) return INPUT_NEED_UNPACK;
    if (st == ZIP_TOO_BIG) return INPUT_TOO_BIG;
    if (st != ZIP_OK) return INPUT_BAD_ARCHIVE;

    RawEntry *raw = calloc((size_t)(src->zip_count + 1), sizeof *raw);
    SeenSet seen = {0};
    if (!raw || !seen_init(&seen, (size_t)src->zip_count)) { free(raw); seen_free(&seen); return INPUT_BAD_ARCHIVE; }
    for (int i = 0; i < src->zip_count; i++) {
        if (cancelled(cancel)) { free(raw); seen_free(&seen); return INPUT_CANCELLED; }
        wchar_t decoded[260], clean[260]; int is_dir = 0;
        if (!decode_zip_name(&src->zip_items[i], decoded) || !starter_clean_relpath(decoded, clean, &is_dir)) {
            free(raw); seen_free(&seen); return INPUT_HOSTILE;
        }
        if (is_dir && src->zip_items[i].size != 0) { free(raw); seen_free(&seen); return INPUT_HOSTILE; }
        if (!seen_add_entry(&seen, clean, is_dir)) { free(raw); seen_free(&seen); return INPUT_HOSTILE; }
        wcscpy(raw[i].rel, clean);
        raw[i].size = src->zip_items[i].size;
        raw[i].zip_index = i;
        raw[i].is_dir = is_dir;
    }
    seen_free(&seen);
    InputStatus res = classify_entries(src, raw, src->zip_count, cancel);
    free(raw);
    return res;
}

typedef struct {
    RawEntry *list;
    int count, cap;
    unsigned long long bytes;
    InputStatus err;
    StarterSource *src;
    volatile LONG *cancel;
} WalkCtx;

static void walk_dir(WalkCtx *w, const wchar_t *abs_dir, const wchar_t *rel_prefix, int depth) {
    if (w->err != INPUT_OK || depth > 8) return;
    if (cancelled(w->cancel)) { w->err = INPUT_CANCELLED; return; }
    wchar_t pat[STARTER_PATH_MAX];
    if (!starter_long_path(abs_dir, pat)) return;
    size_t n = wcslen(pat);
    if (n + 3 >= STARTER_PATH_MAX) return;
    if (pat[n - 1] != L'\\') wcscat(pat, L"\\");
    wcscat(pat, L"*");

    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(pat, &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        if (w->err != INPUT_OK) break;
        if (cancelled(w->cancel)) { w->err = INPUT_CANCELLED; break; }
        if (!wcscmp(fd.cFileName, L".") || !wcscmp(fd.cFileName, L"..")) continue;
        wchar_t rel[260];
        int wr = rel_prefix[0] ? _snwprintf(rel, 260, L"%ls\\%ls", rel_prefix, fd.cFileName) : _snwprintf(rel, 260, L"%ls", fd.cFileName);
        if (wr <= 0 || wr >= 260) { record_skipped(w->src, fd.cFileName); continue; }
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) {
            record_skipped(w->src, rel); /* 심볼릭 링크·정션은 따라가지 않는다 */
            continue;
        }
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            wchar_t child[STARTER_PATH_MAX];
            if (_snwprintf(child, STARTER_PATH_MAX, L"%ls\\%ls", abs_dir, fd.cFileName) > 0)
                walk_dir(w, child, rel, depth + 1);
            continue;
        }
        unsigned long long fsz = ((unsigned long long)fd.nFileSizeHigh << 32) | fd.nFileSizeLow;
        if (w->count >= STARTER_MAX_ENTRIES || fsz > STARTER_MAX_TOTAL || w->bytes + fsz > STARTER_MAX_TOTAL) {
            w->err = INPUT_TOO_BIG; break;
        }
        if (w->count == w->cap) {
            int ncap = w->cap ? w->cap * 2 : 256;
            RawEntry *more = realloc(w->list, (size_t)ncap * sizeof *more);
            if (!more) { w->err = INPUT_BAD_ARCHIVE; break; }
            w->list = more; w->cap = ncap;
        }
        wcscpy(w->list[w->count].rel, rel);
        w->list[w->count].size = (size_t)fsz;
        w->list[w->count].zip_index = -1;
        w->list[w->count].is_dir = 0;
        w->count++;
        w->bytes += fsz;
    } while (FindNextFileW(h, &fd));
    FindClose(h);
}

static InputStatus inspect_folder(StarterSource *src, const wchar_t *path, volatile LONG *cancel) {
    src->is_zip = 0;
    WalkCtx w = {.err = INPUT_OK, .src = src, .cancel = cancel};
    walk_dir(&w, path, L"", 0);
    InputStatus res = w.err == INPUT_OK ? classify_entries(src, w.list, w.count, cancel) : w.err;
    free(w.list);
    return res;
}

InputStatus starter_inspect(const wchar_t *path, StarterSource *out, volatile LONG *cancel) {
    memset(out, 0, sizeof *out);
    if (!path || !*path) return INPUT_NOT_FOUND;
    wchar_t full[STARTER_PATH_MAX], lp[STARTER_PATH_MAX];
    DWORD n = GetFullPathNameW(path, STARTER_PATH_MAX, full, NULL);
    if (!n || n >= STARTER_PATH_MAX) return INPUT_NOT_FOUND;
    while (n > 3 && (full[n - 1] == L'\\' || full[n - 1] == L'/')) full[--n] = 0;
    wcscpy(out->input_path, full);
    if (!starter_long_path(full, lp)) return INPUT_NOT_FOUND;
    DWORD attr = GetFileAttributesW(lp);
    if (attr == INVALID_FILE_ATTRIBUTES) return INPUT_NOT_FOUND;
    InputStatus st = (attr & FILE_ATTRIBUTE_DIRECTORY) ? inspect_folder(out, full, cancel) : inspect_zip(out, full, cancel);
    if (st != INPUT_OK) starter_source_close(out);
    return st;
}

void starter_source_close(StarterSource *src) {
    if (!src) return;
    free(src->zip_buf); free(src->zip_items); free(src->files); free(src->skipped);
    memset(src, 0, sizeof *src);
}
