/* 원본 게임 압축 파일(.zip)과 풀어 둔 폴더를 읽기 전용으로 살피고, 버전 표(docs/versions.tsv)로 확인한다 */
#ifndef STARTER_ARCHIVE_H
#define STARTER_ARCHIVE_H
#include <windows.h>
#include <stddef.h>
#include "shelf.h"
#include "zip.h"

enum {
    STARTER_PATH_MAX = 2048,
    STARTER_MAX_ENTRIES = 4096,
    STARTER_MAX_TOTAL = 256u << 20,      /* 256 MB 총 풀림 크기 한도 */
    STARTER_MAX_ARCHIVE = 256u << 20,    /* 256 MB 압축 파일 크기 한도 */
    STARTER_MAX_SKIPPED = 256
};

typedef enum {
    INPUT_OK,
    INPUT_NOT_FOUND,
    INPUT_NEED_UNPACK,       /* 암호 zip, 7z, rar, lzh, 미지원 압축 방식 */
    INPUT_BAD_ARCHIVE,       /* 깨졌거나 zip이 아님 */
    INPUT_HOSTILE,           /* .., 절대 경로, 드라이브, 장치 이름, ADS, 중복 이름 등 */
    INPUT_TOO_BIG,           /* 항목 수 또는 전체 크기 한도 초과 */
    INPUT_NO_EXE,            /* diavo.exe를 찾지 못함 */
    INPUT_MULTIPLE_EXES,     /* 여러 폴더에 diavo.exe가 있음 */
    INPUT_MISSING_DATA,      /* 0.16에 data.dat가 없음 */
    INPUT_PATCHED_EXE,       /* 다른 번역으로 고쳐진 diavo.exe */
    INPUT_SBR_UNSUPPORTED,   /* 모음집의 SBR 판 (미지원) */
    INPUT_UNKNOWN_EXE,       /* 버전 표에 없는 알 수 없거나 바뀐 diavo.exe */
    INPUT_CANCELLED
} InputStatus;

typedef struct {
    wchar_t rel[260];        /* 게임 폴더 안의 상대 경로 ('\' 구분) */
    size_t size;
    int zip_index;           /* zip이면 zip_items[] 인덱스, 폴더면 -1 */
    int is_exe;
} SourceFile;

typedef struct { unsigned short offset; unsigned char value; } BytePatch;
typedef struct {
    unsigned char wrapped_md5[16];
    size_t wrapped_size;
    unsigned char orig_md5[16];
    size_t orig_size;
    const BytePatch *patches;
    int patch_count;
} ExeUnwrap;

typedef struct {
    int is_zip;
    wchar_t input_path[STARTER_PATH_MAX];
    wchar_t game_dir[STARTER_PATH_MAX];   /* 폴더 입력일 때 diavo.exe가 든 폴더 (끝에 \) */
    unsigned char *zip_buf;
    size_t zip_size;
    ZipItem *zip_items;
    int zip_count;

    const Build *build;
    const ExeUnwrap *unwrap;              /* 모음집 래퍼 복원 대상이면 non-NULL */
    unsigned char md5[16];
    char md5_hex[33];
    wchar_t exe_name[64];

    SourceFile *files;
    int file_count;
    int has_saves;                        /* 드롭한 폴더·zip 안에 세이브 파일(00, 01~03*.dat)이 있는지 */
    unsigned long long total_bytes;

    wchar_t (*skipped)[260];
    int skipped_count;
} StarterSource;

int starter_long_path(const wchar_t *path, wchar_t out[STARTER_PATH_MAX]);
int starter_clean_relpath(const wchar_t *raw, wchar_t out[260], int *is_dir);
int starter_is_patched_exe(const unsigned char *exe, size_t size, int has_foreign_locale_sibling);
InputStatus starter_inspect(const wchar_t *path, StarterSource *out, volatile LONG *cancel);
void starter_source_close(StarterSource *src);
const Build *starter_find_build(const unsigned char md5[16]);
int starter_build_count(void);
void starter_set_extra_builds(const Build *extra, int count); /* 단위 시험 전용 */
const ExeUnwrap *starter_find_unwrap(const unsigned char md5[16], size_t size);
int starter_unwrap_apply(const ExeUnwrap *u, unsigned char *buf, size_t size, size_t *out_size);
int starter_is_sbr_md5(const unsigned char md5[16]);
void starter_set_extra_unwraps(const ExeUnwrap *extra, int count); /* 단위 시험 전용 */
unsigned char *starter_read_file(const wchar_t *path, size_t max_size, size_t *out_size, int *too_big, volatile LONG *cancel);
#endif
