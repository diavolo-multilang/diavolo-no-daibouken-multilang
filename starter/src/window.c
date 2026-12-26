#include "window.h"
#include "panel.h"
#include <objbase.h>
#include <shellapi.h>
#include <shobjidl.h>
#include <windowsx.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

enum {
    MSG_GET_STATE = WM_APP + 1,
    MSG_SCAN_DONE = WM_APP + 2,
    MSG_WORK_DONE = WM_APP + 3,
    TIMER_PROGRESS = 1,
    MAX_ROWS = 4
};

typedef struct {
    StarterEnv env;
    const unsigned char *pkg;
    size_t pkg_size;

    UiState state;
    int dpi;
    HFONT font_big, font_small;
    int owns_fonts;

    StarterSource src;
    int has_src;
    wchar_t target[STARTER_PATH_MAX];
    StarterPlan plan;
    ApplyResult result;
    int has_shortcut_note;
    ShortcutStatus shortcut_note;
    StarterStr error_str;
    int target_error;

    /* 작업 스레드 */
    HANDLE worker;
    wchar_t scan_path[STARTER_PATH_MAX];
    StarterSource scan_out;
    InputStatus scan_status;
    volatile LONG scan_cancel;
    StarterProgress prog;
    ApplyResult work_out;
    int close_when_done;

    /* 화면에 그릴 글과 줄 */
    wchar_t title[256], subtitle[256], body[1024], foot[256];
    const wchar_t *rows[MAX_ROWS];
    int row_actions[MAX_ROWS];
    int row_count, selected, pressed;
    LPARAM last_mouse;
    int show_bar, bar_pct;

    /* 배치 좌표 (DPI 적용) */
    int cx, cy, inner, side, row_h, cursor_w;
    int title_y, title_h, sub_y, sub_h, body_y, body_h, bar_y, bar_h, rows_y, foot_y, foot_h;
    int is_open;
} Ui;

enum {
    ACT_PICK_ARCHIVE = 1, ACT_PICK_FOLDER, ACT_CLOSE, ACT_CANCEL_WORK,
    ACT_PUT_HERE, ACT_PICK_TARGET, ACT_BACK_DROP,
    ACT_START_NOW, ACT_SHORTCUT
};

static Ui *g_ui;

static int query_dpi(HWND w) {
    typedef UINT (WINAPI *GetDpiFn)(HWND);
    static GetDpiFn fn; static int tried;
    if (!tried) { tried = 1; fn = (GetDpiFn)(void *)GetProcAddress(GetModuleHandleW(L"user32.dll"), "GetDpiForWindow"); }
    if (fn && w) { UINT d = fn(w); if (d >= 96 && d <= 480) return (int)d; }
    HDC dc = GetDC(w); int d = dc ? GetDeviceCaps(dc, LOGPIXELSY) : 96; if (dc) ReleaseDC(w, dc);
    return d >= 96 && d <= 480 ? d : 96;
}
static int S(const Ui *u, int px) { return MulDiv(px, u->dpi, 96); }

static int CALLBACK font_enum_cb(const LOGFONTW *lf, const TEXTMETRICW *tm, DWORD type, LPARAM lp) {
    (void)lf; (void)tm; (void)type;
    *(int *)lp = 1;
    return 0;
}
static int font_installed(const wchar_t *face) {
    HDC dc = GetDC(NULL);
    if (!dc) return 0;
    LOGFONTW lf = {0};
    lf.lfCharSet = DEFAULT_CHARSET;
    wcsncpy(lf.lfFaceName, face, LF_FACESIZE - 1);
    int found = 0;
    EnumFontFamiliesExW(dc, &lf, font_enum_cb, (LPARAM)&found, 0);
    ReleaseDC(NULL, dc);
    return found;
}
const wchar_t *starter_ui_font_face(StarterLang lang) {
    if (lang == STARTER_JA) {
        if (font_installed(L"Yu Gothic UI")) return L"Yu Gothic UI";
        if (font_installed(L"Meiryo UI")) return L"Meiryo UI";
    } else if (lang == STARTER_EN) {
        if (font_installed(L"Segoe UI")) return L"Segoe UI";
    } else {
        if (font_installed(L"맑은 고딕")) return L"맑은 고딕";
        if (font_installed(L"Malgun Gothic")) return L"Malgun Gothic";
    }
    return L"맑은 고딕";
}

static void free_fonts(Ui *u) {
    if (u->owns_fonts) {
        if (u->font_big) DeleteObject(u->font_big);
        if (u->font_small) DeleteObject(u->font_small);
    }
    u->font_big = u->font_small = NULL; u->owns_fonts = 0;
}
static void ensure_fonts(Ui *u) {
    free_fonts(u);
    const wchar_t *face = starter_ui_font_face(u->env.lang);
    if (u->dpi == 96 && !wcscmp(face, L"맑은 고딕")) {
        u->font_big = panel_font(PANEL_BIG);
        u->font_small = panel_font(PANEL_SMALL);
        u->owns_fonts = 0;
    } else {
        u->font_big = CreateFontW(-S(u, 17), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, face);
        u->font_small = CreateFontW(-S(u, 13), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, face);
        u->owns_fonts = 1;
    }
}

