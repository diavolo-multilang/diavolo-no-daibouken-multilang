/* 받은 것으로 바꾼다. 게임이 켜진 채로 하므로 파일을 덮어쓰지 않고 이름을 바꾸어 자리를 옮긴다.
   diavo_lang\update\<번호>\new에 새 파일을 모두 써 두고, added에 그때의 version.txt와 새로 놓는 것의 이름을 적은 다음 하나씩 제자리에 놓으며 옛 파일은 old에 남긴다.
   added가 있고 new에 파일이 남아 있으면 끝내지 못한 것이다: 옛 것으로 모두 되돌린다. version.txt는 마지막에 놓고 먼저 돌린다.
   다만 version.txt가 그때의 것이 아니면 누가 손으로 다른 판을 풀었으므로 되돌리지 않고 받아 둔 것만 버린다. */
#include "install.h"
#include "crypt.h"
#include "file.h"
#include "news.h"
#include "zip.h"
#include <windows.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ROOM 600                                              /* 경로를 담는 자리. 폴더의 경로는 400자까지 받는다 */
#define FILES 130                                             /* 새 파일 64개와 뺄 파일 64개가 넘지 않는다 */
#define LIST "diavo_lang/version.txt"
#define MOVE MOVEFILE_WRITE_THROUGH

typedef struct {
    char name[80];
    unsigned char *now, *was;                                 /* 새 내용(NULL이면 뺄 파일), 플레이어가 고친 파일이면 지금 내용 */
    size_t now_size, was_size;
    int had, copy;                                            /* 지금 파일이 있다, mine에 만든 사본의 번호 */
} Change;

static void join(wchar_t out[ROOM], const wchar_t *folder, const char *name) {
    swprintf(out, ROOM, L"%ls%hs", folder, name);
    for (wchar_t *p = out + wcslen(folder); *p; p++) if (*p == L'/') *p = L'\\';
}

int install_name_ok(const char *name) {
    static const char *const held[] = {"settings.ini", "log.txt", "versions.ini", "mine", "update", "saves"};    /* 플레이어의 것과 우리가 쓰는 폴더 */
    static const char *const device[] = {"con", "prn", "aux", "nul"};
    if (!strcmp(name, "winmm.dll")) return 1;
    if (strncmp(name, "diavo_lang/", 11)) return 0;
    const char *leaf = name + 11; size_t n = strlen(leaf), stem = strcspn(leaf, ".");
    if (!n || n > 68 || leaf[0] == '.' || leaf[n - 1] == '.') return 0;
    for (size_t i = 0; i < n; i++) if (!((leaf[i] | 32) >= 'a' && (leaf[i] | 32) <= 'z') && !(leaf[i] >= '0' && leaf[i] <= '9') && !strchr("_.-", leaf[i])) return 0;
    for (int i = 0; i < 6; i++) if (!_stricmp(leaf, held[i])) return 0;
    if (!_strnicmp(leaf, "my-", 3) && n > 4 && !_stricmp(leaf + n - 4, ".txt")) return 0;
    for (int i = 0; i < 4; i++) if (stem == 3 && !_strnicmp(leaf, device[i], 3)) return 0;                      /* 장치 이름은 확장자가 붙어도 장치다 */
    return !(stem == 4 && (!_strnicmp(leaf, "com", 3) || !_strnicmp(leaf, "lpt", 3)) && leaf[3] >= '0' && leaf[3] <= '9');
}

