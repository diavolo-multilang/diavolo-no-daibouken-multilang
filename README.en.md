# Diavolo no Daibouken: multi-language translation

[日本語](README.md#日本語) · [한국어](README.md#한국어)

This project adds a language selection to **ディアボロの大冒険 0.16** (Diavolo no Daibouken, "Diavolo's Great Adventure"), a free JoJo's Bizarre Adventure roguelike made by fans. The original Japanese game stays as it is, and you can switch between English, Korean and Japanese while the game is running.

- **We will never make money from this project.** We do not want to cause any trouble over monetization, so nothing is sold, there are no ads, and we do not accept donations. The rights to the game and to the original work belong to their owners.
- Our first goals are a **complete Korean translation, a complete English translation, and a game that is easier to play**.
- If the project becomes popular, we plan to add **Traditional Chinese, Simplified Chinese, Spanish and Russian**.

It is tested with 0.16-03 and 0.16-10. The original `diavo.exe` and `data.dat` are never changed, and they are not in this repository or in the download.

5,315 of the 5,317 lines are in English; the other two are shown in Japanese. The text was made with AI, directly from the Japanese. Names and terms follow the English version of JoJo's Bizarre Adventure: All-Star Battle R, and the [JoJo wiki](https://jojowiki.com/) for names that are not in it. Stands keep their original names (`Killer Queen`, not a changed name). No person has checked every line yet, so please tell us when something reads wrong.

## How to use

1. If you do not have the game yet, get the original 0.16-10 from [where to get the game](docs/get-the-game.md) and unpack it. The download site closes soon.
2. Download the translation zip file from [Releases](../../releases).
3. Put `winmm.dll` and the `diavo_lang` folder from it next to `diavo.exe` of the original Japanese game.
4. Start the game. A window asks for the language the first time. Later, use "Language" on the title menu. During the game, open A → Setup → System → Language, or press F9.

### Updates

From now on, updates happen inside the game. When there is a new translation, the title screen tells you, and "Update now" downloads it, replaces the files and restarts the game. **You do not have to move your save files.** Translations up to 2026.12.4 cannot do this yet, so please copy the files over by hand this one time.

The game connects to the release page of this repository once a day to check. It sends no information about you, and you can turn it off under "Check for updates" in the F9 window. Only files with our signature are installed.

### Only the latest version, or several

- **Only the latest version:** the steps above are all you need. We recommend 0.16-10.
- **Several versions:** make a folder named `versions` in the game folder and put other versions that you have into it, each in its own folder. A window then lets you choose when you start the game. 0.16-03 and 0.16-10 are translated; other versions start in Japanese. 0.15 and older are not tested.

**This repository and its releases never contain the game itself, in any version**, because its makers do not allow others to distribute it. You have to add the files yourself. All known versions are listed in [this table](docs/versions.tsv).

If you put saves of 0.16-03 into 0.16-10 or the other way round, they are converted when the game starts, and the original files are kept.

### Also good to know

It does not work with a `diavo.exe` that was already patched. Moving save files, naming items and removing the translation are explained in the [player guide](docs/README-player-en.txt).

Dungeon names, the title logo and other words drawn into the pictures change too. In English, sound effects such as `ゴゴゴ` keep their original drawing. In Korean you can choose between the Japanese drawings and Korean ones, and between three fonts.

## What is winmm.dll? Is it safe?

It is this project's own program, the part that shows the translation. Windows has a file of the same name that handles sound, but the game loads the one in its own folder first. That is how the game can be translated without changing its files. Sound is passed on to the real Windows file.

**What it does**

- Shows the running game's texts and pictures in the language you chose.
- Converts saves from the other version for this one and keeps the original files in `diavo_lang\saves`.
- Looks once a day at this repository's release page for a new translation. You can switch this off.

**What it does not do**

- It writes no files outside the game folder, does not change the registry and does not start with Windows.
- It does not collect or send personal information. It connects only to GitHub, which sees your IP address, just as when you open a website.
- It does not ask for administrator rights.

**How to check for yourself**

- All of the source code is in [`loader/src`](loader/src).
- GitHub builds `winmm.dll` from the same source and prints its SHA-256 in the [Actions](../../actions) log. Compare it with the value in the release notes and with your own file: `Get-FileHash winmm.dll` in PowerShell shows it.

Malware sometimes also places a DLL with a Windows name next to a program, so an antivirus program may suspect this file by mistake. It is not signed with a paid certificate either. Every release is scanned with Windows Defender first, but we have not been able to check every other antivirus program. If you get a warning, compare the SHA-256 first, and do not use the file if it differs. If it matches and the warning stays, please tell us the name of the antivirus program in [Issues](../../issues/new/choose).

To remove it, delete `winmm.dll` and the `diavo_lang` folder. If versions in your `versions` folder have a `winmm.dll` as well, delete those too.

## Feedback

Please report awkward lines and errors in [Issues](../../issues/new/choose). A screenshot and `diavo_lang\log.txt` help a lot. `log.txt` does not contain folder paths or your user name.

## Fixing the translation

All text is in one file, [`translations/strings.tsv`](translations/strings.tsv). You can edit it on GitHub without installing anything.

1. Open the file and press the pencil button (Edit this file).
2. Find the line with Ctrl+F and change the `en` column. The columns are separated by tab characters, so do not delete the tabs. Leave `id` and `ja` as they are.
3. Press "Commit changes" to make a pull request.

A pull request is checked automatically. If a line is too long for its place or a `%s` is missing, you get a red mark and the reason for each line. Do not save the file with Excel; it changes quotation marks and lines that start with `=`.

The rules for style, length and names are in the [translation guide](docs/translation-guide-en.md) and the [glossary](translations/glossary.tsv).

To see a change in the game first, edit `diavo_lang\en.txt` in your game folder with Notepad and start the game again. Then make the same change in `strings.tsv`.

## Adding another language

A language is one text file in the `diavo_lang` folder. Copy `en.txt` under another name, change `language` and `name` in its first two lines, and translate the lines. It then appears in the F9 window and in the game's "Language" row. Letters that the game cannot draw, such as `é` or `ü`, do not work yet. If you want to add a language to this repository, please open an issue first, because the table needs a new column.

## How it works

The game loads `winmm.dll` from its own folder first. This DLL points the game to the translated lines, adds the "Language" rows, shows the F9 window and the window for naming items, and checks for and installs updates. Sound still goes to the real `winmm.dll` of Windows. If it does not know the `diavo.exe` it finds, it changes nothing and tells you why.

Building and testing are described in [README.md](README.md#만들기와-시험) (in Korean); the commands there are the same for every language.

## License

- Code made in this repository: [Unlicense](LICENSE). Anyone may use, change and share it without conditions.
- The fonts in `assets/`: `hangul.otf` (part of Noto Sans CJK KR), NanumSquare Bold and Gmarket Sans Medium, all under the SIL Open Font License 1.1 (`assets/OFL.txt`)
- The words drawn into the pictures (`translations/pictures/`) use Gmarket Sans, NanumSquare and Bebas Neue, all under the SIL Open Font License 1.1. The Korean sound effects are drawn by a program without a font.
- `loader/third_party/minhook`: MinHook, BSD 2-Clause License
- The game and its Japanese text belong to their authors.