static const wchar_t *T(const Ui *u, StarterStr id) { return starter_text(u->env.lang, id); }

static int measure_text(HFONT f, const wchar_t *text, int max_w, int *height) {
    if (!text || !*text) { if (height) *height = 0; return 0; }
    HDC dc = GetDC(NULL); HGDIOBJ old = SelectObject(dc, f);
    RECT rc = {0, 0, max_w, 0};
    UINT flags = DT_CALCRECT | DT_NOPREFIX | (max_w > 0 ? DT_WORDBREAK | DT_EDITCONTROL : 0);
    DrawTextW(dc, text, -1, &rc, flags);
    SelectObject(dc, old); ReleaseDC(NULL, dc);
    if (height) *height = rc.bottom;
    return rc.right;
}

static void add_row(Ui *u, StarterStr label, int action) {
    if (u->row_count >= MAX_ROWS) return;
    u->rows[u->row_count] = T(u, label);
    u->row_actions[u->row_count] = action;
    u->row_count++;
}

static StarterStr error_for_input(InputStatus st) {
    switch (st) {
    case INPUT_NEED_UNPACK: return STR_ERR_NEED_UNPACK;
    case INPUT_BAD_ARCHIVE: return STR_ERR_BAD_ARCHIVE;
    case INPUT_HOSTILE: return STR_ERR_HOSTILE;
    case INPUT_TOO_BIG: return STR_ERR_TOO_BIG;
    case INPUT_NOT_FOUND: return STR_ERR_NOT_FOUND;
    case INPUT_NO_EXE: return STR_ERR_NO_EXE;
    case INPUT_MULTIPLE_EXES: return STR_ERR_MULTIPLE_EXES;
    case INPUT_MISSING_DATA: return STR_ERR_MISSING_DATA;
    case INPUT_PATCHED_EXE: return STR_ERR_PATCHED_EXE;
    case INPUT_SBR_UNSUPPORTED: return STR_ERR_SBR_UNSUPPORTED;
    case INPUT_UNKNOWN_EXE: return STR_ERR_UNKNOWN_EXE;
    case INPUT_CANCELLED: return STR_ERR_CANCELLED;
    default: return STR_ERR_BAD_ARCHIVE;
    }
}

static StarterStr error_for_plan(PlanStatus st) {
    switch (st) {
    case PLAN_RUNNING: return STR_ERR_RUNNING;
    case PLAN_NO_SPACE: return STR_ERR_NO_SPACE;
    case PLAN_DIR_NOT_EMPTY: return STR_ERR_DIR_NOT_EMPTY;
    case PLAN_TARGET_INSIDE: return STR_ERR_TARGET_INSIDE;
    case PLAN_TARGET_LONG: return STR_ERR_TARGET_LONG;
    case PLAN_FOREIGN_DLL: return STR_ERR_FOREIGN_DLL;
    case PLAN_BAD_PACKAGE: return STR_ERR_BAD_PACKAGE;
    default: return STR_ERR_WRITE_FAILED;
    }
}

static StarterStr error_for_apply(ApplyStatus st) {
    switch (st) {
    case APPLY_CANCELLED: return STR_ERR_CANCELLED;
    case APPLY_RUNNING: return STR_ERR_RUNNING;
    case APPLY_NO_SPACE: return STR_ERR_NO_SPACE;
    case APPLY_FOREIGN_DLL: return STR_ERR_FOREIGN_DLL;
    case APPLY_BAD_PACKAGE: return STR_ERR_BAD_PACKAGE;
    default: return STR_ERR_WRITE_FAILED;
    }
}

static StarterStr phase_str(ApplyPhase ph) {
    switch (ph) {
    case PHASE_UNPACK: return STR_PHASE_UNPACK;
    case PHASE_VERIFY: return STR_PHASE_VERIFY;
    case PHASE_TRANSLATE: return STR_PHASE_TRANSLATE;
    case PHASE_COMMIT: return STR_PHASE_COMMIT;
    default: return STR_PHASE_UNPACK;
    }
}

void starter_format_confirm_body(StarterLang lang, PlanStatus ps, int translated, int has_saves,
                                 const wchar_t *target, const wchar_t *ver_folder, const wchar_t *inst_ver,
                                 wchar_t *out, size_t cap) {
    wchar_t note[384] = L"", dst_line[512] = L"";
    if (ps == PLAN_NEWER_INSTALLED) _snwprintf(note, 383, starter_text(lang, STR_CONFIRM_NOTE_NEWER), inst_ver ? inst_ver : L"");
    else if (ps == PLAN_UPDATE_TRANS) wcsncpy(note, starter_text(lang, STR_CONFIRM_NOTE_UPDATE), 383);
    else if (ps == PLAN_ADD_VERSION) _snwprintf(note, 383, starter_text(lang, translated ? STR_CONFIRM_NOTE_VERSIONS : STR_CONFIRM_NOTE_VERSIONS_JA), ver_folder ? ver_folder : L"");
    else wcsncpy(note, starter_text(lang, translated ? STR_CONFIRM_NOTE_TRANS : STR_CONFIRM_NOTE_JA_ONLY), 383);
    _snwprintf(dst_line, 511, starter_text(lang, STR_CONFIRM_TARGET), target ? target : L"");
    if (has_saves && (ps == PLAN_UPDATE_TRANS || ps == PLAN_NEWER_INSTALLED)) {
        _snwprintf(out, cap - 1, L"%ls\n%ls\n\n%ls", note, starter_text(lang, STR_CONFIRM_SAVES_KEPT), dst_line);
    } else {
        _snwprintf(out, cap - 1, L"%ls\n\n%ls", note, dst_line);
    }
    out[cap - 1] = 0;
}

