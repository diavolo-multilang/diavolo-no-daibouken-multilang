/* 받은 것으로 바꾼다. 게임이 켜진 채로 하므로 파일을 덮어쓰지 않고 이름을 바꾸어 자리를 옮긴다.
   diavo_lang\update\<번호>\new에 새 파일을 모두 써 두고 하나씩 제자리에 놓으며, 옛 파일은 old에 남긴다.
   new에 파일이 남아 있으면 끝내지 못한 것이다. version.txt를 마지막에 놓으므로 끝내지 못하면 옛 버전으로 남는다. */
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
   (켜져 있는 DLL도 된다). 잡혀 있는 글꼴은 이렇게 덮을 수 없어 다른 파일에는 쓰지 않는다. FAT와 읽기 전용은 두 번에 옮긴다 */
static int swap(const wchar_t *place, const wchar_t *fresh, const wchar_t *kept, int dll) {
    if (dll && !(GetFileAttributesW(place) & FILE_ATTRIBUTE_READONLY) && CreateHardLinkW(kept, place, NULL)) {
        if (MoveFileExW(fresh, place, MOVE | MOVEFILE_REPLACE_EXISTING)) return 1;
        DeleteFileW(kept);
    }
    if (!MoveFileExW(place, kept, MOVE)) return 0;
    if (MoveFileExW(fresh, place, MOVE)) return 1;
    MoveFileExW(kept, place, MOVE);
    return 0;
}

