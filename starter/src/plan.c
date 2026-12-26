#include "plan.h"
#include "crypt.h"
#include "news.h"
#include "zip.h"
#include <shlobj.h>
#include <tlhelp32.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

static void strip_slash(wchar_t *p) {
    size_t n = wcslen(p);
    while (n > 3 && (p[n - 1] == L'\\' || p[n - 1] == L'/')) p[--n] = 0;
}

void starter_env_default(StarterEnv *env) {
    memset(env, 0, sizeof *env);
    wchar_t override[STARTER_PATH_MAX], profile[STARTER_PATH_MAX], lang_env[16];
    if (GetEnvironmentVariableW(L"DIAVO_STARTER_DIR", override, STARTER_PATH_MAX) && override[0]) {
        wcsncpy(env->primary_default, override, STARTER_PATH_MAX - 1);
        wcsncpy(env->fallback_default, override, STARTER_PATH_MAX - 1);
    } else {
        wcscpy(env->primary_default, L"C:\\Games\\Diavolo");
        if (GetEnvironmentVariableW(L"USERPROFILE", profile, STARTER_PATH_MAX) && profile[0]) {
            strip_slash(profile);
            _snwprintf(env->fallback_default, STARTER_PATH_MAX - 1, L"%ls\\Games\\Diavolo", profile);
        } else {
            wcscpy(env->fallback_default, L"C:\\Games\\Diavolo");
        }
    }
    if (GetEnvironmentVariableW(L"DIAVO_STARTER_DESKTOP", override, STARTER_PATH_MAX) && override[0]) {
        wcsncpy(env->desktop_dir, override, STARTER_PATH_MAX - 1);
    } else {
        PWSTR desk = NULL;
        if (SUCCEEDED(SHGetKnownFolderPath(&FOLDERID_Desktop, 0, NULL, &desk)) && desk) {
            wcsncpy(env->desktop_dir, desk, STARTER_PATH_MAX - 1);
            CoTaskMemFree(desk);
        }
    }
    lang_env[0] = 0;
    GetEnvironmentVariableW(L"DIAVO_STARTER_LANG", lang_env, 16);
    env->lang = starter_lang_from_code(lang_env, GetUserDefaultUILanguage());
}

/* 가장 가까운 기존 조상 폴더를 찾는다 */
static int nearest_ancestor(const wchar_t *path, wchar_t out[STARTER_PATH_MAX]) {
    wchar_t cur[STARTER_PATH_MAX], lp[STARTER_PATH_MAX];
    DWORD n = GetFullPathNameW(path, STARTER_PATH_MAX, cur, NULL);
    if (!n || n >= STARTER_PATH_MAX) return 0;
    for (;;) {
        if (starter_long_path(cur, lp)) {
            DWORD a = GetFileAttributesW(lp);
            if (a != INVALID_FILE_ATTRIBUTES) {
                if (!(a & FILE_ATTRIBUTE_DIRECTORY)) return 0;
                wcscpy(out, cur);
                return 1;
            }
        }
        wchar_t *sl = wcsrchr(cur, L'\\');
        if (!sl) return 0;
        if (sl == cur + 2 && cur[1] == L':') {
            cur[3] = 0;
            if (starter_long_path(cur, lp) && (GetFileAttributesW(lp) & FILE_ATTRIBUTE_DIRECTORY)) { wcscpy(out, cur); return 1; }
            return 0;
        }
        *sl = 0;
    }
}