/* 화면 내용(title, subtitle, body, foot, rows, bar)을 현재 상태로 채운다 */
static void compose_view(Ui *u, const wchar_t *ver, int translated, int has_saves, PlanStatus ps, const wchar_t *target,
                         const wchar_t *ver_folder, const wchar_t *inst_ver, const wchar_t *emb_ver,
                         int pct, ApplyPhase ph, int skipped_cnt, int mine_cnt) {
    u->title[0] = u->subtitle[0] = u->body[0] = u->foot[0] = 0;
    u->row_count = 0; u->show_bar = 0; u->bar_pct = 0;

    switch (u->state) {
    case UI_DROP:
        wcsncpy(u->title, T(u, STR_DROP_TITLE), 255);
        wcsncpy(u->body, T(u, STR_DROP_BODY), 1023);
        wcsncpy(u->foot, T(u, STR_DROP_FOOT), 255);
        add_row(u, STR_PICK_ARCHIVE, ACT_PICK_ARCHIVE);
        add_row(u, STR_PICK_FOLDER, ACT_PICK_FOLDER);
        add_row(u, STR_CLOSE, ACT_CLOSE);
        break;
    case UI_SCANNING:
        wcsncpy(u->title, T(u, STR_SCAN_TITLE), 255);
        wcsncpy(u->body, T(u, STR_SCAN_BODY), 1023);
        add_row(u, InterlockedCompareExchange(&u->scan_cancel, 0, 0) ? STR_CANCELLING : STR_CANCEL, ACT_CANCEL_WORK);
        break;
    case UI_CONFIRM: {
        _snwprintf(u->title, 255, L"%ls %ls", T(u, STR_SHORTCUT_NAME), ver ? ver : L"");
        if (emb_ver && *emb_ver) _snwprintf(u->subtitle, 255, L"v%ls", emb_ver);
        starter_format_confirm_body(u->env.lang, ps, translated, has_saves, target, ver_folder, inst_ver, u->body, 1024);
        wcsncpy(u->foot, T(u, STR_CONFIRM_SAFE), 255);
        if (ps == PLAN_NEWER_INSTALLED) {
            add_row(u, STR_START_NOW, ACT_START_NOW);
            add_row(u, STR_CHOOSE_OTHER_FOLDER, ACT_PICK_TARGET);
            add_row(u, STR_CHOOSE_OTHER_FILE, ACT_BACK_DROP);
            add_row(u, STR_CLOSE, ACT_CLOSE);
        } else {
            add_row(u, STR_PUT_HERE, ACT_PUT_HERE);
            add_row(u, STR_CHOOSE_OTHER_FOLDER, ACT_PICK_TARGET);
            add_row(u, STR_CHOOSE_OTHER_FILE, ACT_BACK_DROP);
            add_row(u, STR_CANCEL, ACT_BACK_DROP);
        }
        break;
    }
    case UI_WORKING:
        wcsncpy(u->title, T(u, STR_WORK_TITLE), 255);
        _snwprintf(u->subtitle, 255, L"%ls  ·  %d%%", T(u, phase_str(ph)), pct);
        u->show_bar = 1; u->bar_pct = pct;
        add_row(u, InterlockedCompareExchange(&u->prog.cancel, 0, 0) ? STR_CANCELLING : STR_CANCEL, ACT_CANCEL_WORK);
        break;
    case UI_DONE: {
        int newer = (ps == PLAN_NEWER_INSTALLED);
        wcsncpy(u->title, T(u, newer ? STR_DONE_NEWER_TITLE : STR_DONE_TITLE), 255);
        if (u->has_shortcut_note) {
            StarterStr ss = u->shortcut_note == SHORTCUT_OK ? STR_SHORTCUT_MADE
                          : u->shortcut_note == SHORTCUT_FOREIGN_EXISTS ? STR_SHORTCUT_FOREIGN : STR_SHORTCUT_FAIL;
            wcsncpy(u->subtitle, T(u, ss), 255);
        }
        int n = 0;
        if (newer) n = _snwprintf(u->body, 1023, T(u, STR_DONE_BODY_NEWER), inst_ver ? inst_ver : L"", target ? target : L"");
        else if (ps == PLAN_ADD_VERSION) n = _snwprintf(u->body, 1023, T(u, STR_DONE_BODY_VERSIONS), ver ? ver : L"", ver_folder ? ver_folder : L"", target ? target : L"");
        else if (ps == PLAN_UPDATE_TRANS) n = _snwprintf(u->body, 1023, T(u, STR_DONE_BODY_UPDATE), ver ? ver : L"", target ? target : L"");
        else n = _snwprintf(u->body, 1023, T(u, STR_DONE_BODY_MAIN), ver ? ver : L"", target ? target : L"");
        if (n < 0) n = 0;
        if (!translated && n < 900) n += _snwprintf(u->body + n, 1023 - (size_t)n, L"\n%ls", T(u, STR_DONE_NOTE_JA));
        if (mine_cnt > 0 && n < 900) n += _snwprintf(u->body + n, 1023 - (size_t)n, L"\n%ls", T(u, STR_DONE_NOTE_MINE));
        if (skipped_cnt > 0 && n < 900) n += _snwprintf(u->body + n, 1023 - (size_t)n, L"\n");
        if (skipped_cnt > 0 && n < 900) n += _snwprintf(u->body + n, 1023 - (size_t)n, T(u, STR_DONE_NOTE_SKIPPED), skipped_cnt);
        add_row(u, STR_START_NOW, ACT_START_NOW);
        add_row(u, STR_MAKE_SHORTCUT, ACT_SHORTCUT);
        add_row(u, STR_CLOSE, ACT_CLOSE);
        break;
    }
    case UI_ERROR:
        wcsncpy(u->title, T(u, STR_ERR_TITLE), 255);
        wcsncpy(u->body, T(u, u->error_str), 1023);
        wcsncpy(u->foot, T(u, STR_ERR_DROP_HINT), 255);
        if (u->target_error && u->has_src) {
            add_row(u, STR_CHOOSE_OTHER_FOLDER, ACT_PICK_TARGET);
            add_row(u, STR_CHOOSE_OTHER_FILE, ACT_BACK_DROP);
            add_row(u, STR_CLOSE, ACT_CLOSE);
        } else {
            add_row(u, STR_PICK_ARCHIVE, ACT_PICK_ARCHIVE);
            add_row(u, STR_PICK_FOLDER, ACT_PICK_FOLDER);
            add_row(u, STR_CLOSE, ACT_CLOSE);
        }
        break;
    }
    if (u->selected >= u->row_count) u->selected = 0;
    if (u->row_count > 0 && u->selected < 0) u->selected = 0;
}