/* ---- 남은 것 치우기 ---- */
static int highest(const wchar_t *update, int below) {        /* below보다 작은 번호의 폴더 가운데 가장 큰 것. 없으면 0 */
    wchar_t pattern[ROOM]; WIN32_FIND_DATAW f; int best = 0;
    swprintf(pattern, ROOM, L"%ls*", update);
    HANDLE h = FindFirstFileW(pattern, &f);
    if (h == INVALID_HANDLE_VALUE) return 0;
    do {
        int n = 0, i = 0;
        while (i < 9 && f.cFileName[i] >= L'0' && f.cFileName[i] <= L'9') n = n * 10 + f.cFileName[i++] - L'0';
        if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY && !f.cFileName[i] && f.cFileName[0] != L'0' && n > best && n < below) best = n;
    } while (FindNextFileW(h, &f));
    FindClose(h);
    return best;
}
/* folder(new나 old) 안에서 우리가 만드는 이름의 파일만 적는다. 다른 것은 건드리지 않는다 */
static int ours_in(const wchar_t *folder, char out[FILES][80]) {
    int n = 0;
    for (int deep = 0; deep < 2; deep++) {
        wchar_t pattern[ROOM]; WIN32_FIND_DATAW f;
        swprintf(pattern, ROOM, L"%ls%ls*", folder, deep ? L"diavo_lang\\" : L"");
        HANDLE h = FindFirstFileW(pattern, &f);
        if (h == INVALID_HANDLE_VALUE) continue;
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
/* 실행 하나를 치운다. new에 남은 것이 있으면 끝내지 못한 것이므로 빈 자리에 옛 파일을 돌려놓는다. 못 돌려놓으면 다음을 위해 남긴다 */
static void tidy_run(const wchar_t *home, const wchar_t *run) {
    static const wchar_t *const inside[] = {L"new\\diavo_lang", L"new", L"old\\diavo_lang", L"old", L""};
    wchar_t fresh[ROOM], old[ROOM], from[ROOM], to[ROOM]; char names[FILES][80]; int stuck = 0;
    swprintf(fresh, ROOM, L"%lsnew\\", run); swprintf(old, ROOM, L"%lsold\\", run);
    int cut = ours_in(fresh, names), n = ours_in(old, names);
    for (int i = 0; i < n; i++) {
        join(from, old, names[i]); join(to, home, names[i]);
        if (cut && GetFileAttributesW(to) == INVALID_FILE_ATTRIBUTES) stuck |= !MoveFileExW(from, to, MOVE);
        else drop(from);
    }
    n = stuck ? 0 : ours_in(fresh, names);                    /* new를 비우면 끝낸 것으로 보이므로 옛 파일을 다 돌려놓은 뒤에 */
    for (int i = 0; i < n; i++) { join(from, fresh, names[i]); drop(from); }
    for (int i = 0; i < 5; i++) { swprintf(from, ROOM, L"%ls%ls", run, inside[i]); RemoveDirectoryW(from); }
}
static void tidy_all(const wchar_t *home, const wchar_t *update) {    /* 새 것부터: 여러 번 끊겼으면 마지막에 있던 것이 돌아온다 */
    wchar_t run[ROOM];
    for (int k = highest(update, INT_MAX); k; k = highest(update, k)) { swprintf(run, ROOM, L"%ls%d\\", update, k); tidy_run(home, run); }
}
/* 바꾸거나 치우는 동안 잡는다. 그사이에 또 켠 게임이 끼어들지 못한다. 닫거나 프로세스가 죽으면 풀린다 */
static HANDLE hold(const wchar_t *update) {
    wchar_t path[ROOM]; swprintf(path, ROOM, L"%lslock", update);
    return CreateFileW(path, GENERIC_WRITE, 0, NULL, OPEN_ALWAYS, FILE_FLAG_DELETE_ON_CLOSE, NULL);
}
void install_clean(const wchar_t *home) {
    wchar_t update[ROOM];
    if (wcslen(home) > 400) return;
    swprintf(update, ROOM, L"%lsdiavo_lang\\update\\", home);
    if (GetFileAttributesW(update) == INVALID_FILE_ATTRIBUTES) return;
    HANDLE lock = hold(update);
    if (lock == INVALID_HANDLE_VALUE) return;
    tidy_all(home, update);
    CloseHandle(lock); RemoveDirectoryW(update);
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
/* 디스크와 견주어 바꿔야 하는 것만 out에 넣는다. 있는 파일을 읽지 못하면 0 */
static int compare(const wchar_t *home, Change *file, const Installed *old, Change *out, int *count) {
    wchar_t path[ROOM]; unsigned char *was; size_t size;
    join(path, home, file->name);
    int have = look(path, &was, &size);
    if (have < 0) return 0;
    if (have && size == file->now_size && !memcmp(was, file->now, size)) { free(was); return 1; }      /* 같으면 손대지 않는다 */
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

static void places(const wchar_t *home, const wchar_t *run, const char *name, wchar_t place[ROOM], wchar_t fresh[ROOM], wchar_t kept[ROOM]) {
    wchar_t folder[ROOM];
    join(place, home, name);
    swprintf(folder, ROOM, L"%lsnew\\", run); join(fresh, folder, name);
    swprintf(folder, ROOM, L"%lsold\\", run); join(kept, folder, name);
}
static int apply(const Change *c, const wchar_t *place, const wchar_t *fresh, const wchar_t *kept) {
    if (!c->now) return MoveFileExW(place, kept, MOVE);
    return c->had ? swap(place, fresh, kept, !strcmp(c->name, "winmm.dll")) : MoveFileExW(fresh, place, MOVE);
}
/* 새 것은 new로 돌아가 끝내지 못한 표시가 된다. 갈아 끼운 것은 거꾸로 갈아 끼워, 되돌리는 중에 정전이 나도 비지 않는다 */
static void undo(const Change *c, const wchar_t *place, const wchar_t *fresh, const wchar_t *kept) {
    if (!c->now) MoveFileExW(kept, place, MOVE);
    else if (c->had) swap(place, kept, fresh, !strcmp(c->name, "winmm.dll"));
    else MoveFileExW(place, fresh, MOVE);
}
/* 새 파일을 모두 쓰고 하나씩 바꾼다. 하나라도 못 하면 거꾸로 되돌린다. 다 바꿨으면 1 */
static int replace(const wchar_t *home, const wchar_t *update, const Change *c, int n) {
    static const wchar_t *const inside[] = {L"", L"new", L"new\\diavo_lang", L"old", L"old\\diavo_lang"};
    wchar_t run[ROOM], place[ROOM], fresh[ROOM], kept[ROOM]; int ok = 1, done = 0;
    swprintf(run, ROOM, L"%ls%d\\", update, highest(update, INT_MAX) + 1);
    for (int i = 0; ok && i < 5; i++) { swprintf(place, ROOM, L"%ls%ls", run, inside[i]); ok = CreateDirectoryW(place, NULL); }
    for (int i = 0; ok && i < n; i++) if (c[i].now) { places(home, run, c[i].name, place, fresh, kept); ok = put(fresh, c[i].now, c[i].now_size) == 1; }
    while (ok && done < n) {
        places(home, run, c[done].name, place, fresh, kept);
        if ((ok = apply(&c[done], place, fresh, kept))) done++;
    }
    while (!ok && done--) { places(home, run, c[done].name, place, fresh, kept); undo(&c[done], place, fresh, kept); }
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
    for (int i = 0; ok && i < n; i++) if (!strcmp(files[i].name, LIST)) last = i; else ok = compare(home, &files[i], &old, c, &count);
    if (ok) gone(home, &old, files, n, c, &count);
    ok = ok && compare(home, &files[last], &old, c, &count);  /* version.txt는 마지막에 */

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
    Change files[64] = {0}; wchar_t lang[ROOM], update[ROOM]; InstallStatus status = INSTALL_CANNOT_WRITE;
    *mine = 0;
    int n = open_package(zip, size, files);
    if (n < 0) status = INSTALL_BAD;                          /* 여기까지는 디스크에 손대지 않았다 */
    else if (wcslen(home) <= 400) {
        swprintf(lang, ROOM, L"%lsdiavo_lang", home); swprintf(update, ROOM, L"%ls\\update\\", lang);
        int made = CreateDirectoryW(lang, NULL);
        CreateDirectoryW(update, NULL);
        HANDLE lock = hold(update);
        if (lock != INVALID_HANDLE_VALUE) {
            tidy_all(home, update);                           /* 지난번에 끊긴 것부터 바로잡는다 */
            status = change(home, update, files, n, mine);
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
    wchar_t place[ROOM], old[ROOM], fresh[ROOM]; unsigned char *now, *was = NULL; size_t now_size = 0, was_size = 0; int ok = 0;
    if (wcslen(folder) > 400 || !(now = file_read(from, &now_size))) return 0;
    join(place, folder, "winmm.dll"); join(old, folder, "winmm.old"); join(fresh, folder, "diavolo-winmm.new");
    drop_ours(old);                                           /* 지난번에는 쓰는 중이라 못 지운 것 */
    int have = look(place, &was, &was_size);
    if (have == 1 && was_size == now_size && !memcmp(was, now, now_size)) ok = 1;
    else if (!have || (have == 1 && ours(was, was_size))) {
        drop(fresh);
        if (put(fresh, now, now_size) == 1) {
            /* 아무도 쓰지 않으면 한 번에 바뀐다. 켜져 있으면 옛 것을 winmm.old로 남기고 바꾼다 */
            ok = MoveFileExW(fresh, place, have ? MOVE | MOVEFILE_REPLACE_EXISTING : MOVE) || (have && swap(place, fresh, old, 1));
            if (ok) drop_ours(old); else drop(fresh);
        }
    }
    free(was); free(now);
    return ok;
}