/* 0: 없다. 1: data에 읽었다. -1: 있는데 읽지 못한다(폴더이거나 누가 혼자 쓰고 있다) */
static int look(const wchar_t *path, unsigned char **data, size_t *size) {
    if ((*data = file_read(path, size))) return 1;
    if (GetFileAttributesW(path) != INVALID_FILE_ATTRIBUTES) return -1;
    DWORD why = GetLastError();
    return why == ERROR_FILE_NOT_FOUND || why == ERROR_PATH_NOT_FOUND ? 0 : -1;
}
/* 새 파일을 만들어 디스크까지 내려보낸다. 그 이름이 이미 있으면 -1, 쓰지 못하면 0이고 남기지 않는다 */
static int put(const wchar_t *path, const void *data, size_t size) {
    HANDLE f = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL); DWORD done = 0;
    if (f == INVALID_HANDLE_VALUE) return GetFileAttributesW(path) != INVALID_FILE_ATTRIBUTES ? -1 : 0;
    int ok = WriteFile(f, data, (DWORD)size, &done, NULL) && done == size && FlushFileBuffers(f);
    CloseHandle(f);
    if (!ok) DeleteFileW(path);
    return ok;
}
static void drop(const wchar_t *path) {                       /* 읽기 전용이어도 지운다. 쓰는 중이면 남는다 */
    if (DeleteFileW(path)) return;
    DWORD is = GetFileAttributesW(path);
    if (is != INVALID_FILE_ATTRIBUTES && is & FILE_ATTRIBUTE_READONLY && SetFileAttributesW(path, is & ~FILE_ATTRIBUTE_READONLY)) DeleteFileW(path);
}
/* place의 파일을 kept에 남기고 fresh를 그 자리에 놓는다. 하지 못하면 0이고 place는 그대로다. 보통은 두 번에 옮긴다.
   dll: winmm.dll은 비는 순간 정전이 나면 다시 올라올 코드가 없다. 하드 링크를 먼저 만들고 한 번에 갈아 끼워 비지 않게 한다
   (켜져 있는 DLL도 된다). 읽기 전용은 덮어 옮길 수 없어 먼저 푼다. 링크를 만든 뒤에는 두 번에 옮기지 않는다: 거절되면(백신이 잠깐 잡은 것)
   조금씩 기다려 다시 하고 그래도 안 되면 그만둔다. 하드 링크가 없는 디스크(FAT)만 두 번에 옮긴다. 잡혀 있는 글꼴은 덮을 수 없어 다른 파일은 늘 두 번에 */
static int swap(const wchar_t *place, const wchar_t *fresh, const wchar_t *kept, int dll) {
    if (dll) {
        DWORD is = GetFileAttributesW(place);
        int opened = is != INVALID_FILE_ATTRIBUTES && is & FILE_ATTRIBUTE_READONLY && SetFileAttributesW(place, is & ~FILE_ATTRIBUTE_READONLY);
        int tied = CreateHardLinkW(kept, place, NULL), taken = !tied && GetLastError() == ERROR_ALREADY_EXISTS, done = 0;
        for (int tries = 0; tied && !done && tries < 10; tries++) {
            if (tries) Sleep(20);
            done = MoveFileExW(fresh, place, MOVE | MOVEFILE_REPLACE_EXISTING) != 0;
        }
        if (done) return 1;
        if (tied) DeleteFileW(kept);
        if (opened) SetFileAttributesW(place, is);
        if (tied || taken) return 0;
    }
    if (!MoveFileExW(place, kept, MOVE)) return 0;
    if (MoveFileExW(fresh, place, MOVE)) return 1;
    MoveFileExW(kept, place, MOVE);
    return 0;
}

/* 지금의 version.txt를 added의 첫 줄에 적는 꼴로: 없으면 none, 있으면 SHA-256. 읽지 못하면 0 */
static int stamp(const wchar_t *home, char out[65]) {
    wchar_t path[ROOM]; unsigned char *data, sum[32]; size_t size;
    join(path, home, LIST);
    int have = look(path, &data, &size), ok = have >= 0;
    strcpy(out, "none");
    if (have == 1) {
        if ((ok = crypt_sha256(data, size, sum))) for (int i = 0; i < 32; i++) sprintf(out + 2 * i, "%02x", sum[i]);
        free(data);
    }
    return ok;
}

