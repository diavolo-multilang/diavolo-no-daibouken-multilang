Diavolo no Daibouken 0.16 - language selection (translation {translation} / loader {loader})

Play the original Japanese game in English, Korean or Japanese, and switch while the game is running.
The game itself is not included. You need the original 0.16. Tested with 0.16-03, 0.16-10 and 0.16-12 (The Run).
Tested on Windows 10 (Korean edition). It may not start on older versions of Windows.

The English text was made with AI, directly from the Japanese. No person has checked every line yet.
If a line looks wrong or awkward, please tell us. The address is under "Feedback" below.


== Install
The game itself is not included. If you do not have it, see where to get it:
  https://github.com/diavolo-multilang/diavolo-no-daibouken-multilang/blob/master/docs/get-the-game.md

1. Open the folder of the original (Japanese) game. That is where diavo.exe is.
2. Put winmm.dll and the diavo_lang folder from this zip file next to diavo.exe.
3. Run diavo.exe. You do not need to install fonts or change any Windows settings.
The first time, a window asks for the language. Choose with the up and down keys and press Enter.
It does not ask again. You can also turn off "Check for updates" there.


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
(01.dat, 01n.dat, 01e.dat and so on). Saves of 0.16-03 and 0.16-10 are not alike, but if you put one into
the other version and start the game, it converts them and tells you. The files as they were before are kept in
diavo_lang\saves, sorted by date. Saves of 0.16-12 (The Run) are laid out differently from those of 0.16-03 and
0.16-10 and cannot be converted. If you put them into each other's game, the files of a slot from the other
version are moved to diavo_lang\saves at start and you are told; the game shows that slot as empty.
If it says they could not be handled, do not load that slot: close the game, clear the read-only mark or close
whatever has the file open, and start again. Saves of any other
version (0.15 and so on) cannot be converted either. Do not put them in: items and enemies can get mixed up.


== Updating
When there is a new translation, the title screen tells you. "Update now" downloads it, replaces the files and
restarts the game. Saves and settings are not touched, so there is nothing to move. After "Later" it does not ask
again that day. "Check now" in the F9 window checks at any time. If you update in a dungeon, the new translation
starts the next time you run the game.
- It only connects to our release page on GitHub, once a day at most, and sends no information about you.
  As with any web site, GitHub can see the IP address that connects.
- To turn it off, set "Check for updates" to "Off" in the F9 window. Then it connects only when you choose "Check now".
- Only files signed by us are installed. If something interrupts the update, everything goes back to how it was.
- Translation files that you edited are moved to diavo_lang\mine. To keep using one, put it in diavo_lang under
  another name, such as my-en.txt, and change "English" on its second line to something else.
Translations up to 2026.12.4 cannot do this. Just this once, copy winmm.dll and the diavo_lang folder from the new
zip file over the old ones. Your chosen language is kept. An en.txt that you edited is overwritten, so copy it first.


== Choosing another version
Make a folder named versions in the game folder and put other versions that you have into it, each in its own folder.
A window then lets you choose when you start the game.
  <game folder>\diavo.exe, winmm.dll, diavo_lang
  <game folder>\versions\0.15\diavo.exe, data.dat ...
- We do not hand out the game itself. Its makers do not allow others to distribute it.
- 0.16-03, 0.16-10 and 0.16-12 (The Run) are translated. Other versions start in Japanese. 0.15 and older are not tested.
- Each version keeps its saves in its own folder. The chosen language is shared.
- winmm.dll is copied into the folder of the version you start. If another winmm.dll is already there, it is left alone.


== Removing
Delete winmm.dll and the diavo_lang folder and the game is as it was. The original files are never changed.
If you started versions from the versions folder, delete winmm.dll there too.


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