static void compose_live(Ui *u) {
    wchar_t ver[64] = L"";
    int translated = 1;
    if (u->has_src && u->src.build) {
        _snwprintf(ver, 63, L"%hs", u->src.build->version);
        translated = u->src.build->translated;
    }
    LONG64 done = InterlockedCompareExchange64(&u->prog.done_bytes, 0, 0);
    LONG64 tot = InterlockedCompareExchange64(&u->prog.total_bytes, 0, 0);
    int pct = tot > 0 ? (int)(done * 100LL / tot) : 0;
    if (pct < 0) pct = 0;
    if (pct > 100) pct = 100;
    ApplyPhase ph = (ApplyPhase)InterlockedCompareExchange(&u->prog.phase, 0, 0);
    compose_view(u, ver, translated, u->has_src ? u->src.has_saves : 0, u->plan.status, u->target, u->plan.version_folder,
                 u->plan.installed_ver, u->plan.embedded_ver, pct, ph, u->result.skipped_count, u->result.mine_count);
}

static void layout_ui(Ui *u) {
    u->side = S(u, PANEL_SIDE);
    u->row_h = S(u, 28);
    u->cursor_w = S(u, 22);
    int min_w = S(u, 420), max_w = S(u, 580);
    int w = min_w - 2 * u->side, n;
    if ((n = measure_text(u->font_big, u->title, 0, NULL) + S(u, 4)) > w) w = n;
    if (u->subtitle[0] && (n = measure_text(u->font_small, u->subtitle, 0, NULL) + S(u, 4)) > w) w = n;
    if (u->body[0] && (n = measure_text(u->font_small, u->body, 0, NULL) + S(u, 4)) > w) w = n;
    for (int i = 0; i < u->row_count; i++) {
        n = u->cursor_w + measure_text(u->font_big, u->rows[i], 0, NULL) + S(u, 6);
        if (n > w) w = n;
    }
    if (u->foot[0] && (n = measure_text(u->font_small, u->foot, 0, NULL) + S(u, 4)) > w) w = n;
    if (w > max_w - 2 * u->side) w = max_w - 2 * u->side;
    u->inner = w;
    u->cx = u->inner + 2 * u->side;

    int y = S(u, 18);
    u->title_y = y; measure_text(u->font_big, u->title, u->inner, &u->title_h); y += u->title_h;
    u->sub_y = u->sub_h = 0;
    if (u->subtitle[0]) { y += S(u, 5); u->sub_y = y; measure_text(u->font_small, u->subtitle, u->inner, &u->sub_h); y += u->sub_h; }
    u->body_y = u->body_h = 0;
    if (u->body[0]) { y += S(u, 10); u->body_y = y; measure_text(u->font_small, u->body, u->inner, &u->body_h); y += u->body_h; }
    u->bar_y = u->bar_h = 0;
    if (u->show_bar) { y += S(u, 14); u->bar_y = y; u->bar_h = S(u, 16); y += u->bar_h; }
    u->rows_y = y;
    if (u->row_count > 0) { y += S(u, 14); u->rows_y = y; y += u->row_count * u->row_h; }
    u->foot_y = u->foot_h = 0;
    if (u->foot[0]) { y += S(u, 12); u->foot_y = y; measure_text(u->font_small, u->foot, u->inner, &u->foot_h); y += u->foot_h; }
    u->cy = y + S(u, 18);
}

