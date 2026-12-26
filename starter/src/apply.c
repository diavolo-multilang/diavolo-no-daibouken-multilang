#include "apply.h"
#include "crypt.h"
#include "install.h"
#include "zip.h"
#include <objbase.h>
#include <shobjidl.h>
#include <shlguid.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

static int is_cancelled(StarterProgress *p) { return p && InterlockedCompareExchange(&p->cancel, 0, 0) != 0; }
static void set_phase(StarterProgress *p, ApplyPhase ph) { if (p) InterlockedExchange(&p->phase, ph); }
static void add_done(StarterProgress *p, LONG64 n) { if (p && n > 0) InterlockedExchangeAdd64(&p->done_bytes, n); }

static void wipe_tree(const wchar_t *dir) {
    wchar_t lp[STARTER_PATH_MAX], pat[STARTER_PATH_MAX], child[STARTER_PATH_MAX];
    WIN32_FIND_DATAW fd;
    if (!starter_long_path(dir, lp)) return;
    swprintf(pat, STARTER_PATH_MAX, L"%ls\\*", lp);
    HANDLE h = FindFirstFileW(pat, &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if (!wcscmp(fd.cFileName, L".") || !wcscmp(fd.cFileName, L"..")) continue;
            swprintf(child, STARTER_PATH_MAX, L"%ls\\%ls", lp, fd.cFileName);
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
                if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) wipe_tree(child);
                RemoveDirectoryW(child);
            } else {
                SetFileAttributesW(child, FILE_ATTRIBUTE_NORMAL);
                DeleteFileW(child);
            }
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    RemoveDirectoryW(lp);
}

/* dir의 조상 폴더들을 만들며, 새로 만든 폴더 목록을 created[]에 기록해 실패 시 빈 폴더만 치운다 */
typedef struct { wchar_t dirs[16][STARTER_PATH_MAX]; int count; } CreatedDirs;
static int ensure_dir_chain(const wchar_t *dir, CreatedDirs *cd) {
    wchar_t lp[STARTER_PATH_MAX];
    if (!starter_long_path(dir, lp)) return 0;
    DWORD a = GetFileAttributesW(lp);
    if (a != INVALID_FILE_ATTRIBUTES) return (a & FILE_ATTRIBUTE_DIRECTORY) != 0;
    wchar_t parent[STARTER_PATH_MAX]; wcscpy(parent, dir);
    wchar_t *sl = wcsrchr(parent, L'\\');
    if (sl && !(sl == parent + 2 && parent[1] == L':')) {
        *sl = 0;
        if (!ensure_dir_chain(parent, cd)) return 0;
    }
    if (!CreateDirectoryW(lp, NULL)) return GetLastError() == ERROR_ALREADY_EXISTS;
    if (cd && cd->count < 16) wcscpy(cd->dirs[cd->count++], lp);
    return 1;
}
static void undo_created_dirs(const CreatedDirs *cd) {
    for (int i = cd->count - 1; i >= 0; i--) RemoveDirectoryW(cd->dirs[i]); /* 비어 있을 때만 지워진다 */
}

static int make_temp_sibling(const wchar_t *parent_dir, wchar_t out[STARTER_PATH_MAX]) {
    static LONG seq;
    DWORD pid = GetCurrentProcessId(), tick = GetTickCount();
    for (int tries = 0; tries < 50; tries++) {
        LONG s = InterlockedIncrement(&seq);
        swprintf(out, STARTER_PATH_MAX, L"%ls\\.diavolo-tmp-%lu-%lu-%ld", parent_dir, pid, tick, s);
        wchar_t lp[STARTER_PATH_MAX];
        if (!starter_long_path(out, lp)) return 0;
        if (CreateDirectoryW(lp, NULL)) return 1;
        if (GetLastError() != ERROR_ALREADY_EXISTS) return 0;
    }
    return 0;
}

static int write_buffer_flushed(const wchar_t *dst, const unsigned char *data, size_t size, StarterProgress *prog) {
    wchar_t lp[STARTER_PATH_MAX];
    if (!starter_long_path(dst, lp)) return 0;
    HANDLE f = CreateFileW(lp, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE) return 0;
    size_t at = 0; int ok = 1;
    while (ok && at < size) {
        if (is_cancelled(prog)) { ok = 0; break; }
        DWORD chunk = (size - at) > (256u << 10) ? (256u << 10) : (DWORD)(size - at), wrote = 0;
        ok = WriteFile(f, data + at, chunk, &wrote, NULL) && wrote == chunk;
        at += wrote;
        add_done(prog, wrote);
    }
    if (ok) ok = FlushFileBuffers(f) != 0;
    CloseHandle(f);
    if (!ok) DeleteFileW(lp);
    return ok;
}

