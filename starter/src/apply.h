/* 임시 폴더에서 풀어 검증한 뒤 이름을 바꾸어 마무리하고, 실행·바로 가기를 처리한다 */
#ifndef STARTER_APPLY_H
#define STARTER_APPLY_H
#include <windows.h>
#include "plan.h"

typedef enum { PHASE_NONE, PHASE_UNPACK, PHASE_VERIFY, PHASE_TRANSLATE, PHASE_COMMIT } ApplyPhase;
typedef struct {
    volatile LONG64 done_bytes, total_bytes;
    volatile LONG phase;
    volatile LONG cancel;
} StarterProgress;

typedef enum {
    APPLY_OK,
    APPLY_NEWER_KEPT,
    APPLY_CANCELLED,
    APPLY_RUNNING,
    APPLY_NO_SPACE,
    APPLY_FOREIGN_DLL,
    APPLY_BAD_PACKAGE,
    APPLY_FAILED
} ApplyStatus;

typedef struct {
    ApplyStatus status;
    int mine_count;
    int skipped_count;
    wchar_t main_exe[STARTER_PATH_MAX];
    wchar_t launch_exe[STARTER_PATH_MAX];
} ApplyResult;

typedef enum { SHORTCUT_OK, SHORTCUT_FOREIGN_EXISTS, SHORTCUT_FAILED } ShortcutStatus;

ApplyStatus starter_apply(const StarterEnv *env, const StarterSource *src, const StarterPlan *plan,
                          const unsigned char *pkg, size_t pkg_size, StarterProgress *prog, ApplyResult *out);
int starter_launch_game(const wchar_t *exe_path);
ShortcutStatus starter_make_shortcut(const wchar_t *main_exe, const wchar_t *desktop_dir, StarterLang lang);
#endif