/* 디스크에 아무 파일도 만들지 않고 쓰기/폴더 생성 권한을 확인한다 */
static int os_can_use_dir(const wchar_t *path) {
    wchar_t anc[STARTER_PATH_MAX], root[8] = L"";
    if (!nearest_ancestor(path, anc)) return 0;
    if (anc[1] == L':') {
        swprintf(root, 8, L"%lc:\\", anc[0]);
        UINT dt = GetDriveTypeW(root);
        if (dt == DRIVE_UNKNOWN || dt == DRIVE_NO_ROOT_DIR || dt == DRIVE_CDROM) return 0;
        DWORD flags = 0;
        if (GetVolumeInformationW(root, NULL, 0, NULL, NULL, &flags, NULL, 0) && (flags & FILE_READ_ONLY_VOLUME)) return 0;
    }
    DWORD need = 0;
    SECURITY_INFORMATION si = OWNER_SECURITY_INFORMATION | GROUP_SECURITY_INFORMATION | DACL_SECURITY_INFORMATION;
    if (!GetFileSecurityW(anc, si, NULL, 0, &need)) {
        DWORD err = GetLastError();
        if (err == ERROR_NOT_SUPPORTED || err == ERROR_INVALID_FUNCTION) return 1; /* FAT/exFAT */
        if (err != ERROR_INSUFFICIENT_BUFFER) return 0;
    }
    PSECURITY_DESCRIPTOR sd = malloc(need);
    if (!sd) return 0;
    int ok = 0;
    if (GetFileSecurityW(anc, si, sd, need, &need)) {
        HANDLE tok = NULL, imp = NULL;
        if (OpenProcessToken(GetCurrentProcess(), TOKEN_IMPERSONATE | TOKEN_QUERY | TOKEN_DUPLICATE | STANDARD_RIGHTS_READ, &tok)) {
            if (DuplicateToken(tok, SecurityImpersonation, &imp)) {
                GENERIC_MAPPING gm = {FILE_GENERIC_READ, FILE_GENERIC_WRITE, FILE_GENERIC_EXECUTE, FILE_ALL_ACCESS};
                DWORD want = FILE_ADD_SUBDIRECTORY, granted = 0;
                PRIVILEGE_SET ps; DWORD ps_len = sizeof ps; BOOL allow = FALSE;
                MapGenericMask(&want, &gm);
                if (AccessCheck(sd, imp, want, &gm, &ps, &ps_len, &granted, &allow) && allow) ok = 1;
                CloseHandle(imp);
            }
            CloseHandle(tok);
        }
    }
    free(sd);
    return ok;
}

void starter_default_target(const StarterEnv *env, wchar_t out[STARTER_PATH_MAX]) {
    int (*check)(const wchar_t *) = env->can_use_dir ? env->can_use_dir : os_can_use_dir;
    if (env->primary_default[0] && check(env->primary_default)) wcscpy(out, env->primary_default);
    else wcscpy(out, env->fallback_default[0] ? env->fallback_default : env->primary_default);
}

static int os_free_space(const wchar_t *path, unsigned long long *out_bytes) {
    wchar_t anc[STARTER_PATH_MAX];
    ULARGE_INTEGER avail = {0};
    if (!nearest_ancestor(path, anc)) return 0;
    if (!GetDiskFreeSpaceExW(anc, &avail, NULL, NULL)) return 0;
    *out_bytes = avail.QuadPart;
    return 1;
}

int starter_is_our_dll(const wchar_t *dll_path) {
    static const wchar_t mark[] = L"Diavolo multi-language loader";
    wchar_t lp[STARTER_PATH_MAX];
    if (!starter_long_path(dll_path, lp)) return -1;
    DWORD a = GetFileAttributesW(lp);
    if (a == INVALID_FILE_ATTRIBUTES) {
        DWORD err = GetLastError();
        return (err == ERROR_FILE_NOT_FOUND || err == ERROR_PATH_NOT_FOUND) ? -1 : 0;
    }
    if (a & FILE_ATTRIBUTE_DIRECTORY) return 0;
    size_t sz = 0;
    unsigned char *data = starter_read_file(dll_path, 32u << 20, &sz, NULL, NULL);
    if (!data) return 0;
    int ours = 0;
    size_t n = sizeof mark - sizeof *mark;
    for (size_t i = 0; i + n <= sz; i++) {
        if (!memcmp(data + i, mark, n)) { ours = 1; break; }
    }
    free(data);
    return ours;
}

static void strip_extended_prefix(wchar_t *p) {
    if (!wcsncmp(p, L"\\\\?\\UNC\\", 8)) {
        size_t len = wcslen(p + 8);
        wmemmove(p + 2, p + 8, len + 1);
        p[0] = L'\\'; p[1] = L'\\';
    } else if (!wcsncmp(p, L"\\\\?\\", 4)) {
        size_t len = wcslen(p + 4);
        wmemmove(p, p + 4, len + 1);
    }
}

