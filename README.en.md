# English guide: fixing the translation and adding languages

[日本語](README.md#日本語) · [한국어](README.md#한국어) · [English](README.md#english)

What this project is, how to install it, what has changed and what comes next are on the [front page](README.md#english).

## What is winmm.dll? Is it safe?

See the section with this name on the [front page](README.md#english).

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

Building and testing are described in [CONTRIBUTING.md](CONTRIBUTING.md#만들기와-시험) (in Korean); the commands there are the same for every language.
