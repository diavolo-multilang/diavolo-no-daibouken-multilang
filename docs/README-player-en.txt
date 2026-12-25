Diavolo no Daibouken 0.16 - language selection (translation {translation} / loader {loader})

Play the original Japanese game in English, Korean or Japanese, and switch while the game is running.
The game itself is not included. You need the original 0.16. Tested with 0.16-03 and 0.16-10.
Tested on Windows 10 (Korean edition). It may not start on older versions of Windows.

The English text was made with AI, directly from the Japanese. No person has checked every line yet.
If a line looks wrong or awkward, please tell us. The address is under "Feedback" below.


== Install
1. Open the folder of the original (Japanese) game. That is where diavo.exe is.
2. Put winmm.dll and the diavo_lang folder from this zip file next to diavo.exe.
3. Run diavo.exe. You do not need to install fonts or change any Windows settings.
The game starts in the language of your Windows if there is a translation for it, and in English if there is not.


== Changing the language
On the title menu, the fourth line is "Language". Each press of the confirm key (Z) switches to the next language.
During the game, open A -> Setup -> System. "Language" is the last line there and works the same way.
F9 opens the language window at any time. Choose with the up and down keys and press Enter.
It also shows the version of each translation. Your choice is kept the next time you start the game.


== Naming items
When you choose "Name" for an item, a window opens. Just type, up to 20 letters.
Press Esc if you want to use the game's own letter grid. "Type it", the first item of the grid, opens the window again.


== If you used a game that was already patched
A patched diavo.exe cannot be used with this. Please prepare the original game in a new folder.
You can copy your save files and continue: 00.dat, and the .dat files whose names start with 01, 02 or 03
(01.dat, 01n.dat, 01e.dat and so on). Save files only work between games of the same version.
The version is at the bottom right of the title screen, for example "version 0.16 -10".
In a different version, items and enemies get mixed up, and once you save, there is no way back. Keep a copy.


== Updating
Copy winmm.dll and the diavo_lang folder from the new zip file over the old ones. Your chosen language is kept.
If you edited en.txt yourself, it is overwritten too. First copy it under another name, such as my-en.txt,
and change "English" on its second line to something else. Then you can choose it separately.


== Removing
Delete winmm.dll and the diavo_lang folder and the game is as it was. The original files are never changed.


== Fixing the translation
Edit en.txt in the diavo_lang folder with Notepad and start the game again. The top of the file explains how.
A line with a mistake is shown in Japanese, and its line number is written to log.txt.


== Feedback
Tell us about awkward lines and errors here. A screenshot and log.txt from the diavo_lang folder help a lot.
https://github.com/diavolo-multilang/diavolo-no-daibouken-multilang/issues
log.txt does not contain folder paths or your user name.


== Good to know
- Dungeon names, the title logo and the lines on the result screen are pictures, and they change too.
  Sound effects (ゴゴゴ and so on) stay in Japanese. Only Korean has its own drawings of them, and a choice of fonts.
- When you press F6 or are defeated, the game writes your equipment to disc.txt. In English, Notepad can read it.
- Puzzle files (.btq) for B.T.'s Puzzles go in the 問題 folder.
  On an English Windows, the original game alone keeps them in a folder named –â‘è. Move them to 問題 if you need them.
- To confirm that you give up an adventure, press the ` key, left of the number 1. On a Japanese keyboard it is the @ key.
- Network mode has not been tested.
- winmm.dll is loaded before the Windows file of the same name. It replaces the text and passes sound on to the Windows file.
  Antivirus software may be suspicious of this. Do not use the file if its SHA-256 differs from the one on the download page.


== Included
- Fonts for Korean: part of Noto Sans CJK KR, NanumSquare Bold, Gmarket Sans Medium.
  All under the SIL Open Font License 1.1 (LICENSE-font.txt)
- MinHook: BSD 2-Clause License (LICENSE-MinHook.txt)