static void resize_window(HWND w, Ui *u, int recenter) {
    RECT rc = {0, 0, u->cx, u->cy};
    DWORD style = (DWORD)GetWindowLongPtrW(w, GWL_STYLE);
    DWORD ex = (DWORD)GetWindowLongPtrW(w, GWL_EXSTYLE);
    AdjustWindowRectEx(&rc, style, FALSE, ex);
    int ww = rc.right - rc.left, wh = rc.bottom - rc.top;
    if (recenter) {
        RECT wa = {0}; SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
        int x = (wa.left + wa.right - ww) / 2, y = (wa.top + wa.bottom - wh) / 2;
        SetWindowPos(w, NULL, x, y, ww, wh, SWP_NOZORDER | SWP_NOACTIVATE);
    } else {
        RECT cur = {0}; GetWindowRect(w, &cur);
        int cx_mid = (cur.left + cur.right) / 2, cy_mid = (cur.top + cur.bottom) / 2;
        SetWindowPos(w, NULL, cx_mid - ww / 2, cy_mid - wh / 2, ww, wh, SWP_NOZORDER | SWP_NOACTIVATE);
    }
    InvalidateRect(w, NULL, FALSE);
}

static void draw_wrapped(HDC dc, HFONT f, COLORREF colour, int x, int y, int w, int h, const wchar_t *text) {
    if (h <= 0 || !text || !*text) return;
    SelectObject(dc, f); SetTextColor(dc, colour);
    RECT rc = {x, y, x + w, y + h};
    DrawTextW(dc, text, -1, &rc, DT_LEFT | DT_WORDBREAK | DT_EDITCONTROL | DT_NOPREFIX);
}

static void draw_triangle(HDC dc, int x, int y, int across, int half) {
    POINT p[] = {{x, y - half}, {x + across, y}, {x, y + half}};
    SelectObject(dc, GetStockObject(WHITE_BRUSH)); SelectObject(dc, GetStockObject(NULL_PEN));
    Polygon(dc, p, 3);
}