int starter_running_in(const wchar_t *target_dir) {
    wchar_t prefix[STARTER_PATH_MAX];
    DWORD n = GetFullPathNameW(target_dir, STARTER_PATH_MAX - 2, prefix, NULL);
    if (!n || n >= STARTER_PATH_MAX - 2) return 0;
    strip_extended_prefix(prefix);
    strip_slash(prefix);
    size_t plen = wcslen(prefix);
    prefix[plen++] = L'\\'; prefix[plen] = 0;

    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return 0;
    PROCESSENTRY32W pe = {.dwSize = sizeof pe};
    DWORD self = GetCurrentProcessId();
    int found = 0;
    if (Process32FirstW(snap, &pe)) {
        do {
            if (pe.th32ProcessID == 0 || pe.th32ProcessID == self) continue;
            HANDLE hp = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pe.th32ProcessID);
            if (!hp) continue;
            wchar_t img[STARTER_PATH_MAX]; DWORD ilen = STARTER_PATH_MAX;
            if (QueryFullProcessImageNameW(hp, 0, img, &ilen)) {
                strip_extended_prefix(img);
                if (!_wcsnicmp(img, prefix, plen)) found = 1;
            }
            CloseHandle(hp);
        } while (!found && Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
    return found;
}

int starter_package_info(const unsigned char *pkg, size_t size, wchar_t ver[24], unsigned long long *unpacked_bytes) {
    ver[0] = 0;
    if (unpacked_bytes) *unpacked_bytes = 0;
    if (!pkg || !size) return 0;
    ZipItem items[64]; int count = 0;
    if (zip_scan(pkg, size, items, 64, &count, 64u << 20) != ZIP_OK || count <= 0) return 0;
    unsigned long long tot = 0;
    int got_ver = 0, got_dll = 0;
    for (int i = 0; i < count; i++) {
        tot += items[i].size;
        if (items[i].name_len == 9 && !memcmp(items[i].name, "winmm.dll", 9)) got_dll = 1;
        if (items[i].name_len == 22 && !memcmp(items[i].name, "diavo_lang/version.txt", 22)) {
            unsigned char *txt = zip_unpack_item(&items[i]);
            Installed inst;
            if (txt && installed_parse((const char *)txt, items[i].size, &inst)) {
                wcscpy(ver, inst.version);
                got_ver = 1;
            }
            free(txt);
        }
    }
    if (unpacked_bytes) *unpacked_bytes = tot;
    return got_ver && got_dll;
}

/* 폴더에서 diavo*.exe 찾기. 우선 diavo.exe, 없으면 diavoH/L 등 첫 diavo*.exe */
static int find_game_exe_in_dir(const wchar_t *dir, wchar_t out_name[64], unsigned char md5[16], int *has_any_entry) {
    wchar_t pat[STARTER_PATH_MAX], lp[STARTER_PATH_MAX];
    if (has_any_entry) *has_any_entry = 0;
    if (!starter_long_path(dir, lp)) return 0;
    swprintf(pat, STARTER_PATH_MAX, L"%ls\\*", lp);
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(pat, &fd);
    if (h == INVALID_HANDLE_VALUE) return 0;
    wchar_t found[64] = L"";
    do {
        if (!wcscmp(fd.cFileName, L".") || !wcscmp(fd.cFileName, L"..")) continue;
        if (has_any_entry) *has_any_entry = 1;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        size_t n = wcslen(fd.cFileName);
        if (n >= 9 && n < 64 && !_wcsnicmp(fd.cFileName, L"diavo", 5) && !_wcsicmp(fd.cFileName + n - 4, L".exe")) {
            if (!found[0] || !_wcsicmp(fd.cFileName, L"diavo.exe")) wcscpy(found, fd.cFileName);
        }
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    if (!found[0]) return 0;
    wcscpy(out_name, found);
    wchar_t full[STARTER_PATH_MAX];
    swprintf(full, STARTER_PATH_MAX, L"%ls\\%ls", dir, found);
    size_t sz = 0;
    unsigned char *data = starter_read_file(full, 64u << 20, &sz, NULL, NULL);
    int ok = data && crypt_md5(data, sz, md5);
    free(data);
    if (!ok) memset(md5, 0, 16);
    return 1;
}

static void read_installed_version(const wchar_t *main_dir, wchar_t out[24]) {
    wchar_t p[STARTER_PATH_MAX]; size_t sz = 0;
    out[0] = 0;
    swprintf(p, STARTER_PATH_MAX, L"%ls\\diavo_lang\\version.txt", main_dir);
    unsigned char *txt = starter_read_file(p, 1u << 20, &sz, NULL, NULL);
    Installed inst;
    if (txt && installed_parse((const char *)txt, sz, &inst)) wcscpy(out, inst.version);
    free(txt);
}

/* versions\<폴더> 중 md5가 같은 게임이 이미 들어 있는 폴더를 찾는다 */
static int find_same_in_versions(const wchar_t *main_dir, const unsigned char want_md5[16], wchar_t out_folder[128], wchar_t out_exe[64]) {
    wchar_t vdir[STARTER_PATH_MAX], pat[STARTER_PATH_MAX], lp[STARTER_PATH_MAX];
    swprintf(vdir, STARTER_PATH_MAX, L"%ls\\versions", main_dir);
    if (!starter_long_path(vdir, lp)) return 0;
    swprintf(pat, STARTER_PATH_MAX, L"%ls\\*", lp);
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(pat, &fd);
    if (h == INVALID_HANDLE_VALUE) return 0;
    int found = 0;
    do {
        if (!wcscmp(fd.cFileName, L".") || !wcscmp(fd.cFileName, L"..")) continue;
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) continue;
        if (wcslen(fd.cFileName) >= 120) continue;
        wchar_t sub[STARTER_PATH_MAX], exe[64]; unsigned char md5[16];
        swprintf(sub, STARTER_PATH_MAX, L"%ls\\%ls", vdir, fd.cFileName);
        if (find_game_exe_in_dir(sub, exe, md5, NULL) && !memcmp(md5, want_md5, 16)) {
            wcscpy(out_folder, fd.cFileName);
            wcscpy(out_exe, exe);
            found = 1; break;
        }
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    return found;
}

static void sanitize_folder_name(const char *ascii, wchar_t out[128]) {
    size_t k = 0;
    for (const char *p = ascii; *p && k < 80; p++) {
        unsigned char c = (unsigned char)*p;
        if (c < 0x20 || strchr("\\/:*?\"<>|", c)) continue;
        out[k++] = (wchar_t)c;
    }
    while (k && (out[k - 1] == L' ' || out[k - 1] == L'.')) k--;
    out[k] = 0;
    if (!k) wcscpy(out, L"version");
}

static void pick_version_folder(const wchar_t *main_dir, const Build *b, wchar_t out[128]) {
    wchar_t base[128], cand[128], full[STARTER_PATH_MAX], lp[STARTER_PATH_MAX];
    sanitize_folder_name(b->version, base);
    wcscpy(cand, base);
    swprintf(full, STARTER_PATH_MAX, L"%ls\\versions\\%ls", main_dir, cand);
    if (!starter_long_path(full, lp) || GetFileAttributesW(lp) == INVALID_FILE_ATTRIBUTES) { wcscpy(out, cand); return; }
    if (b->date && b->date[0]) {
        swprintf(cand, 128, L"%ls (%hs)", base, b->date);
        swprintf(full, STARTER_PATH_MAX, L"%ls\\versions\\%ls", main_dir, cand);
        if (!starter_long_path(full, lp) || GetFileAttributesW(lp) == INVALID_FILE_ATTRIBUTES) { wcscpy(out, cand); return; }
    }
    for (int i = 2; i < 100; i++) {
        swprintf(cand, 128, L"%ls (%d)", base, i);
        swprintf(full, STARTER_PATH_MAX, L"%ls\\versions\\%ls", main_dir, cand);
        if (!starter_long_path(full, lp) || GetFileAttributesW(lp) == INVALID_FILE_ATTRIBUTES) { wcscpy(out, cand); return; }
    }
    wcscpy(out, base);
}

static int is_strict_subdir(const wchar_t *child, const wchar_t *parent) {
    size_t pn = wcslen(parent), cn = wcslen(child);
    return cn > pn && !_wcsnicmp(child, parent, pn) && child[pn] == L'\\';
}

void starter_plan(const StarterEnv *env, const StarterSource *src, const wchar_t *target,
                  const unsigned char *pkg, size_t pkg_size, StarterPlan *out) {
    memset(out, 0, sizeof *out);
    unsigned long long pkg_unpacked = 0;
    if (!starter_package_info(pkg, pkg_size, out->embedded_ver, &pkg_unpacked)) {
        out->status = PLAN_BAD_PACKAGE; return;
    }
    if (!target || !*target) { out->status = PLAN_TARGET_LONG; return; }
    wchar_t full[STARTER_PATH_MAX], lp[STARTER_PATH_MAX];
    DWORD n = GetFullPathNameW(target, STARTER_PATH_MAX, full, NULL);
    if (!n || n > 340) { out->status = PLAN_TARGET_LONG; return; }
    strip_slash(full);
    /* 드라이브 루트(C:\ 등)는 직접 대상 폴더로 쓰지 않는다 */
    if ((wcslen(full) <= 3 && full[1] == L':') || (!wcsncmp(full, L"\\\\", 2) && !wcschr(full + 2, L'\\'))) {
        out->status = PLAN_DIR_NOT_EMPTY; return;
    }
    wcscpy(out->main_dir, full);
    wcscpy(out->install_dir, full);

    if (!src->is_zip && is_strict_subdir(full, src->input_path)) {
        out->status = PLAN_TARGET_INSIDE; return;
    }

    int (*run_chk)(const wchar_t *) = env->is_running ? env->is_running : starter_running_in;
    if (run_chk(full)) { out->status = PLAN_RUNNING; return; }

    if (!starter_long_path(full, lp)) { out->status = PLAN_TARGET_LONG; return; }
    DWORD attr = GetFileAttributesW(lp);
    if (attr == INVALID_FILE_ATTRIBUTES) {
        DWORD err = GetLastError();
        if (err != ERROR_FILE_NOT_FOUND && err != ERROR_PATH_NOT_FOUND) { out->status = PLAN_DIR_NOT_EMPTY; return; }
        out->status = PLAN_NEW_MAIN;
        swprintf(out->main_exe, STARTER_PATH_MAX, L"%ls\\%ls", full, src->exe_name);
        wcscpy(out->launch_exe, out->main_exe);
    } else if (!(attr & FILE_ATTRIBUTE_DIRECTORY)) {
        out->status = PLAN_DIR_NOT_EMPTY; return;
    } else {
        wchar_t root_exe[64]; unsigned char root_md5[16]; int any = 0;
        int has_exe = find_game_exe_in_dir(full, root_exe, root_md5, &any);
        if (!any) {
            out->status = PLAN_NEW_MAIN;
            out->target_was_empty_dir = 1;
            swprintf(out->main_exe, STARTER_PATH_MAX, L"%ls\\%ls", full, src->exe_name);
            wcscpy(out->launch_exe, out->main_exe);
        } else if (!has_exe) {
            out->status = PLAN_DIR_NOT_EMPTY; return;
        } else {
            swprintf(out->main_exe, STARTER_PATH_MAX, L"%ls\\%ls", full, root_exe);
            wchar_t dll[STARTER_PATH_MAX];
            swprintf(dll, STARTER_PATH_MAX, L"%ls\\winmm.dll", full);
            int dll_kind = starter_is_our_dll(dll);
            if (dll_kind == 0) { out->status = PLAN_FOREIGN_DLL; return; }

            read_installed_version(full, out->installed_ver);
            int cmp = out->installed_ver[0] ? version_compare(out->installed_ver, out->embedded_ver) : -1;

            if (!memcmp(root_md5, src->md5, 16)) {
                wcscpy(out->launch_exe, out->main_exe);
                if (cmp > 0 && dll_kind == 1) {
                    out->status = PLAN_NEWER_INSTALLED;
                    out->skip_translation = 1;
                } else {
                    out->status = PLAN_UPDATE_TRANS;
                }
            } else {
                wchar_t existing_folder[128], existing_exe[64];
                if (find_same_in_versions(full, src->md5, existing_folder, existing_exe)) {
                    wcscpy(out->version_folder, existing_folder);
                    swprintf(out->install_dir, STARTER_PATH_MAX, L"%ls\\versions\\%ls", full, existing_folder);
                    swprintf(out->launch_exe, STARTER_PATH_MAX, L"%ls\\%ls", out->install_dir, existing_exe);
                    wchar_t sub_dll[STARTER_PATH_MAX];
                    swprintf(sub_dll, STARTER_PATH_MAX, L"%ls\\winmm.dll", out->install_dir);
                    int sub_dll_kind = starter_is_our_dll(sub_dll);
                    if (sub_dll_kind == 0) { out->status = PLAN_FOREIGN_DLL; return; }
                    if (cmp > 0 && dll_kind == 1) {
                        out->skip_translation = 1;
                        out->status = sub_dll_kind == 1 ? PLAN_NEWER_INSTALLED : PLAN_UPDATE_TRANS;
                    } else {
                        out->status = PLAN_UPDATE_TRANS;
                    }
                } else {
                    pick_version_folder(full, src->build, out->version_folder);
                    swprintf(out->install_dir, STARTER_PATH_MAX, L"%ls\\versions\\%ls", full, out->version_folder);
                    swprintf(out->launch_exe, STARTER_PATH_MAX, L"%ls\\%ls", out->install_dir, src->exe_name);
                    out->status = PLAN_ADD_VERSION;
                    if (cmp >= 0 && dll_kind == 1) out->skip_translation = 1;
                }
            }
        }
    }

    if (out->status == PLAN_NEW_MAIN || out->status == PLAN_ADD_VERSION) {
        out->needed_bytes = src->total_bytes + (out->skip_translation ? 0 : 2 * pkg_unpacked) + (4ULL << 20);
    } else if (out->status == PLAN_UPDATE_TRANS) {
        out->needed_bytes = out->skip_translation ? (1ULL << 20) : (2 * pkg_unpacked + (4ULL << 20));
    }

    if (out->needed_bytes > 0) {
        int (*sp)(const wchar_t *, unsigned long long *) = env->free_space ? env->free_space : os_free_space;
        if (!sp(full, &out->free_bytes) || out->free_bytes < out->needed_bytes) {
            out->status = PLAN_NO_SPACE;
            return;
        }
    }
}
