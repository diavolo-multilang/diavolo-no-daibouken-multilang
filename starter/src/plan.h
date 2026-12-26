/* 넣을 자리 결정, 실행 중 게임 확인, 여유 공간·기존 번역·versions 규칙 계산 */
#ifndef STARTER_PLAN_H
#define STARTER_PLAN_H
#include <windows.h>
#include "archive.h"
#include "text.h"

typedef struct {
    wchar_t primary_default[STARTER_PATH_MAX];    /* 기본 C:\Games\Diavolo */
    wchar_t fallback_default[STARTER_PATH_MAX];   /* 기본 %USERPROFILE%\Games\Diavolo */
    wchar_t desktop_dir[STARTER_PATH_MAX];
    StarterLang lang;
    /* 단위 시험용 주입 (NULL이면 실제 Win32 호출) */
    int (*can_use_dir)(const wchar_t *path);
    int (*free_space)(const wchar_t *path, unsigned long long *out_bytes);
    int (*is_running)(const wchar_t *target_dir);
} StarterEnv;

typedef enum {
    PLAN_NEW_MAIN,           /* target이 없거나 비어 있음 → target에 게임 + 번역 */
    PLAN_ADD_VERSION,        /* target에 다른 버전 있음 → target\versions\<ver>에 추가 */
    PLAN_UPDATE_TRANS,       /* 같은 버전이 이미 있음 → 게임 그대로, 번역만 */
    PLAN_NEWER_INSTALLED,    /* 같은 버전이고 더 새 번역이 이미 있음 → 바꾸지 않음 */
    PLAN_RUNNING,            /* target에서 게임이 켜져 있음 */
    PLAN_NO_SPACE,           /* 디스크 여유 공간 부족 */
    PLAN_DIR_NOT_EMPTY,      /* target에 diavo.exe가 없는데 다른 파일이 있음 */
    PLAN_TARGET_INSIDE,      /* target이 입력 폴더 안에 있음 */
    PLAN_TARGET_LONG,        /* target 경로가 너무 김 */
    PLAN_FOREIGN_DLL,        /* target에 우리 것이 아닌 winmm.dll이 있음 */
    PLAN_BAD_PACKAGE         /* 내장 번역 묶음이 잘못됨 */
} PlanStatus;

typedef struct {
    PlanStatus status;
    wchar_t main_dir[STARTER_PATH_MAX];           /* 끝 \ 없음 */
    wchar_t install_dir[STARTER_PATH_MAX];        /* 실제 게임 폴더 */
    wchar_t version_folder[128];                  /* PLAN_ADD_VERSION일 때 versions 아래 이름 */
    wchar_t main_exe[STARTER_PATH_MAX];           /* main_dir\<root_exe> (바로 가기 대상) */
    wchar_t launch_exe[STARTER_PATH_MAX];         /* install_dir\<exe_name> (지금 켜기 대상) */
    wchar_t installed_ver[24];
    wchar_t embedded_ver[24];
    int skip_translation;                         /* target에 같거나 더 새 번역이 있어 install_zip 생략 */
    int target_was_empty_dir;                     /* target이 빈 폴더로 이미 있었는지 */
    unsigned long long needed_bytes;
    unsigned long long free_bytes;
} StarterPlan;

void starter_env_default(StarterEnv *env);
void starter_default_target(const StarterEnv *env, wchar_t out[STARTER_PATH_MAX]);
int  starter_running_in(const wchar_t *target_dir);
int  starter_is_our_dll(const wchar_t *dll_path); /* 1: 우리 winmm.dll, 0: 남의 것, -1: 없음 */
int  starter_package_info(const unsigned char *pkg, size_t size, wchar_t ver[24], unsigned long long *unpacked_bytes);
void starter_plan(const StarterEnv *env, const StarterSource *src, const wchar_t *target,
                  const unsigned char *pkg, size_t pkg_size, StarterPlan *out);
#endif