static int copy_file_flushed(const wchar_t *src, const wchar_t *dst, StarterProgress *prog) {
    wchar_t slp[STARTER_PATH_MAX], dlp[STARTER_PATH_MAX];
    if (!starter_long_path(src, slp) || !starter_long_path(dst, dlp)) return 0;
    HANDLE in = CreateFileW(slp, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, NULL);
    if (in == INVALID_HANDLE_VALUE) return 0;
    HANDLE out = CreateFileW(dlp, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
    if (out == INVALID_HANDLE_VALUE) { CloseHandle(in); return 0; }
    unsigned char *buf = malloc(256u << 10);
    int ok = buf != NULL;
    DWORD got = 0, wrote = 0;
    while (ok) {
        if (is_cancelled(prog)) { ok = 0; break; }
        if (!ReadFile(in, buf, 256u << 10, &got, NULL)) { ok = 0; break; }
        if (!got) break;
        ok = WriteFile(out, buf, got, &wrote, NULL) && wrote == got;
        add_done(prog, wrote);
    }
    if (ok) ok = FlushFileBuffers(out) != 0;
    free(buf); CloseHandle(in); CloseHandle(out);
    if (!ok) DeleteFileW(dlp);
    return ok;
}

static int extract_game_to(const StarterSource *src, const wchar_t *tmp_dir, StarterProgress *prog) {
    set_phase(prog, PHASE_UNPACK);
    for (int i = 0; i < src->file_count; i++) {
        if (is_cancelled(prog)) return 0;
        const SourceFile *f = &src->files[i];
        wchar_t dst[STARTER_PATH_MAX];
        swprintf(dst, STARTER_PATH_MAX, L"%ls\\%ls", tmp_dir, f->rel);
        /* 하위 폴더(data\ 등) 생성 */
        wchar_t parent[STARTER_PATH_MAX]; wcscpy(parent, dst);
        wchar_t *sl = wcsrchr(parent, L'\\');
        if (sl) { *sl = 0; if (!ensure_dir_chain(parent, NULL)) return 0; }

        if (f->is_exe && src->unwrap) {
            unsigned char *raw = NULL; size_t rsz = 0, out_sz = 0; int ok = 0;
            if (src->is_zip) {
                const ZipItem *it = &src->zip_items[f->zip_index];
                raw = malloc(it->size + 1);
                if (raw && zip_extract(it, raw)) rsz = it->size; else { free(raw); raw = NULL; }
            } else {
                wchar_t from[STARTER_PATH_MAX];
                swprintf(from, STARTER_PATH_MAX, L"%ls%ls", src->game_dir, f->rel);
                raw = starter_read_file(from, 64u << 20, &rsz, NULL, prog ? &prog->cancel : NULL);
            }
            if (raw && starter_unwrap_apply(src->unwrap, raw, rsz, &out_sz))
                ok = write_buffer_flushed(dst, raw, out_sz, prog);
            free(raw);
            if (!ok) return 0;
        } else if (src->is_zip) {
            const ZipItem *it = &src->zip_items[f->zip_index];
            unsigned char *raw = malloc(it->size + 1);
            if (!raw) return 0;
            int ok = zip_extract(it, raw);
            if (ok) ok = write_buffer_flushed(dst, raw, it->size, prog);
            free(raw);
            if (!ok) return 0;
        } else {
            wchar_t from[STARTER_PATH_MAX];
            swprintf(from, STARTER_PATH_MAX, L"%ls%ls", src->game_dir, f->rel);
            if (!copy_file_flushed(from, dst, prog)) return 0;
        }
    }
    return 1;
}

static int verify_staged(const StarterSource *src, const wchar_t *tmp_dir, StarterProgress *prog) {
    set_phase(prog, PHASE_VERIFY);
    for (int i = 0; i < src->file_count; i++) {
        if (is_cancelled(prog)) return 0;
        const SourceFile *f = &src->files[i];
        wchar_t p[STARTER_PATH_MAX], lp[STARTER_PATH_MAX];
        swprintf(p, STARTER_PATH_MAX, L"%ls\\%ls", tmp_dir, f->rel);
        if (!starter_long_path(p, lp)) return 0;
        WIN32_FILE_ATTRIBUTE_DATA d;
        if (!GetFileAttributesExW(lp, GetFileExInfoStandard, &d) || (d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) return 0;
        unsigned long long sz = ((unsigned long long)d.nFileSizeHigh << 32) | d.nFileSizeLow;
        if (sz != f->size) return 0;
    }
    wchar_t exe[STARTER_PATH_MAX]; size_t sz = 0; unsigned char md5[16];
    swprintf(exe, STARTER_PATH_MAX, L"%ls\\%ls", tmp_dir, src->exe_name);
    unsigned char *data = starter_read_file(exe, 64u << 20, &sz, NULL, prog ? &prog->cancel : NULL);
    int ok = data && crypt_md5(data, sz, md5) && !memcmp(md5, src->md5, 16);
    free(data);
    return ok;
}

/* diavo_lang\starter.log 작성: PC 경로·사용자 이름 없이 버전, MD5, 동작, 건너뛴 상대 이름만 기록 */
static void write_starter_log(const wchar_t *lang_dir, const StarterSource *src, const StarterPlan *plan) {
    wchar_t path[STARTER_PATH_MAX], lp[STARTER_PATH_MAX];
    swprintf(path, STARTER_PATH_MAX, L"%ls\\starter.log", lang_dir);
    if (!starter_long_path(path, lp)) return;
    HANDLE f = CreateFileW(lp, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_DELETE, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE) return;

    char line[1024]; DWORD wrote;
    const char *mode = plan->status == PLAN_NEW_MAIN ? "main" : plan->status == PLAN_ADD_VERSION ? "versions" : "update";
    int n = snprintf(line, sizeof line, "starter: version=%s translated=%d md5=%s mode=%s files=%d skipped=%d\r\n",
                     src->build->version, src->build->translated, src->md5_hex, mode, src->file_count, src->skipped_count);
    if (n > 0) WriteFile(f, line, (DWORD)n, &wrote, NULL);
    for (int i = 0; i < src->skipped_count; i++) {
        char u8[600];
        int ulen = WideCharToMultiByte(CP_UTF8, 0, src->skipped[i], -1, u8, sizeof u8, NULL, NULL);
        if (ulen > 1) {
            n = snprintf(line, sizeof line, "  skipped: %s\r\n", u8);
            if (n > 0) WriteFile(f, line, (DWORD)n, &wrote, NULL);
        }
    }
    FlushFileBuffers(f);
    CloseHandle(f);
}

static int move_dir_atomic(const wchar_t *tmp, const wchar_t *dst) {
    wchar_t tlp[STARTER_PATH_MAX], dlp[STARTER_PATH_MAX];
    if (!starter_long_path(tmp, tlp) || !starter_long_path(dst, dlp)) return 0;
    for (int tries = 0; tries < 5; tries++) {
        if (tries) Sleep(30);
        if (MoveFileExW(tlp, dlp, MOVEFILE_WRITE_THROUGH)) return 1;
        DWORD err = GetLastError();
        if (err != ERROR_ACCESS_DENIED && err != ERROR_SHARING_VIOLATION) break;
    }
    return 0;
}

ApplyStatus starter_apply(const StarterEnv *env, const StarterSource *src, const StarterPlan *plan,
                          const unsigned char *pkg, size_t pkg_size, StarterProgress *prog, ApplyResult *out) {
    memset(out, 0, sizeof *out);
    wcscpy(out->main_exe, plan->main_exe);
    wcscpy(out->launch_exe, plan->launch_exe);
    out->skipped_count = src->skipped_count;

    if (plan->status == PLAN_NEWER_INSTALLED) { out->status = APPLY_NEWER_KEPT; return APPLY_NEWER_KEPT; }
    if (plan->status == PLAN_RUNNING) { out->status = APPLY_RUNNING; return APPLY_RUNNING; }
    if (plan->status == PLAN_NO_SPACE) { out->status = APPLY_NO_SPACE; return APPLY_NO_SPACE; }
    if (plan->status == PLAN_FOREIGN_DLL) { out->status = APPLY_FOREIGN_DLL; return APPLY_FOREIGN_DLL; }
    if (plan->status == PLAN_BAD_PACKAGE) { out->status = APPLY_BAD_PACKAGE; return APPLY_BAD_PACKAGE; }
    if (plan->status != PLAN_NEW_MAIN && plan->status != PLAN_ADD_VERSION && plan->status != PLAN_UPDATE_TRANS) {
        out->status = APPLY_FAILED; return APPLY_FAILED;
    }

    int (*run_chk)(const wchar_t *) = env->is_running ? env->is_running : starter_running_in;
    if (run_chk(plan->main_dir)) { out->status = APPLY_RUNNING; return APPLY_RUNNING; }
    if (is_cancelled(prog)) { out->status = APPLY_CANCELLED; return APPLY_CANCELLED; }

    if (prog) {
        InterlockedExchange64(&prog->done_bytes, 0);
        InterlockedExchange64(&prog->total_bytes, (LONG64)(src->total_bytes ? src->total_bytes : 1));
    }

    /* ---- Case 1: 같은 버전 — 게임·세이브 건드리지 않고 번역만 ---- */
    if (plan->status == PLAN_UPDATE_TRANS) {
        set_phase(prog, PHASE_TRANSLATE);
        wchar_t main_slash[STARTER_PATH_MAX];
        swprintf(main_slash, STARTER_PATH_MAX, L"%ls\\", plan->main_dir);
        if (!plan->skip_translation) {
            InstallStatus is = install_zip(main_slash, pkg, pkg_size, &out->mine_count);
            if (is == INSTALL_BAD) { out->status = APPLY_BAD_PACKAGE; return APPLY_BAD_PACKAGE; }
            if (is != INSTALL_OK) { out->status = APPLY_FAILED; return APPLY_FAILED; }
        }
        if (_wcsicmp(plan->install_dir, plan->main_dir) != 0) {
            wchar_t from_dll[STARTER_PATH_MAX], sub_slash[STARTER_PATH_MAX];
            swprintf(from_dll, STARTER_PATH_MAX, L"%ls\\winmm.dll", plan->main_dir);
            swprintf(sub_slash, STARTER_PATH_MAX, L"%ls\\", plan->install_dir);
            if (!install_dll(from_dll, sub_slash)) { out->status = APPLY_FAILED; return APPLY_FAILED; }
        }
        wchar_t lang_dir[STARTER_PATH_MAX];
        swprintf(lang_dir, STARTER_PATH_MAX, L"%ls\\diavo_lang", plan->main_dir);
        write_starter_log(lang_dir, src, plan);
        if (prog) InterlockedExchange64(&prog->done_bytes, InterlockedCompareExchange64(&prog->total_bytes, 0, 0));
        out->status = APPLY_OK;
        return APPLY_OK;
    }

    /* ---- Case 2 & 3: 새 주 폴더 또는 versions\<버전> — 옆 임시 폴더에서 준비 → 검증 → 이름 바꾸기 ---- */
    CreatedDirs created = {0};
    wchar_t parent[STARTER_PATH_MAX], tmp_dir[STARTER_PATH_MAX] = L"";
    if (plan->status == PLAN_NEW_MAIN) {
        wcscpy(parent, plan->main_dir);
        wchar_t *sl = wcsrchr(parent, L'\\');
        if (!sl) { out->status = APPLY_FAILED; return APPLY_FAILED; }
        if (sl == parent + 2 && parent[1] == L':') parent[3] = 0; else *sl = 0;
    } else {
        swprintf(parent, STARTER_PATH_MAX, L"%ls\\versions", plan->main_dir);
    }

    if (!ensure_dir_chain(parent, &created) || !make_temp_sibling(parent, tmp_dir)) {
        undo_created_dirs(&created);
        out->status = APPLY_FAILED; return APPLY_FAILED;
    }

    ApplyStatus fail = APPLY_FAILED;
    if (!extract_game_to(src, tmp_dir, prog) || !verify_staged(src, tmp_dir, prog)) {
        fail = is_cancelled(prog) ? APPLY_CANCELLED : APPLY_FAILED;
        goto rollback;
    }

    set_phase(prog, PHASE_TRANSLATE);
    if (plan->status == PLAN_NEW_MAIN) {
        wchar_t tmp_slash[STARTER_PATH_MAX];
        swprintf(tmp_slash, STARTER_PATH_MAX, L"%ls\\", tmp_dir);
        InstallStatus is = install_zip(tmp_slash, pkg, pkg_size, &out->mine_count);
        if (is != INSTALL_OK) { fail = is == INSTALL_BAD ? APPLY_BAD_PACKAGE : APPLY_FAILED; goto rollback; }
        wchar_t lang_dir[STARTER_PATH_MAX];
        swprintf(lang_dir, STARTER_PATH_MAX, L"%ls\\diavo_lang", tmp_dir);
        write_starter_log(lang_dir, src, plan);
    } else {
        wchar_t main_slash[STARTER_PATH_MAX], from_dll[STARTER_PATH_MAX], tmp_slash[STARTER_PATH_MAX];
        swprintf(main_slash, STARTER_PATH_MAX, L"%ls\\", plan->main_dir);
        swprintf(from_dll, STARTER_PATH_MAX, L"%ls\\winmm.dll", plan->main_dir);
        swprintf(tmp_slash, STARTER_PATH_MAX, L"%ls\\", tmp_dir);
        if (is_cancelled(prog)) { fail = APPLY_CANCELLED; goto rollback; }
        if (!plan->skip_translation) {
            InstallStatus is = install_zip(main_slash, pkg, pkg_size, &out->mine_count);
            if (is != INSTALL_OK) { fail = is == INSTALL_BAD ? APPLY_BAD_PACKAGE : APPLY_FAILED; goto rollback; }
        }
        if (!install_dll(from_dll, tmp_slash)) { fail = APPLY_FAILED; goto rollback; }
    }

    if (is_cancelled(prog)) { fail = APPLY_CANCELLED; goto rollback; }
    set_phase(prog, PHASE_COMMIT);

    int removed_empty = 0;
    wchar_t dst_lp[STARTER_PATH_MAX];
    if (plan->status == PLAN_NEW_MAIN && plan->target_was_empty_dir) {
        if (!starter_long_path(plan->install_dir, dst_lp) || !RemoveDirectoryW(dst_lp)) { fail = APPLY_FAILED; goto rollback; }
        removed_empty = 1;
    }
    if (!move_dir_atomic(tmp_dir, plan->install_dir)) {
        if (removed_empty) CreateDirectoryW(dst_lp, NULL);
        fail = APPLY_FAILED; goto rollback;
    }
    if (plan->status == PLAN_ADD_VERSION) {
        wchar_t lang_dir[STARTER_PATH_MAX];
        swprintf(lang_dir, STARTER_PATH_MAX, L"%ls\\diavo_lang", plan->main_dir);
        write_starter_log(lang_dir, src, plan);
    }
    out->status = APPLY_OK;
    return APPLY_OK;

rollback:
    if (tmp_dir[0]) wipe_tree(tmp_dir);
    undo_created_dirs(&created);
    out->status = fail;
    return fail;
}

int starter_launch_game(const wchar_t *exe_path) {
    if (!exe_path || !*exe_path) return 0;
    wchar_t lp[STARTER_PATH_MAX];
    if (!starter_long_path(exe_path, lp)) return 0;
    DWORD a = GetFileAttributesW(lp);
    if (a == INVALID_FILE_ATTRIBUTES || (a & FILE_ATTRIBUTE_DIRECTORY)) return 0;
    wchar_t dir[STARTER_PATH_MAX], cmd[STARTER_PATH_MAX + 4];
    wcsncpy(dir, exe_path, STARTER_PATH_MAX - 1); dir[STARTER_PATH_MAX - 1] = 0;
    wchar_t *sl = wcsrchr(dir, L'\\');
    if (sl) *sl = 0;
    _snwprintf(cmd, STARTER_PATH_MAX + 3, L"\"%ls\"", exe_path); cmd[STARTER_PATH_MAX + 3] = 0;
    STARTUPINFOW si = {.cb = sizeof si}; PROCESS_INFORMATION pi = {0};
    if (!CreateProcessW(exe_path, cmd, NULL, NULL, FALSE, 0, NULL, sl ? dir : NULL, &si, &pi)) return 0;
    AllowSetForegroundWindow(pi.dwProcessId);
    CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
    return 1;
}

/* 비교용 경로: 짧은 이름(ABCDEF~1 꼴)도 긴 이름으로 편다 */
static int comparable_path(const wchar_t *path, wchar_t out[STARTER_PATH_MAX]) {
    wchar_t full[STARTER_PATH_MAX];
    DWORD n = GetFullPathNameW(path, STARTER_PATH_MAX, full, NULL);
    if (!n || n >= STARTER_PATH_MAX) return 0;
    n = GetLongPathNameW(full, out, STARTER_PATH_MAX);
    if (!n || n >= STARTER_PATH_MAX) wcscpy(out, full); /* 없는 파일이면 그대로 비교한다 */
    return 1;
}

static int shortcut_points_to(const wchar_t *lnk_path, const wchar_t *want_exe) {
    IShellLinkW *sl = NULL; IPersistFile *pf = NULL; int same = 0;
    if (SUCCEEDED(CoCreateInstance(&CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER, &IID_IShellLinkW, (void **)&sl)) && sl) {
        if (SUCCEEDED(sl->lpVtbl->QueryInterface(sl, &IID_IPersistFile, (void **)&pf)) && pf) {
            if (SUCCEEDED(pf->lpVtbl->Load(pf, lnk_path, STGM_READ))) {
                wchar_t got[MAX_PATH] = {0}, got_full[STARTER_PATH_MAX], want_full[STARTER_PATH_MAX];
                if (SUCCEEDED(sl->lpVtbl->GetPath(sl, got, MAX_PATH, NULL, SLGP_RAWPATH)) && got[0]
                    && comparable_path(got, got_full) && comparable_path(want_exe, want_full)) {
                    same = !_wcsicmp(got_full, want_full);
                }
            }
            pf->lpVtbl->Release(pf);
        }
        sl->lpVtbl->Release(sl);
    }
    return same;
}

ShortcutStatus starter_make_shortcut(const wchar_t *main_exe, const wchar_t *desktop_dir, StarterLang lang) {
    if (!main_exe || !*main_exe || !desktop_dir || !*desktop_dir) return SHORTCUT_FAILED;
    wchar_t desk[STARTER_PATH_MAX], lnk[STARTER_PATH_MAX], work_dir[STARTER_PATH_MAX], lp[STARTER_PATH_MAX];
    wcsncpy(desk, desktop_dir, STARTER_PATH_MAX - 1); desk[STARTER_PATH_MAX - 1] = 0;
    size_t dn = wcslen(desk);
    while (dn > 3 && (desk[dn - 1] == L'\\' || desk[dn - 1] == L'/')) desk[--dn] = 0;
    swprintf(lnk, STARTER_PATH_MAX, L"%ls\\%ls.lnk", desk, starter_text(lang, STR_SHORTCUT_NAME));
    if (!starter_long_path(lnk, lp)) return SHORTCUT_FAILED;
    DWORD attr = GetFileAttributesW(lp);
    if (attr != INVALID_FILE_ATTRIBUTES) {
        if ((attr & FILE_ATTRIBUTE_DIRECTORY) || !shortcut_points_to(lnk, main_exe)) return SHORTCUT_FOREIGN_EXISTS;
    }

    wcsncpy(work_dir, main_exe, STARTER_PATH_MAX - 1); work_dir[STARTER_PATH_MAX - 1] = 0;
    wchar_t *sl = wcsrchr(work_dir, L'\\');
    if (sl) *sl = 0;

    IShellLinkW *shell = NULL; IPersistFile *pf = NULL;
    ShortcutStatus st = SHORTCUT_FAILED;
    if (SUCCEEDED(CoCreateInstance(&CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER, &IID_IShellLinkW, (void **)&shell)) && shell) {
        if (SUCCEEDED(shell->lpVtbl->SetPath(shell, main_exe))
            && SUCCEEDED(shell->lpVtbl->SetWorkingDirectory(shell, work_dir))
            && SUCCEEDED(shell->lpVtbl->SetIconLocation(shell, main_exe, 0))
            && SUCCEEDED(shell->lpVtbl->SetDescription(shell, starter_text(lang, STR_SHORTCUT_NAME)))
            && SUCCEEDED(shell->lpVtbl->QueryInterface(shell, &IID_IPersistFile, (void **)&pf)) && pf) {
            if (SUCCEEDED(pf->lpVtbl->Save(pf, lnk, TRUE))) st = SHORTCUT_OK;
            pf->lpVtbl->Release(pf);
        }
        shell->lpVtbl->Release(shell);
    }
    return st;
}