static void draw_panel(HDC dc, const RECT *r) {
    Ui *u = g_ui;
    HBRUSH bar = CreateSolidBrush(PANEL_BAR), pale = CreateSolidBrush(PANEL_PALE);
    draw_wrapped(dc, u->font_big, PANEL_WHITE, u->side, u->title_y, u->inner, u->title_h, u->title);
    draw_wrapped(dc, u->font_small, PANEL_PALE, u->side, u->sub_y, u->inner, u->sub_h, u->subtitle);
    draw_wrapped(dc, u->font_small, PANEL_WHITE, u->side, u->body_y, u->inner, u->body_h, u->body);

    if (u->show_bar) {
        RECT frame = {u->side, u->bar_y, u->side + u->inner, u->bar_y + u->bar_h};
        FrameRect(dc, &frame, (HBRUSH)GetStockObject(WHITE_BRUSH));
        int pad = S(u, 2);
        int fill_w = (u->inner - 2 * pad) * u->bar_pct / 100;
        if (fill_w > 0) {
            RECT fill = {frame.left + pad, frame.top + pad, frame.left + pad + fill_w, frame.bottom - pad};
            FillRect(dc, &fill, pale);
        }
    }

    int pad_x = S(u, 10);
    for (int i = 0; i < u->row_count; i++) {
        int y = u->rows_y + i * u->row_h;
        if (i == u->selected) {
            RECT b = {pad_x, y, r->right - pad_x, y + u->row_h};
            FillRect(dc, &b, bar);
            draw_triangle(dc, u->side, y + u->row_h / 2, S(u, 9), S(u, 6));
        }
        RECT tr = {u->side + u->cursor_w, y + S(u, 3), r->right - u->side, y + u->row_h};
        SelectObject(dc, u->font_big); SetTextColor(dc, PANEL_WHITE);
        DrawTextW(dc, u->rows[i], -1, &tr, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
    }

    draw_wrapped(dc, u->font_small, PANEL_PALE, u->side, u->foot_y, u->inner, u->foot_h, u->foot);
    DeleteObject(pale); DeleteObject(bar);
}

/* ---- 파일 / 폴더 선택 창 (IFileOpenDialog) ---- */
static int pick_path_dialog(HWND owner, const wchar_t *title, int folders, const Ui *u, wchar_t out[STARTER_PATH_MAX]) {
    IFileOpenDialog *dlg = NULL; int ok = 0;
    if (FAILED(CoCreateInstance(&CLSID_FileOpenDialog, NULL, CLSCTX_INPROC_SERVER, &IID_IFileOpenDialog, (void **)&dlg)) || !dlg) return 0;
    DWORD opts = 0;
    dlg->lpVtbl->GetOptions(dlg, &opts);
    opts |= FOS_PATHMUSTEXIST | FOS_FORCEFILESYSTEM | (folders ? FOS_PICKFOLDERS : FOS_FILEMUSTEXIST);
    dlg->lpVtbl->SetOptions(dlg, opts);
    dlg->lpVtbl->SetTitle(dlg, title);
    if (!folders) {
        COMDLG_FILTERSPEC spec[2] = {
            {T(u, STR_DIALOG_ZIP_LABEL), L"*.zip;*.7z;*.rar;*.lzh"},
            {T(u, STR_DIALOG_ALL_LABEL), L"*.*"}
        };
        dlg->lpVtbl->SetFileTypes(dlg, 2, spec);
        dlg->lpVtbl->SetFileTypeIndex(dlg, 1);
    }
    if (SUCCEEDED(dlg->lpVtbl->Show(dlg, owner))) {
        IShellItem *item = NULL;
        if (SUCCEEDED(dlg->lpVtbl->GetResult(dlg, &item)) && item) {
            PWSTR p = NULL;
            if (SUCCEEDED(item->lpVtbl->GetDisplayName(item, SIGDN_FILESYSPATH, &p)) && p) {
                wcsncpy(out, p, STARTER_PATH_MAX - 1); out[STARTER_PATH_MAX - 1] = 0;
                CoTaskMemFree(p); ok = 1;
            }
            item->lpVtbl->Release(item);
        }
    }
    dlg->lpVtbl->Release(dlg);
    return ok;
}

/* ---- 작업 스레드 ---- */
static DWORD WINAPI scan_thread_fn(void *arg) {
    HWND w = arg; Ui *u = g_ui;
    u->scan_status = starter_inspect(u->scan_path, &u->scan_out, &u->scan_cancel);
    PostMessageW(w, MSG_SCAN_DONE, 0, 0);
    return 0;
}

static DWORD WINAPI work_thread_fn(void *arg) {
    HWND w = arg; Ui *u = g_ui;
    starter_apply(&u->env, &u->src, &u->plan, u->pkg, u->pkg_size, &u->prog, &u->work_out);
    PostMessageW(w, MSG_WORK_DONE, 0, 0);
    return 0;
}

static void refresh_state(HWND w, Ui *u, UiState st) {
    u->state = st; u->selected = 0; u->pressed = -1;
    compose_live(u);
    layout_ui(u);
    resize_window(w, u, 0);
}

static void show_error(HWND w, Ui *u, StarterStr err, int is_target_err) {
    u->error_str = err; u->target_error = is_target_err;
    refresh_state(w, u, UI_ERROR);
}

static void evaluate_plan(HWND w, Ui *u) {
    starter_plan(&u->env, &u->src, u->target, u->pkg, u->pkg_size, &u->plan);
    if (u->plan.status == PLAN_NEW_MAIN || u->plan.status == PLAN_ADD_VERSION
        || u->plan.status == PLAN_UPDATE_TRANS || u->plan.status == PLAN_NEWER_INSTALLED) {
        u->target_error = 0;
        refresh_state(w, u, UI_CONFIRM);
    } else {
        show_error(w, u, error_for_plan(u->plan.status), u->plan.status != PLAN_BAD_PACKAGE);
    }
}

static void begin_scan(HWND w, Ui *u, const wchar_t *path) {
    if (u->worker) return;
    wcsncpy(u->scan_path, path, STARTER_PATH_MAX - 1); u->scan_path[STARTER_PATH_MAX - 1] = 0;
    InterlockedExchange(&u->scan_cancel, 0);
    u->has_shortcut_note = 0; u->target_error = 0;
    refresh_state(w, u, UI_SCANNING);
    u->worker = CreateThread(NULL, 0, scan_thread_fn, w, 0, NULL);
    if (!u->worker) show_error(w, u, STR_ERR_NOT_FOUND, 0);
}

static void begin_work(HWND w, Ui *u) {
    if (u->worker || !u->has_src) return;
    memset(&u->prog, 0, sizeof u->prog);
    memset(&u->work_out, 0, sizeof u->work_out);
    u->has_shortcut_note = 0;
    refresh_state(w, u, UI_WORKING);
    SetTimer(w, TIMER_PROGRESS, 60, NULL);
    u->worker = CreateThread(NULL, 0, work_thread_fn, w, 0, NULL);
    if (!u->worker) { KillTimer(w, TIMER_PROGRESS); show_error(w, u, STR_ERR_WRITE_FAILED, 0); }
}

static void trigger_action(HWND w, Ui *u, int act) {
    wchar_t picked[STARTER_PATH_MAX];
    switch (act) {
    case ACT_PICK_ARCHIVE:
        if (pick_path_dialog(w, T(u, STR_DIALOG_PICK_ARCHIVE), 0, u, picked)) begin_scan(w, u, picked);
        break;
    case ACT_PICK_FOLDER:
        if (pick_path_dialog(w, T(u, STR_DIALOG_PICK_FOLDER), 1, u, picked)) begin_scan(w, u, picked);
        break;
    case ACT_PICK_TARGET:
        if (pick_path_dialog(w, T(u, STR_DIALOG_PICK_TARGET), 1, u, picked)) {
            wcscpy(u->target, picked);
            if (u->has_src) evaluate_plan(w, u);
        }
        break;
    case ACT_PUT_HERE:
        begin_work(w, u);
        break;
    case ACT_BACK_DROP:
        if (u->has_src) { starter_source_close(&u->src); u->has_src = 0; }
        u->target_error = 0;
        refresh_state(w, u, UI_DROP);
        break;
    case ACT_CANCEL_WORK:
        if (u->state == UI_SCANNING) InterlockedExchange(&u->scan_cancel, 1);
        else if (u->state == UI_WORKING) InterlockedExchange(&u->prog.cancel, 1);
        compose_live(u); InvalidateRect(w, NULL, FALSE);
        break;
    case ACT_START_NOW: {
        const wchar_t *exe = u->state == UI_DONE ? u->result.launch_exe : u->plan.launch_exe;
        if (starter_launch_game(exe)) { u->is_open = 0; }
        else show_error(w, u, STR_ERR_LAUNCH_FAILED, 0);
        break;
    }
    case ACT_SHORTCUT: {
        const wchar_t *exe = u->result.main_exe[0] ? u->result.main_exe : u->plan.main_exe;
        u->shortcut_note = starter_make_shortcut(exe, u->env.desktop_dir, u->env.lang);
        u->has_shortcut_note = 1;
        u->selected = 0;
        compose_live(u); layout_ui(u); resize_window(w, u, 0);
        break;
    }
    case ACT_CLOSE:
        u->is_open = 0;
        break;
    }
}

static int row_at(const Ui *u, LPARAM lp) {
    int x = GET_X_LPARAM(lp), y = GET_Y_LPARAM(lp);
    int pad_x = S(u, 10);
    if (!u->row_count || x < pad_x || x >= u->cx - pad_x || y < u->rows_y || y >= u->rows_y + u->row_count * u->row_h) return -1;
    return (y - u->rows_y) / u->row_h;
}

static LRESULT CALLBACK on_message(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
    Ui *u = g_ui;
    if (!u) return DefWindowProcW(w, msg, wp, lp);
    switch (msg) {
    case MSG_GET_STATE: return (LRESULT)u->state;
    case WM_DROPFILES: {
        HDROP hd = (HDROP)wp;
        if (u->state != UI_SCANNING && u->state != UI_WORKING) {
            UINT need = DragQueryFileW(hd, 0, NULL, 0);
            if (need > 0 && need < STARTER_PATH_MAX) {
                wchar_t dropped[STARTER_PATH_MAX];
                if (DragQueryFileW(hd, 0, dropped, STARTER_PATH_MAX)) begin_scan(w, u, dropped);
            }
        }
        DragFinish(hd);
        return 0;
    }
    case MSG_SCAN_DONE:
        if (u->worker) { WaitForSingleObject(u->worker, INFINITE); CloseHandle(u->worker); u->worker = NULL; }
        if (u->close_when_done) { starter_source_close(&u->scan_out); u->is_open = 0; return 0; }
        if (u->scan_status == INPUT_OK) {
            if (u->has_src) starter_source_close(&u->src);
            u->src = u->scan_out; memset(&u->scan_out, 0, sizeof u->scan_out); u->has_src = 1;
            evaluate_plan(w, u);
        } else {
            starter_source_close(&u->scan_out);
            if (u->scan_status == INPUT_CANCELLED) refresh_state(w, u, UI_DROP);
            else show_error(w, u, error_for_input(u->scan_status), 0);
        }
        return 0;
    case MSG_WORK_DONE:
        KillTimer(w, TIMER_PROGRESS);
        if (u->worker) { WaitForSingleObject(u->worker, INFINITE); CloseHandle(u->worker); u->worker = NULL; }
        u->result = u->work_out;
        if (u->close_when_done) { u->is_open = 0; return 0; }
        if (u->result.status == APPLY_OK || u->result.status == APPLY_NEWER_KEPT) refresh_state(w, u, UI_DONE);
        else show_error(w, u, error_for_apply(u->result.status), 0);
        return 0;
    case WM_TIMER:
        if (wp == TIMER_PROGRESS && u->state == UI_WORKING) {
            compose_live(u); InvalidateRect(w, NULL, FALSE);
        }
        return 0;
    case WM_KEYDOWN: {
        int held = (int)((lp >> 30) & 1);
        if (wp == VK_UP && u->row_count > 0) {
            u->selected = (u->selected + u->row_count - 1) % u->row_count;
            InvalidateRect(w, NULL, FALSE);
        } else if (wp == VK_DOWN && u->row_count > 0) {
            u->selected = (u->selected + 1) % u->row_count;
            InvalidateRect(w, NULL, FALSE);
        } else if ((wp == VK_RETURN || wp == 'Z') && !held && u->row_count > 0) {
            trigger_action(w, u, u->row_actions[u->selected]);
        } else if ((wp == VK_ESCAPE || wp == 'X') && !held) {
            if (u->state == UI_SCANNING || u->state == UI_WORKING) trigger_action(w, u, ACT_CANCEL_WORK);
            else if (u->state == UI_CONFIRM) trigger_action(w, u, ACT_BACK_DROP);
            else u->is_open = 0;
        }
        return 0;
    }
    case WM_MOUSEMOVE:
        if (u->last_mouse != (LPARAM)-1 && lp != u->last_mouse) {
            int row = row_at(u, lp);
            if (row >= 0 && row != u->selected) { u->selected = row; InvalidateRect(w, NULL, FALSE); }
        }
        u->last_mouse = lp;
        return 0;
    case WM_LBUTTONDOWN: u->pressed = row_at(u, lp); return 0;
    case WM_LBUTTONUP: {
        int row = u->pressed; u->pressed = -1;
        if (row >= 0 && row_at(u, lp) == row) { u->selected = row; trigger_action(w, u, u->row_actions[row]); }
        return 0;
    }
    case WM_DPICHANGED:
        u->dpi = HIWORD(wp);
        ensure_fonts(u); layout_ui(u); resize_window(w, u, 0);
        return 0;
    case WM_CLOSE:
        if (u->worker) {
            u->close_when_done = 1;
            if (u->state == UI_SCANNING) InterlockedExchange(&u->scan_cancel, 1);
            else InterlockedExchange(&u->prog.cancel, 1);
            compose_live(u); InvalidateRect(w, NULL, FALSE);
            return 0;
        }
        u->is_open = 0;
        return 0;
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: panel_paint(w, draw_panel); return 0;
    }
    return DefWindowProcW(w, msg, wp, lp);
}

static HWND create_starter_window(Ui *u) {
    HINSTANCE inst = GetModuleHandleW(NULL);
    WNDCLASSW wc = {
        .lpfnWndProc = on_message,
        .hInstance = inst,
        .hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW),
        .lpszClassName = L"DiavoStarterWindow"
    };
    RegisterClassW(&wc);
    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN;
    HWND w = CreateWindowExW(WS_EX_ACCEPTFILES, wc.lpszClassName, T(u, STR_WINDOW_TITLE), style,
                             CW_USEDEFAULT, CW_USEDEFAULT, 480, 320, NULL, NULL, inst, NULL);
    if (w) {
        u->dpi = query_dpi(w);
        ensure_fonts(u);
        DragAcceptFiles(w, TRUE);
    }
    return w;
}