/* ---- 남은 것 치우기 ---- */
static int highest(const wchar_t *update, int below) {        /* below보다 작은 번호의 폴더 가운데 가장 큰 것. 없으면 0, 읽어 볼 수 없으면 -1 */
    wchar_t pattern[ROOM]; WIN32_FIND_DATAW f; int best = 0;
    swprintf(pattern, ROOM, L"%ls*", update);
    HANDLE h = FindFirstFileW(pattern, &f);
    if (h == INVALID_HANDLE_VALUE) return GetLastError() == ERROR_FILE_NOT_FOUND || GetLastError() == ERROR_PATH_NOT_FOUND ? 0 : -1;
    do {
        int n = 0, i = 0;
        while (i < 9 && f.cFileName[i] >= L'0' && f.cFileName[i] <= L'9') n = n * 10 + f.cFileName[i++] - L'0';
        if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY && !f.cFileName[i] && f.cFileName[0] != L'0' && n > best && n < below) best = n;
    } while (FindNextFileW(h, &f));
    FindClose(h);
    return best;
}
static int missing(const wchar_t *path) {                     /* 정말로 없다. 알 수 없으면 있는 것으로 본다 */
    if (GetFileAttributesW(path) != INVALID_FILE_ATTRIBUTES) return 0;
    DWORD why = GetLastError();
    return why == ERROR_FILE_NOT_FOUND || why == ERROR_PATH_NOT_FOUND;
}
/* folder(new나 old) 안에서 우리가 만드는 이름의 파일만 적는다. 다른 것은 건드리지 않는다. 읽어 볼 수 없으면 -1 */
static int ours_in(const wchar_t *folder, char out[FILES][80]) {
    int n = 0;
    for (int deep = 0; deep < 2; deep++) {
        wchar_t pattern[ROOM]; WIN32_FIND_DATAW f;
        swprintf(pattern, ROOM, L"%ls%ls*", folder, deep ? L"diavo_lang\\" : L"");
        HANDLE h = FindFirstFileW(pattern, &f);
        if (h == INVALID_HANDLE_VALUE) {
            DWORD why = GetLastError();
            if (why == ERROR_FILE_NOT_FOUND || why == ERROR_PATH_NOT_FOUND) continue;
            return -1;
        }
        do {
            char name[90] = "diavo_lang/"; int k = deep ? 11 : 0, i = 0;
            while (f.cFileName[i] && f.cFileName[i] < 128 && k < 89) name[k++] = (char)f.cFileName[i++];
            name[k] = 0;
            if (!(f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && !f.cFileName[i] && n < FILES && install_name_ok(name)) strcpy(out[n++], name);
        } while (FindNextFileW(h, &f));
        FindClose(h);
    }
    return n;
}
static void places(const wchar_t *home, const wchar_t *run, const char *name, wchar_t place[ROOM], wchar_t fresh[ROOM], wchar_t kept[ROOM]) {
    wchar_t folder[ROOM];
    join(place, home, name);
    swprintf(folder, ROOM, L"%lsnew\\", run); join(fresh, folder, name);
    swprintf(folder, ROOM, L"%lsold\\", run); join(kept, folder, name);
}
static int linked(const wchar_t *a, const wchar_t *b) {       /* 한 파일에 붙은 두 이름(하드 링크)인가 */
    const wchar_t *path[2] = {a, b}; BY_HANDLE_FILE_INFORMATION is[2]; int got = 0;
    for (int i = 0; i < 2; i++) {
        HANDLE f = CreateFileW(path[i], 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL);
        if (f == INVALID_HANDLE_VALUE) return 0;
        got += GetFileInformationByHandle(f, &is[i]) != 0;
        CloseHandle(f);
    }
    return got == 2 && is[0].dwVolumeSerialNumber == is[1].dwVolumeSerialNumber && is[0].nFileIndexHigh == is[1].nFileIndexHigh && is[0].nFileIndexLow == is[1].nFileIndexLow;
}
/* old에 있는 것 하나를 제자리에 돌려놓는다. 제자리에 있던 새 것은 new로 간다. winmm.dll은 이번에도 비지 않는다 */
static int put_back(const wchar_t *place, const wchar_t *fresh, const wchar_t *kept, int dll) {
    if (missing(place)) return MoveFileExW(kept, place, MOVE) != 0;
    if (linked(place, kept)) return 1;                        /* 갈아 끼우기 전에 끊겼다. 제자리의 것이 옛 것이다 */
    if (linked(place, fresh)) return MoveFileExW(kept, place, MOVE | MOVEFILE_REPLACE_EXISTING) != 0;   /* 되돌려 끼우다 끊겼다 */
    if (GetFileAttributesW(fresh) != INVALID_FILE_ATTRIBUTES) return 1;       /* 새 것은 아직 new에 있다: 제자리의 것은 누가 손으로 푼 같은 판의 것이다 */
    return swap(place, kept, fresh, dll);
}
/* 옛 것으로 되돌린다: 옛 파일은 제자리로, 새로 놓은 것(added)은 new로. version.txt를 먼저 돌려 옛 파일 위에 새 목록이 남지 않게 한다.
   모두 돌아갔거나 되돌릴 것이 없으면 1. 어디에서 끊겨도 다시 부르면 이어진다 */
static int restore(const wchar_t *home, const wchar_t *run) {
    wchar_t path[ROOM], place[ROOM], fresh[ROOM], kept[ROOM]; char names[FILES][80], *added[FILES], *text; size_t size; int m = 0, all = 1;
    swprintf(path, ROOM, L"%lsold\\", run);
    int n = ours_in(path, names);
    swprintf(path, ROOM, L"%lsadded", run);
    if (n < 0 || look(path, (unsigned char **)&text, &size) != 1) return 0;
    text[size] = 0;
    /* 첫 줄과 다른 version.txt가 놓여 있으면 손으로 푼 판이 통째로 있다. 그 위에 옛 것을 돌려놓으면 섞인다. 없는 것은 옮기다 끊긴 것이다 */
    if ((strspn(text, "0123456789abcdef") == 64 && text[64] == '\n') || !strncmp(text, "none\n", 5)) {
        char now[65]; int read = stamp(home, now);
        if (!read || (strcmp(now, "none") && strncmp(text, now, strlen(now)))) { free(text); return read; }
    }
    for (char *at = text, *end; m < FILES && (end = strchr(at, '\n')); at = end + 1) { *end = 0; if (install_name_ok(at)) added[m++] = at; }     /* 끝난 줄만 */
    for (int list = 1; list >= 0; list--) {
        for (int i = 0; i < n; i++) {
            if ((!strcmp(names[i], LIST)) != list) continue;
            places(home, run, names[i], place, fresh, kept);
            all &= put_back(place, fresh, kept, !strcmp(names[i], "winmm.dll"));
        }
        for (int i = 0; i < m; i++) {
            if ((!strcmp(added[i], LIST)) != list) continue;
            places(home, run, added[i], place, fresh, kept);
            if (!missing(place) && missing(fresh)) all &= MoveFileExW(place, fresh, MOVE) != 0;              /* new에 있으면 아직 놓지 않은 것이다 */
        }
    }
    free(text);
    return all;
}
/* 실행 하나를 치운다. 끝내지 못한 것은 먼저 되돌린다. 못 되돌리면 다음을 위해 모두 그대로 두고 0 */
static int tidy_run(const wchar_t *home, const wchar_t *run) {
    static const wchar_t *const inside[] = {L"new\\diavo_lang", L"new", L"old\\diavo_lang", L"old", L""};
    wchar_t fresh[ROOM], old[ROOM], added[ROOM], path[ROOM]; char names[FILES][80];
    swprintf(fresh, ROOM, L"%lsnew\\", run); swprintf(old, ROOM, L"%lsold\\", run); swprintf(added, ROOM, L"%lsadded", run);
    int n = ours_in(fresh, names);
    if (n < 0) return 0;
    if (n && !missing(added)) {                               /* added를 지우는 것이 되돌리기가 끝났다는 표시다 */
        if (!restore(home, run)) return 0;
        drop(added);
        if (!missing(added)) return 0;
        n = ours_in(fresh, names);                            /* 되돌리며 new로 간 것까지 */
    }
    for (int i = 0; i < n; i++) { join(path, fresh, names[i]); drop(path); }
    if (!ours_in(fresh, names)) {                             /* new에 남은 것(켜져 있는 DLL)이 있으면 old는 다음에 버린다 */
        n = ours_in(old, names);
        for (int i = 0; i < n; i++) { join(path, old, names[i]); drop(path); }
        drop(added);
    }
    for (int i = 0; i < 5; i++) { swprintf(path, ROOM, L"%ls%ls", run, inside[i]); RemoveDirectoryW(path); }
    return 1;
}
static int tidy_all(const wchar_t *home, const wchar_t *update) {    /* 새 것부터 되돌린다 */
    wchar_t run[ROOM]; int sound = 1, k = highest(update, INT_MAX);
    for (; k > 0; k = highest(update, k)) { swprintf(run, ROOM, L"%ls%d\\", update, k); sound &= tidy_run(home, run); }
    return sound && !k;
}
/* 드라이브 경로는 \\?\를 붙인다: 게임이 켜지는 자리면 그 아래에 받아 두는 자리가 260자를 넘어도 된다. 네트워크 경로는 그대로 */
static int reach(wchar_t out[ROOM], const wchar_t *path) {
    wchar_t full[ROOM]; DWORD n = GetFullPathNameW(path, ROOM, full, NULL);
    if (!n || n >= ROOM - 8) return 0;
    swprintf(out, ROOM, L"%ls%ls", full[1] == L':' ? L"\\\\?\\" : L"", full);
    return 1;
}
/* 바꾸거나 치우는 동안 잡는다. 그사이에 또 켠 게임이 끼어들지 못한다. 닫거나 프로세스가 죽으면 풀린다. 남이 잡고 있거나 지워지는 중이면
   5초까지 기다린다. make면 update 폴더를 만든다: 잡기 전에 치우는 쪽이 지울 수 있어 그때마다 다시 만든다 */
static HANDLE hold(const wchar_t *update, int make) {
    wchar_t path[ROOM]; swprintf(path, ROOM, L"%lslock", update);
    for (ULONGLONG from = GetTickCount64(); GetTickCount64() - from < 5000; Sleep(20)) {
        int made = make && (CreateDirectoryW(update, NULL) || GetLastError() == ERROR_ALREADY_EXISTS);
        HANDLE h = CreateFileW(path, GENERIC_WRITE, 0, NULL, OPEN_ALWAYS, FILE_FLAG_DELETE_ON_CLOSE, NULL);
        if (h != INVALID_HANDLE_VALUE) return h;
        DWORD why = GetLastError(), is;
        if (why == ERROR_ACCESS_DENIED) {                     /* 지워지는 중이거나 읽기 전용 찌꺼기 */
            if ((is = GetFileAttributesW(path)) != INVALID_FILE_ATTRIBUTES && is & FILE_ATTRIBUTE_READONLY) SetFileAttributesW(path, is & ~FILE_ATTRIBUTE_READONLY);
        } else if (why != ERROR_SHARING_VIOLATION && !(why == ERROR_PATH_NOT_FOUND && made)) break;
    }
    return INVALID_HANDLE_VALUE;
}
int install_clean(const wchar_t *home) {
    wchar_t root[ROOM], update[ROOM];
    if (wcslen(home) > 400 || !reach(root, home)) return 1;   /* 그런 자리에는 받아 두지도 않는다 */
    swprintf(update, ROOM, L"%lsdiavo_lang\\update\\", root);
    if (missing(update)) return 1;
    HANDLE lock = hold(update, 0);
    if (lock == INVALID_HANDLE_VALUE) return missing(update); /* 남이 다 치우고 지웠으면 성하다 */
    int sound = tidy_all(root, update);
    CloseHandle(lock); RemoveDirectoryW(update);
    return sound;
}

/* ---- 바꾸기 ---- */
static void release(Change *c, int n) { for (int i = 0; i < n; i++) { free(c[i].now); free(c[i].was); } }
static int named(const Change *c, int n, const char *name) { for (int i = 0; i < n; i++) if (!_stricmp(c[i].name, name)) return 1; return 0; }

/* 압축 파일을 메모리에 모두 풀고 살핀다. 항목 수. 받아들일 수 없으면 -1 */
static int open_package(const unsigned char *zip, size_t size, Change out[64]) {
    ZipEntry e[64]; Installed list; int n = zip_list(zip, size, e, 64), dll = 0, listed = 0;
    for (int i = 0; i < n; i++) {
        if (!install_name_ok(e[i].name)) return -1;
        for (int k = 0; k < i; k++) if (!_stricmp(e[i].name, e[k].name)) return -1;
        strcpy(out[i].name, e[i].name); out[i].now_size = e[i].size;
        if (!(out[i].now = zip_unpack(&e[i]))) return -1;
        if (!strcmp(e[i].name, "winmm.dll")) dll = 1;
        if (!strcmp(e[i].name, LIST)) listed = installed_parse((const char *)out[i].now, e[i].size, &list);     /* 못 읽는 목록을 깔면 버전을 모르게 된다 */
    }
    return n > 0 && dll && listed ? n : -1;
}
static int as_listed(const Installed *old, const char *name, const void *data, size_t size) {    /* 깔았을 때 그대로인가 */
    unsigned char sum[32];
    if (!crypt_sha256(data, size, sum)) return 0;
    for (int i = 0; i < old->count; i++) if (!_stricmp(old->files[i].name, name) && !memcmp(old->files[i].sha256, sum, 32)) return 1;
    return 0;
}
/* 디스크와 견주어 바꿔야 하는 것만 out에 넣는다. always면 같아도 넣는다. 있는 파일을 읽지 못하면 0 */
static int compare(const wchar_t *home, Change *file, const Installed *old, Change *out, int *count, int always) {
    wchar_t path[ROOM]; unsigned char *was; size_t size;
    join(path, home, file->name);
    int have = look(path, &was, &size);
    if (have < 0) return 0;
    if (!always && have && size == file->now_size && !memcmp(was, file->now, size)) { free(was); return 1; }      /* 같으면 손대지 않는다 */
    Change *c = &out[(*count)++];
    *c = *file; file->now = NULL; c->had = have;
    if (have && strcmp(c->name, "winmm.dll") && strcmp(c->name, LIST) && !as_listed(old, c->name, was, size)) { c->was = was; c->was_size = size; }
    else free(was);
    return 1;
}
/* 새 판에서 빠졌고 고치지 않은 파일을 뺀다. 고친 것은 그 자리에 둔다 */
static void gone(const wchar_t *home, const Installed *old, const Change *files, int n, Change *out, int *count) {
    for (int i = 0; i < old->count; i++) {
        const char *name = old->files[i].name; wchar_t path[ROOM]; unsigned char *was; size_t size;
        if (!install_name_ok(name) || !_stricmp(name, LIST) || named(files, n, name) || named(out, *count, name)) continue;
        join(path, home, name);
        if (look(path, &was, &size) != 1) continue;
        if (as_listed(old, name, was, size)) { Change *c = &out[(*count)++]; strcpy(c->name, name); c->had = 1; }
        free(was);
    }
}

static void copy_path(wchar_t out[ROOM], const wchar_t *home, const char *name, const wchar_t *version, int number) {
    const char *leaf = name + 11, *dot = strrchr(leaf, '.'); int stem = dot ? (int)(dot - leaf) : (int)strlen(leaf); wchar_t more[16] = L"";
    if (number > 1) swprintf(more, 16, L" %d", number);
    swprintf(out, ROOM, L"%lsdiavo_lang\\mine\\%.*hs (%ls)%ls%hs", home, stem, leaf, version, more, leaf + stem);
}
/* 고친 파일을 mine에 남긴다. 만든 수. 하나라도 못 남기면 -1 */
static int keep(const wchar_t *home, Change *c, int n, const wchar_t *version) {
    wchar_t path[ROOM]; int made = 0;
    for (int i = 0; i < n; i++) {
        if (!c[i].was) continue;
        for (int number = 1, done = -1; done < 0 && number < 100; number++) {
            copy_path(path, home, c[i].name, version, number);
            if ((done = put(path, c[i].was, c[i].was_size)) == 1) c[i].copy = number;
        }
        if (!c[i].copy) return -1;
        made++;
    }
    return made;
}
/* 실패한 뒤에는 원본이 제자리에 그대로 있는 것만 사본을 지운다. 되돌리지 못한 것의 사본은 남는다 */
static void forget(const wchar_t *home, const Change *c, int n, const wchar_t *version) {
    wchar_t path[ROOM]; unsigned char *is; size_t size;
    for (int i = 0; i < n; i++) {
        if (!c[i].copy) continue;
        join(path, home, c[i].name);
        if (look(path, &is, &size) != 1) continue;
        int back = size == c[i].was_size && !memcmp(is, c[i].was, size);
        free(is);
        if (back) { copy_path(path, home, c[i].name, version, c[i].copy); drop(path); }
    }
}

static int apply(const Change *c, const wchar_t *place, const wchar_t *fresh, const wchar_t *kept) {
    if (!c->now) return MoveFileExW(place, kept, MOVE);
    return c->had ? swap(place, fresh, kept, !strcmp(c->name, "winmm.dll")) : MoveFileExW(fresh, place, MOVE);
}
/* 새 파일을 모두 쓰고 하나씩 바꾼다. 다 바꿨으면 1. 하나라도 못 하면 new에 남은 것이 있어 치울 때 옛 것으로 되돌아간다 */
static int replace(const wchar_t *home, const wchar_t *update, const Change *c, int n) {
    static const wchar_t *const inside[] = {L"", L"new", L"new\\diavo_lang", L"old", L"old\\diavo_lang"};
    wchar_t run[ROOM], place[ROOM], fresh[ROOM], kept[ROOM]; char added[FILES * 80]; int last = highest(update, INT_MAX), ok = last >= 0, length = 0;
    swprintf(run, ROOM, L"%ls%d\\", update, last + 1);
    for (int i = 0; ok && i < 5; i++) { swprintf(place, ROOM, L"%ls%ls", run, inside[i]); ok = CreateDirectoryW(place, NULL); }
    ok = ok && stamp(home, added);                            /* added의 첫 줄: 시작할 때의 version.txt */
    if (ok) length = (int)strlen(strcat(added, "\n"));
    for (int i = 0; ok && i < n; i++) {
        if (!c[i].now) continue;
        places(home, run, c[i].name, place, fresh, kept); ok = put(fresh, c[i].now, c[i].now_size) == 1;
        if (!c[i].had) length += sprintf(added + length, "%s\n", c[i].name);
    }
    swprintf(place, ROOM, L"%lsadded", run);
    ok = ok && put(place, added, length) == 1;                /* 바꾸기 전에 써 둔다 */
    for (int i = 0; ok && i < n; i++) { places(home, run, c[i].name, place, fresh, kept); ok = apply(&c[i], place, fresh, kept); }
    tidy_run(home, run);
    return ok;
}

static InstallStatus change(const wchar_t *home, const wchar_t *update, Change *files, int n, int *mine) {
    Installed old; Change c[FILES] = {0}; int count = 0, ok = 1, last = 0, edited = 0, made = 0, copies = 0;
    wchar_t path[ROOM]; size_t size;
    join(path, home, LIST);
    char *text = file_read(path, &size);
    if (!text || !installed_parse(text, size, &old)) memset(&old, 0, sizeof old);      /* 목록이 없거나 깨졌으면 다른 것은 모두 고친 것이다 */
    free(text);
    for (int i = 0; ok && i < n; i++) if (!strcmp(files[i].name, LIST)) last = i; else ok = compare(home, &files[i], &old, c, &count, 0);
    if (ok) gone(home, &old, files, n, c, &count);
    /* version.txt는 마지막에. 다른 것을 바꾸면 같아도 갈아 끼운다: 다 바꿀 때까지 new에 남아 있어야 한다 */
    ok = ok && compare(home, &files[last], &old, c, &count, count > 0);

    const wchar_t *version = old.version[0] ? old.version : L"old";
    for (int i = 0; i < count; i++) edited |= c[i].was != NULL;
    swprintf(path, ROOM, L"%lsdiavo_lang\\mine", home);
    if (ok && edited) { made = CreateDirectoryW(path, NULL); copies = keep(home, c, count, version); ok = copies >= 0; }
    if (ok && count) ok = replace(home, update, c, count);
    if (!ok) { forget(home, c, count, version); if (made) RemoveDirectoryW(path); }
    release(c, count);
    if (!ok) return INSTALL_CANNOT_WRITE;
    *mine = copies;
    return INSTALL_OK;
}

InstallStatus install_zip(const wchar_t *home, const unsigned char *zip, size_t size, int *mine) {
    Change files[64] = {0}; wchar_t root[ROOM], lang[ROOM], update[ROOM]; InstallStatus status = INSTALL_CANNOT_WRITE;
    *mine = 0;
    int n = open_package(zip, size, files);
    if (n < 0) status = INSTALL_BAD;                          /* 여기까지는 디스크에 손대지 않았다 */
    else if (wcslen(home) <= 400 && reach(root, home)) {
        swprintf(lang, ROOM, L"%lsdiavo_lang", root); swprintf(update, ROOM, L"%ls\\update\\", lang);
        int made = CreateDirectoryW(lang, NULL);
        HANDLE lock = hold(update, 1);
        if (lock != INVALID_HANDLE_VALUE) {
            /* 지난번에 끊긴 것부터 되돌린다. 다 되돌리지 못했으면 그 위에 깔지 않는다 */
            if (tidy_all(root, update)) status = change(root, update, files, n, mine);
            CloseHandle(lock);
        }
        RemoveDirectoryW(update);                             /* 비었을 때만 지워진다 */
        if (made) RemoveDirectoryW(lang);
    }
    release(files, 64);
    return status;
}

/* ---- 로더 하나 옮겨 놓기 ---- */
static int ours(const unsigned char *data, size_t size) {     /* version.rc의 ProductName이 UTF-16으로 들어 있으면 우리 로더다 */
    static const wchar_t mark[] = L"Diavolo multi-language loader";
    for (size_t i = 0, n = sizeof mark - sizeof *mark; data && i + n <= size; i++) if (!memcmp(data + i, mark, n)) return 1;
    return 0;
}
static void drop_ours(const wchar_t *path) { size_t size = 0; unsigned char *data = file_read(path, &size); if (ours(data, size)) drop(path); free(data); }

int install_dll(const wchar_t *from, const wchar_t *folder) {
    wchar_t source[ROOM], root[ROOM], place[ROOM], old[ROOM], fresh[ROOM]; unsigned char *now, *was = NULL; size_t now_size = 0, was_size = 0; int ok = 0; char temp[48];
    if (wcslen(folder) > 400 || !reach(root, folder) || !reach(source, from) || !(now = file_read(source, &now_size))) return 0;
    snprintf(temp, sizeof temp, "diavolo-winmm-%lu-%lu.new", GetCurrentProcessId(), GetCurrentThreadId());   /* 함께 켠 것끼리 서로의 것을 지우지 않게 */
    join(place, root, "winmm.dll"); join(old, root, "winmm.old"); join(fresh, root, temp);
    for (int tries = 0; !ok && tries < 10; tries++, free(was), was = NULL) {
        if (tries) Sleep(20);                                 /* 함께 켠 것이 읽거나 바꾸는 중일 수 있다 */
        drop_ours(old);                                       /* 지난번에는 쓰는 중이라 못 지운 것 */
        int have = look(place, &was, &was_size);
        if (have == 1 && was_size == now_size && !memcmp(was, now, now_size)) ok = 1;
        else if (have == 1 && !ours(was, was_size)) tries = 10;                       /* 남의 것 */
        else if (have >= 0) {
            drop(fresh);
            if (put(fresh, now, now_size) == 1) {
                /* 아무도 쓰지 않으면 한 번에 바뀐다. 켜져 있으면 옛 것을 winmm.old로 남기고 바꾼다 */
                ok = MoveFileExW(fresh, place, have ? MOVE | MOVEFILE_REPLACE_EXISTING : MOVE) || (have && swap(place, fresh, old, 1));
                if (ok) drop_ours(old); else drop(fresh);
            }
        }
    }
    free(now);
    return ok;
}
void install_forget_old(const wchar_t *folder) {
    wchar_t root[ROOM], old[ROOM];
    if (wcslen(folder) <= 400 && reach(root, folder)) { join(old, root, "winmm.old"); drop_ours(old); }
}
