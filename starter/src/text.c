#include "text.h"
#include <windows.h>

static const wchar_t *const TEXTS[STR_COUNT][STARTER_LANG_COUNT] = {
    [STR_WINDOW_TITLE] = {
        L"디아볼로의 대모험 · 자동 설치 도우미",
        L"ディアボロの大冒険 · 自動導入",
        L"Diavolo no Daibouken · Starter"
    },
    [STR_DROP_TITLE] = {
        L"디아볼로의 대모험 자동 설치 도우미",
        L"ディアボロの大冒険 自動導入ツール",
        L"Diavolo no Daibouken Starter"
    },
    [STR_DROP_BODY] = {
        L"원본 게임의 압축 파일(.zip)이나 풀어 둔 게임 폴더를\n이 창에 끌어다 놓아 주세요.",
        L"元のゲームの圧縮ファイル(.zip)または展開したフォルダーを\nこのウィンドウにドラッグ＆ドロップしてください。",
        L"Drop the original game archive (.zip) or unpacked game folder\nonto this window."
    },
    [STR_DROP_FOOT] = {
        L"놓은 파일은 고치거나 지우지 않습니다   ·   ↑↓ Enter Esc",
        L"置いたファイルは変更も削除もしません   ·   ↑↓ Enter Esc",
        L"Your files are only read, never changed   ·   ↑↓ Enter Esc"
    },
    [STR_PICK_ARCHIVE] = {
        L"압축 파일 고르기…",
        L"圧縮ファイルを選ぶ…",
        L"Choose archive file…"
    },
    [STR_PICK_FOLDER] = {
        L"게임 폴더 고르기…",
        L"ゲームフォルダーを選ぶ…",
        L"Choose game folder…"
    },
    [STR_CLOSE] = {
        L"닫기",
        L"閉じる",
        L"Close"
    },
    [STR_SCAN_TITLE] = {
        L"파일을 살피는 중…",
        L"ファイルを確認中…",
        L"Checking files…"
    },
    [STR_SCAN_BODY] = {
        L"원본 버전이 맞는지 확인하고 있습니다.",
        L"元のバージョンか確かめています。",
        L"Verifying the original game version."
    },
    [STR_CANCEL] = {
        L"취소",
        L"キャンセル",
        L"Cancel"
    },
    [STR_CANCELLING] = {
        L"취소하는 중…",
        L"中止しています…",
        L"Cancelling…"
    },
    [STR_CONFIRM_NOTE_TRANS] = {
        L"원본 게임과 함께 한국어·영어 번역을 넣습니다.",
        L"元のゲームと一緒に多言語翻訳を導入します。",
        L"Will place the game together with the translation."
    },
    [STR_CONFIRM_NOTE_JA_ONLY] = {
        L"알려진 원본이지만 번역되지 않는 버전입니다.\n일본어 그대로 켜집니다.",
        L"確認済みのオリジナル版ですが翻訳対象外です。\n日本語のまま起動します。",
        L"Known original version, not translated.\nIt will run in Japanese."
    },
    [STR_CONFIRM_NOTE_UPDATE] = {
        L"같은 버전이 이미 있습니다.\n게임과 세이브는 그대로 두고 번역만 새로 넣습니다.",
        L"同じバージョンがすでにあります。\nゲームとセーブは残し、翻訳だけ新しくします。",
        L"Same version is already here.\nGame and saves stay untouched; only the translation is updated."
    },
    [STR_CONFIRM_NOTE_NEWER] = {
        L"더 새로운 번역(%ls)이 이미 들어 있어 바꾸지 않습니다.",
        L"より新しい翻訳(%ls)がすでに入っているため、置き換えません。",
        L"A newer translation (%ls) is already there, so nothing will be replaced."
    },
    [STR_CONFIRM_NOTE_VERSIONS] = {
        L"다른 버전이 이미 있어 versions\\%ls 폴더에 더합니다.",
        L"別のバージョンがすでにあるため、versions\\%ls フォルダーに追加します。",
        L"Another version is already here.\nWill add this one under versions\\%ls."
    },
    [STR_CONFIRM_NOTE_VERSIONS_JA] = {
        L"다른 버전이 있어 versions\\%ls 폴더에 더합니다.\n이 버전은 일본어 그대로 켜집니다.",
        L"別のバージョンがあるため versions\\%ls に追加します。\nこの版は日本語のまま起動します。",
        L"Will add under versions\\%ls.\nThis version is not translated and stays in Japanese."
    },
    [STR_CONFIRM_SAVES_KEPT] = {
        L"놓은 쪽의 세이브는 옮기지 않고, 원래 있던 세이브를 그대로 둡니다.",
        L"置いた側のセーブは移さず、今あるセーブをそのまま残します。",
        L"Saves in the dropped folder are not moved; the ones already there stay."
    },
    [STR_CONFIRM_TARGET] = {
        L"넣을 자리: %ls",
        L"導入先: %ls",
        L"Destination: %ls"
    },
    [STR_CONFIRM_SAFE] = {
        L"원본 파일, 기존 세이브, 설정은 건드리지 않습니다.",
        L"元のファイル、既存のセーブ、設定には触れません。",
        L"Original files, existing saves, and settings are never touched."
    },
    [STR_PUT_HERE] = {
        L"여기에 넣기",
        L"ここに入れる",
        L"Put it here"
    },
    [STR_CHOOSE_OTHER_FOLDER] = {
        L"다른 곳 고르기…",
        L"別の場所を選ぶ…",
        L"Choose another folder…"
    },
    [STR_CHOOSE_OTHER_FILE] = {
        L"다른 파일 고르기…",
        L"別のファイルを選ぶ…",
        L"Choose another file…"
    },
    [STR_WORK_TITLE] = {
        L"게임을 준비하는 중…",
        L"ゲームを準備中…",
        L"Preparing the game…"
    },
    [STR_PHASE_UNPACK] = {
        L"게임 파일을 옮기는 중…",
        L"ゲームファイルを展開中…",
        L"Copying game files…"
    },
    [STR_PHASE_VERIFY] = {
        L"파일을 확인하는 중…",
        L"ファイルを検証中…",
        L"Verifying files…"
    },
    [STR_PHASE_TRANSLATE] = {
        L"번역 파일을 넣는 중…",
        L"翻訳ファイルを配置中…",
        L"Adding translation files…"
    },
    [STR_PHASE_COMMIT] = {
        L"마무리하는 중…",
        L"仕上げ中…",
        L"Finishing up…"
    },
    [STR_DONE_TITLE] = {
        L"끝났습니다",
        L"終わりました",
        L"All done"
    },
    [STR_DONE_NEWER_TITLE] = {
        L"이미 더 새로운 번역이 있습니다",
        L"すでに新しい翻訳が入っています",
        L"A newer translation is already here"
    },
    [STR_DONE_BODY_MAIN] = {
        L"%ls 버전을 넣었습니다.\n자리: %ls",
        L"%ls を導入しました。\n場所: %ls",
        L"%ls is ready.\nFolder: %ls"
    },
    [STR_DONE_BODY_VERSIONS] = {
        L"%ls 버전을 versions\\%ls 폴더에 더했습니다.\n자리: %ls",
        L"%ls を versions\\%ls に追加しました。\n場所: %ls",
        L"Added %ls under versions\\%ls.\nFolder: %ls"
    },
    [STR_DONE_BODY_UPDATE] = {
        L"%ls 버전의 번역을 새로 넣었습니다. 세이브와 설정은 그대로입니다.\n자리: %ls",
        L"%ls の翻訳を新しくしました。セーブと設定はそのままです。\n場所: %ls",
        L"Updated the translation for %ls. Saves and settings are untouched.\nFolder: %ls"
    },
    [STR_DONE_BODY_NEWER] = {
        L"이미 더 새로운 번역(%ls)이 있어 아무것도 바꾸지 않았습니다.\n자리: %ls",
        L"より新しい翻訳(%ls)が入っているため、何も変更していません。\n場所: %ls",
        L"A newer translation (%ls) is already present. Nothing was changed.\nFolder: %ls"
    },
    [STR_DONE_NOTE_JA] = {
        L"이 버전은 번역되지 않아 일본어 그대로 켜집니다.",
        L"このバージョンは翻訳対象外のため日本語で起動します。",
        L"This version is not translated and runs in Japanese."
    },
    [STR_DONE_NOTE_MINE] = {
        L"직접 고친 파일은 diavo_lang\\mine 폴더에 남겼습니다.",
        L"自分で直したファイルは diavo_lang\\mine に残しました。",
        L"Files you edited were kept in diavo_lang\\mine."
    },
    [STR_DONE_NOTE_SKIPPED] = {
        L"게임에 필요 없는 파일 %d개는 건너뛰었습니다 (diavo_lang\\starter.log).",
        L"ゲームに不要なファイル %d 件は飛ばしました (diavo_lang\\starter.log)。",
        L"Skipped %d non-game file(s) (see diavo_lang\\starter.log)."
    },
    [STR_START_NOW] = {
        L"지금 켜기",
        L"今すぐ起動",
        L"Start now"
    },
    [STR_MAKE_SHORTCUT] = {
        L"바탕 화면에 바로 가기 만들기",
        L"デスクトップにショートカットを作る",
        L"Make a desktop shortcut"
    },
    [STR_SHORTCUT_MADE] = {
        L"바탕 화면에 바로 가기를 만들었습니다.",
        L"デスクトップにショートカットを作りました。",
        L"Created a desktop shortcut."
    },
    [STR_SHORTCUT_FOREIGN] = {
        L"바탕 화면에 다른 바로 가기가 이미 있어 바꾸지 않았습니다.",
        L"デスクトップに別のショートカットがすでにあるため、置き換えませんでした。",
        L"Another shortcut with that name already exists on the desktop; left untouched."
    },
    [STR_SHORTCUT_FAIL] = {
        L"바탕 화면에 바로 가기를 만들지 못했습니다.",
        L"デスクトップにショートカットを作れませんでした。",
        L"Could not create the desktop shortcut."
    },
    [STR_SHORTCUT_NAME] = {
        L"디아볼로의 대모험",
        L"ディアボロの大冒険",
        L"Diavolo no Daibouken"
    },
    [STR_ERR_TITLE] = {
        L"진행할 수 없습니다",
        L"進められませんでした",
        L"Cannot continue"
    },
    [STR_ERR_NEED_UNPACK] = {
        L"이 압축 파일은 암호가 걸려 있거나 여기서 풀 수 없는 형식입니다.\n먼저 직접 압축을 푼 뒤, 풀린 게임 폴더를 이 창에 끌어다 놓아 주세요.",
        L"この圧縮ファイルは暗号化されているか、ここでは展開できない形式です。\n先に展開してから、ゲームフォルダーをこのウィンドウに置いてください。",
        L"This archive is encrypted or uses a format we cannot unpack here.\nUnpack it first, then drop the game folder onto this window."
    },
    [STR_ERR_BAD_ARCHIVE] = {
        L"압축 파일을 읽을 수 없습니다. 파일이 깨졌거나 올바른 zip 파일이 아닙니다.",
        L"圧縮ファイルを読めませんでした。壊れているか、正しい zip ではありません。",
        L"Could not read this archive. The file may be damaged or not a valid zip."
    },
    [STR_ERR_HOSTILE] = {
        L"안전하지 않은 경로가 들어 있는 압축 파일이라 열지 않았습니다.",
        L"安全でないパスが含まれているため、この圧縮ファイルは開きませんでした。",
        L"Refused this archive because it contains unsafe or duplicate file paths."
    },
    [STR_ERR_TOO_BIG] = {
        L"압축 파일의 크기나 파일 수가 허용 한도를 넘어 열지 않았습니다.",
        L"圧縮ファイルのサイズまたはファイル数が上限を超えているため開きませんでした。",
        L"This archive exceeds the size or file count limit and was refused."
    },
    [STR_ERR_NOT_FOUND] = {
        L"고른 파일이나 폴더를 열 수 없습니다.",
        L"選んだファイルまたはフォルダーを開けませんでした。",
        L"Could not open the selected file or folder."
    },
    [STR_ERR_NO_EXE] = {
        L"diavo.exe를 찾지 못했습니다.\n게임 파일이 들어 있는 압축 파일이나 폴더를 놓아 주세요.",
        L"diavo.exe が見つかりませんでした。\nゲームが入っている圧縮ファイルかフォルダーを置いてください。",
        L"diavo.exe was not found.\nPlease drop the game archive or the game folder."
    },
    [STR_ERR_MULTIPLE_EXES] = {
        L"게임이 여러 개 들어 있는 폴더입니다.\n그중 하나만 골라 이 창에 끌어다 놓아 주세요.",
        L"複数のゲームが入ったフォルダーです。\nそのうち1つだけを選んでこのウィンドウに置いてください。",
        L"This folder holds several games.\nDrop just one of those game folders instead."
    },
    [STR_ERR_MISSING_DATA] = {
        L"data.dat 파일이 없습니다. 게임 파일이 모두 들어 있는 압축 파일이나 폴더를 놓아 주세요.",
        L"data.dat が見つかりません。ゲームファイルがすべて揃ったものを置いてください。",
        L"data.dat is missing. Please drop the complete game archive or folder."
    },
    [STR_ERR_PATCHED_EXE] = {
        L"이미 다른 번역이 들어간 diavo.exe입니다.\n원본(일본어) 게임이 필요합니다. 기존 세이브 파일은 새 폴더로 옮겨 이어 할 수 있습니다.",
        L"すでに別の翻訳が当てられた diavo.exe です。\n元の(日本語の)ゲームが必要です。セーブデータは移して引き継げます。",
        L"This diavo.exe has already been changed by another translation.\nThe original Japanese game is needed. Your save files can be carried over."
    },
    [STR_ERR_SBR_UNSUPPORTED] = {
        L"스틸 볼 런(SBR) 판은 아직 지원하지 않습니다.\n같은 모음집의 diavo-0.16-10 또는 diavo-the-run 폴더를 놓아 주세요.",
        L"スティール・ボール・ラン(SBR)版はまだ対応していません。\n同じコレクションの diavo-0.16-10 または diavo-the-run フォルダーを置いてください。",
        L"The Steel Ball Run (SBR) edition is not supported yet.\nDrop the diavo-0.16-10 or diavo-the-run folder from the collection instead."
    },
    [STR_ERR_UNKNOWN_EXE] = {
        L"알려진 원본 버전과 일치하지 않는 diavo.exe입니다.\n원본 게임 파일인지 확인해 주세요.",
        L"確認済みのオリジナル版と一致しない diavo.exe です。\n元のゲームファイルか確かめてください。",
        L"This diavo.exe does not match a known original version.\nPlease check that it is the original game."
    },
    [STR_ERR_RUNNING] = {
        L"이 폴더에서 게임이 켜져 있습니다.\n게임을 먼저 끈 뒤 다시 해 주세요. 아무것도 바꾸지 않았습니다.",
        L"このフォルダーでゲームが起動しています。\nゲームを閉じてからやり直してください。何も変更していません。",
        L"The game is running from this folder.\nClose it first and try again. Nothing was changed."
    },
    [STR_ERR_NO_SPACE] = {
        L"디스크에 남은 공간이 부족합니다. 공간을 비우거나 다른 드라이브를 골라 주세요.",
        L"ディスクの空き容量が足りません。空きを作るか、別の場所を選んでください。",
        L"Not enough free disk space. Free some space or choose another drive."
    },
    [STR_ERR_DIR_NOT_EMPTY] = {
        L"고른 폴더에 다른 파일이 들어 있습니다.\n빈 폴더나 새 폴더, 또는 기존 게임 폴더를 골라 주세요.",
        L"選んだフォルダーに別のファイルが入っています。\n空のフォルダーか新しいフォルダー、または既存のゲームフォルダーを選んでください。",
        L"This folder already contains other files.\nChoose an empty folder, a new folder, or an existing game folder."
    },
    [STR_ERR_TARGET_INSIDE] = {
        L"넣을 자리가 원본 폴더 안에 있습니다. 다른 폴더를 골라 주세요.",
        L"導入先が元のフォルダーの中にあります。別のフォルダーを選んでください。",
        L"The destination is inside the source folder. Please choose another folder."
    },
    [STR_ERR_TARGET_LONG] = {
        L"고른 폴더의 경로가 너무 깁니다. 더 짧은 자리를 골라 주세요.",
        L"選んだフォルダーのパスが長すぎます。もっと短い場所を選んでください。",
        L"The destination path is too long. Please choose a shorter path."
    },
    [STR_ERR_FOREIGN_DLL] = {
        L"이 폴더에 다른 winmm.dll이 있어 번역을 넣지 못했습니다. 아무것도 바꾸지 않았습니다.",
        L"このフォルダーに別の winmm.dll があるため変更できませんでした。何も変えていません。",
        L"Another winmm.dll is already in this folder. Nothing was changed."
    },
    [STR_ERR_WRITE_FAILED] = {
        L"파일을 쓰거나 옮기지 못했습니다. 만들던 것은 치웠고, 원래 있던 것은 그대로입니다.",
        L"ファイルの書き込みや移動に失敗しました。途中のものは片付け、元の状態のままです。",
        L"Could not write or move files. Temporary files were cleaned up and everything old is untouched."
    },
    [STR_ERR_BAD_PACKAGE] = {
        L"내장된 번역 묶음을 읽지 못했습니다. 도우미 파일이 손상되었을 수 있습니다.",
        L"内蔵された翻訳データを読めませんでした。ファイルが壊れている可能性があります。",
        L"Could not read the embedded translation bundle. This file may be damaged."
    },
    [STR_ERR_CANCELLED] = {
        L"취소했습니다. 아무것도 바꾸지 않았습니다.",
        L"キャンセルしました。何も変更していません。",
        L"Cancelled. Nothing was changed."
    },
    [STR_ERR_LAUNCH_FAILED] = {
        L"게임을 켜지 못했습니다. 폴더에서 diavo.exe를 직접 실행해 주세요.",
        L"ゲームを起動できませんでした。フォルダーの diavo.exe を直接開いてください。",
        L"Could not start the game. Try opening diavo.exe directly from the folder."
    },
    [STR_ERR_DROP_HINT] = {
        L"다른 압축 파일이나 폴더를 이 창에 바로 놓을 수도 있습니다.",
        L"別の圧縮ファイルやフォルダーをそのままここに置くこともできます。",
        L"You can also drop another archive or folder straight onto this window."
    },
    [STR_DIALOG_ZIP_LABEL] = {
        L"압축 파일 (*.zip)",
        L"圧縮ファイル (*.zip)",
        L"Archive files (*.zip)"
    },
    [STR_DIALOG_ALL_LABEL] = {
        L"모든 파일 (*.*)",
        L"すべてのファイル (*.*)",
        L"All files (*.*)"
    },
    [STR_DIALOG_PICK_ARCHIVE] = {
        L"원본 게임 압축 파일 고르기",
        L"元のゲームの圧縮ファイルを選ぶ",
        L"Choose the original game archive"
    },
    [STR_DIALOG_PICK_FOLDER] = {
        L"원본 게임 폴더 고르기",
        L"元のゲームのフォルダーを選ぶ",
        L"Choose the original game folder"
    },
    [STR_DIALOG_PICK_TARGET] = {
        L"게임을 넣을 폴더 고르기",
        L"ゲームを入れるフォルダーを選ぶ",
        L"Choose where to put the game"
    }
};

StarterLang starter_lang_from_win(unsigned short windows_language) {
    int primary = PRIMARYLANGID(windows_language);
    return primary == LANG_KOREAN ? STARTER_KO : primary == LANG_JAPANESE ? STARTER_JA : STARTER_EN;
}

StarterLang starter_lang_from_code(const wchar_t *code, unsigned short fallback_win_lang) {
    if (code && *code) {
        if (!_wcsicmp(code, L"ko")) return STARTER_KO;
        if (!_wcsicmp(code, L"ja")) return STARTER_JA;
        if (!_wcsicmp(code, L"en")) return STARTER_EN;
    }
    return starter_lang_from_win(fallback_win_lang);
}

const wchar_t *starter_text(StarterLang lang, StarterStr id) {
    if (lang < 0 || lang >= STARTER_LANG_COUNT) lang = STARTER_EN;
    if (id < 0 || id >= STR_COUNT) return L"";
    return TEXTS[id][lang];
}
