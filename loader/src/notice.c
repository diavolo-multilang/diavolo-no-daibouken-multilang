#include "notice.h"
#include <windows.h>

enum { KO, JA, EN };
static const wchar_t *const TITLE[] = {L"디아볼로의 대모험", L"ディアボロの大冒険", L"Diavolo no Daibouken"};
static const wchar_t *const TEXT[][3] = {
    [LOADER_OLD_KOREAN_PATCH] = {
        L"이 diavo.exe는 이미 한글 패치가 된 파일이라 언어를 바꿀 수 없습니다.\n\n"
        L"언어를 바꾸려면 원본(일본어) diavo.exe를 이 폴더에 넣어 주세요.\n저장 파일은 버전이 같을 때만 이어집니다. 타이틀 화면 오른쪽 아래의 번호(version 0.16 -10 등)를 확인해 주세요.\n\n지금은 이 파일 그대로 실행합니다.",
        L"この diavo.exe はすでに翻訳パッチが当てられているため、言語を切り替えられません。\n\n"
        L"元の(日本語の) diavo.exe をこのフォルダーに入れてください。\nセーブデータは同じバージョンでのみ使えます。タイトル画面の右下の番号(version 0.16 -10 など)を確かめてください。\n\n今回はこのまま起動します。",
        L"This diavo.exe has already been changed by a translation patch, so the language cannot be switched.\n\n"
        L"Put the original Japanese diavo.exe in this folder.\nSave files only work with the same version. Please check the number at the bottom right of the title screen (such as version 0.16 -10).\n\nThe game will now start as it is."},
    [LOADER_UNKNOWN_EXE] = {
        L"지원하지 않는 diavo.exe라서 언어를 바꿀 수 없습니다. 일본어 그대로 실행합니다.\n\n"
        L"디아볼로의 대모험 0.16 원본에서 쓸 수 있습니다.\n0.16인데도 이 안내가 나오면 diavo_lang 폴더의 log.txt를 보내 주세요.",
        L"対応していない diavo.exe のため、言語を切り替えられません。日本語のまま起動します。\n\n"
        L"ディアボロの大冒険 0.16 のオリジナル版で使えます。\n0.16 なのにこの案内が出る場合は、diavo_lang フォルダーの log.txt をお送りください。",
        L"This diavo.exe is not supported, so the language cannot be switched. The game will start in Japanese.\n\n"
        L"The original version 0.16 is supported.\nIf yours is 0.16, please send us log.txt from the diavo_lang folder."},
    [LOADER_NO_TRANSLATION] = {
        L"번역 파일을 찾지 못해 일본어 그대로 실행합니다.\n\n압축 파일에 든 diavo_lang 폴더를 diavo.exe가 있는 곳에 함께 넣어 주세요.",
        L"翻訳ファイルが見つからないため、日本語のまま起動します。\n\nダウンロードした diavo_lang フォルダーを diavo.exe と同じ場所に入れてください。",
        L"No translation files were found, so the game will start in Japanese.\n\nPut the diavo_lang folder from the download next to diavo.exe."},
};
static int language(unsigned short windows_language) {
    int primary = PRIMARYLANGID(windows_language);
    return primary == LANG_KOREAN ? KO : primary == LANG_JAPANESE ? JA : EN;
}
const wchar_t *notice_text(LoaderStatus status, unsigned short windows_language) { return TEXT[status][language(windows_language)]; }
const wchar_t *notice_title(unsigned short windows_language) { return TITLE[language(windows_language)]; }