int starter_ui_run(const StarterEnv *env, const unsigned char *pkg, size_t pkg_size, const wchar_t *initial_path) {
    Ui *u = calloc(1, sizeof *u);
    if (!u) return 1;
    u->env = *env; u->pkg = pkg; u->pkg_size = pkg_size;
    u->is_open = 1; u->last_mouse = (LPARAM)-1; u->pressed = -1;
    starter_default_target(&u->env, u->target);
    g_ui = u;

    HWND w = create_starter_window(u);
    if (!w) { free(u); g_ui = NULL; return 1; }
    compose_live(u); layout_ui(u); resize_window(w, u, 1);
    ShowWindow(w, SW_SHOW); SetForegroundWindow(w);

    if (initial_path && *initial_path) begin_scan(w, u, initial_path);

    MSG m;
    while (u->is_open && GetMessageW(&m, NULL, 0, 0) > 0) {
        TranslateMessage(&m); DispatchMessageW(&m);
    }
    if (u->worker) {
        InterlockedExchange(&u->scan_cancel, 1);
        InterlockedExchange(&u->prog.cancel, 1);
        WaitForSingleObject(u->worker, 30000);
        CloseHandle(u->worker);
    }
    DestroyWindow(w);
    if (u->has_src) starter_source_close(&u->src);
    free_fonts(u);
    free(u); g_ui = NULL;
    return 0;
}

int starter_ui_preview(const UiPreview *p, void (*on_shown)(HWND w, void *ctx), void *ctx) {
    Ui *u = calloc(1, sizeof *u);
    if (!u) return 0;
    u->env.lang = p->lang;
    u->state = p->state;
    u->error_str = p->error_str;
    u->has_shortcut_note = p->has_shortcut_note;
    u->shortcut_note = p->shortcut_note;
    u->last_mouse = (LPARAM)-1; u->pressed = -1;
    g_ui = u;

    HWND w = create_starter_window(u);
    if (!w) { free(u); g_ui = NULL; return 0; }
    compose_view(u, p->version, p->translated, p->has_saves, p->plan_status, p->target, p->version_folder,
                 p->installed_ver, p->embedded_ver, p->progress_pct, p->phase, p->skipped_count, p->mine_count);
    layout_ui(u); resize_window(w, u, 1);
    ShowWindow(w, SW_SHOW); UpdateWindow(w);
    if (on_shown) on_shown(w, ctx);
    DestroyWindow(w);
    free_fonts(u);
    free(u); g_ui = NULL;
    return 1;
}
