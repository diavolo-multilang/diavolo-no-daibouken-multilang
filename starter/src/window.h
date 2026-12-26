/* 자동 설치 도우미의 파란 창 UI (loader/src/panel.h의 모양을 그대로 따른다) */
#ifndef STARTER_UI_H
#define STARTER_UI_H
#include <windows.h>
#include "apply.h"

typedef enum { UI_DROP, UI_SCANNING, UI_CONFIRM, UI_WORKING, UI_DONE, UI_ERROR } UiState;

int starter_ui_run(const StarterEnv *env, const unsigned char *pkg, size_t pkg_size, const wchar_t *initial_path);

typedef struct {
    UiState state;
    StarterLang lang;
    const wchar_t *version;
    int translated;
    int has_saves;
    PlanStatus plan_status;
    const wchar_t *target;
    const wchar_t *version_folder;
    const wchar_t *installed_ver;
    const wchar_t *embedded_ver;
    int progress_pct;
    ApplyPhase phase;
    int skipped_count;
    int mine_count;
    ShortcutStatus shortcut_note;
    int has_shortcut_note;
    StarterStr error_str;
} UiPreview;

const wchar_t *starter_ui_font_face(StarterLang lang);
void starter_format_confirm_body(StarterLang lang, PlanStatus ps, int translated, int has_saves,
                                 const wchar_t *target, const wchar_t *ver_folder, const wchar_t *inst_ver,
                                 wchar_t *out, size_t cap);
int starter_ui_preview(const UiPreview *p, void (*on_shown)(HWND w, void *ctx), void *ctx);
#endif
