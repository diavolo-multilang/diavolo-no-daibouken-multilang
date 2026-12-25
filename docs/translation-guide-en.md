# Translation guide (English)

Rules for changing the English text in `translations/strings.tsv`. How to send a change is described in [README.en.md](../README.en.md#fixing-the-translation). The guide for the Korean text is [translation-guide.md](translation-guide.md).

## 1. Reading the table

One row is one line of text in the game. The rows are in the same order as in the program, so a conversation is usually on neighboring rows. The game draws every line separately, so one sentence is often split over two or three rows.

| Column | Meaning |
|---|---|
| `id` | Number of the line. Use it when you talk about a line. Do not change it. |
| `ja` | The Japanese original. The loader finds the text in the game with it. Do not change it. |
| `ko`, `en` | The translations. A line break is written as `\n`. |
| `limit` | Size of the space for the line, in bytes. Empty means there is no fixed size. |
| `kind` | Kind of the line, see below. |
| `status` | State of the Korean text only. |
| `note` | Notes for translators. |

There are four kinds.

- `text`: an ordinary line.
- `data`: text from the data file or text that is encrypted in the program: colors of unidentified DISCs, Dangerous Things, suggested names, causes of death, titles (Secret Factor) and results. Save files keep it in Japanese; only the screen changes. The game tells some things apart only by name, so two of these must never have the same translation.
- `push`: the same word is also used for something else. It is translated only where it is used as text.
- `never`: the game compares it or uses it as a file name. Translating it would break the game, so it stays empty.

## 2. Length and width

There are two separate limits. `python tools/check.py` checks both.

- **Bytes.** A letter is 1 byte. One byte of `limit` is used by the end mark, so `limit` 40 means 39 letters.
- **Pixels.** The letters have different widths, so the checker adds up the real widths. `translations/screen.tsv` says where a line is drawn, in which font, and how many pixels there are. A line that is not in that file is treated as a name (`limit` 20 or 30) or as a message.

| Place | Letters that fit, roughly |
|---|---|
| Message | 39 |
| Item description | 42 |
| Ability line | 38 |
| Menu entry | 11 |
| Item command | 6 |
| Item name (`limit` 30) | 29 |
| Enemy name (`limit` 20) | 19 |

Names are put into lines with `%s`. If the result is too long, the loader shortens the name with `...`. The longest item name is 29 letters, the longest enemy name 19, and the longest color name 13.

## 3. What must stay the same

- **The meaning.** Leave nothing out, add nothing, and do not tone anything down. Strong language stays as strong as in the original. If you have to shorten a line, keep what it says.
- `%s`, `%d`, `%3d` and so on: the same ones, in the same order as in the original.
- Write a percent sign as `％` (full-width). The game reads a normal `%` as one of the marks above.
- Spaces at the start of a line keep it in its place. Keep them. One full-width space in the original is two normal spaces in English.

## 4. Characters

Use only the letters, digits and marks on an English keyboard, except the backslash, which the game shows as `¥`. The game cannot draw `é`, `ü` or curly quotes. `★ ☆ ♪ ※ ← → ○` from the original may stay.

| Original | English |
|---|---|
| `「 」` | `" "` |
| `『 』` | `' '` |
| `【 】` | `[ ]` |
| `…` `……` | `...` |
| `ｱﾊﾞｯｷｵ「…」` | `Abbacchio: "..."` |

A quotation that continues on the next row is closed on its last row only.

## 5. Style

- **Messages**: past tense, with a period. `You recovered HP!`, `The curse on the DISC was lifted!` If the sentence goes on in the next row, that row starts with a small letter.
- **Descriptions of items and abilities**: present tense, no period at the end. `Restores 50 fullness`, `Stops time for 5 turns`
- **Enemy list**: `- ` at the start and a period at the end. `- Fires gasoline bullets.`
- **Causes of death**: words that fit after "Died": `bitten by Nukesaku`. The game shows `Died bitten by Nukesaku`. The death list also puts a number in front, so there is less space.
- **Names of items, traps, places and titles**: every important word starts with a capital letter.
- **Shouts** are stretched by repeating letters: `Dieeeeeeeeee!!`
- Use `!` and `?` where the original has them. A shout that the original stretches with `ッ` or `―` may end with `!` too.
- **Characters who speak in katakana** (the Pistols, Marilyn Manson) speak in capital letters: `LET'S MEET AGAIN!`
- Translate the meaning, not the order of the Japanese words. Never leave out numbers or conditions in a description.

## 6. Names and terms

Use the names in `translations/glossary.tsv`. The `source` column says where they come from.

- `ASBR`: the English version of JoJo's Bizarre Adventure: All-Star Battle R. It comes first. Stands keep the names of the original work (`Killer Queen`, `Sticky Fingers`), not the changed names of some English versions.
- `관례`: not in ASBR; the spelling most readers use. For names, that is usually the title of the page in the [JoJo wiki](https://jojowiki.com/).
- `게임`: only in this game.

If a line has to differ from the glossary, write the reason in `note`, starting with `term:`. Otherwise the checker reports it. If you change a term, change the glossary and every line that uses it.

- A DISC of a Stand is `Star Platinum DISC`. A person's Memory DISC is `Josuke's DISC`.
- Write `Echoes Act 3`, `Tusk Act 4`.

| Original | English | Original | English |
|---|---|---|---|
| 体力 | HP | 最大体力 | max HP |
| 満腹度 | fullness | 精神力 | spirit |
| 攻撃力 | attack | 防御力 | defense |
| 修正値 | + value | 経験値 | EXP |
| 装備DISC | equip DISC | 記憶DISC | Memory DISC |
| 発動 | invoke, `[Invoke]` | 合成 | fuse, fusion |
| 会心の一撃 | critical hit | 痛恨の一撃 | devastating blow |
| 罠 | trap | 識別 | identify |
| 仲間 | ally | 幹部 | capo |
| モンスターハウス | monster house | 倉庫 | storage |
| ヤバイもの | Dangerous Thing | ビン | jar |
| 共鳴 | resonance | 再起不能 | retired |
| 究極生命体 | Ultimate Thing | 漆黒 | pitch-black |

Where there is no room for "enemy", "foe" is fine.

## 7. How the characters talk

| Character | Manner |
|---|---|
| Tonio | very polite |
| Yo-Yo Ma | a servant: `As you wish, sir.`, `Masterrrrrr!` |
| Rohan | blunt and sure of himself |
| Speedwagon | rough but warm: `Nice to meet ya!`, `ain't` |
| Will A. Zeppeli | an old gentleman: `young Diavolo`, `my boy` |
| Pesci | calls Prosciutto `Bro`; whines before he grows |
| Doppio | nervous and very polite to the boss |
| Cheap Trick | whispers and teases: `'Kay!`, `Okay?` |
| Echoes Act 3 | short, blunt phrases: `3 FREEZE!!` |

For everyone else, follow the lines before and after.

## 8. Checking

```
python tools/check.py                numbers of errors and notices
python tools/check.py --list term    the lines behind one notice
```

The download cannot be built while there is even one error. Notices are for you to judge.

| Name | | Meaning |
|---|---|---|
| `too-long` | error | More bytes than `limit` allows. |
| `too-wide` | error | Wider than the space on the screen. |
| `format` | error | `%s`, `%d` and so on differ from the original. |
| `character` | error | A letter that the game cannot draw, or that English does not use. |
| `same-name` | error | Two things the game tells apart by name have the same name. |
| `picture` | error | The words in a picture differ from the table. See section 9. |
| `may-overflow` | notice | With a long name in it, the name will be shortened. |
| `term` | notice | Differs from the glossary. |

To see a change in the game right away, edit `diavo_lang\en.txt` with Notepad and start the game again. That file is made from `strings.tsv`, so copy your change into the table as well.

## 9. Words in pictures

Dungeon names, the floor number, the title logo, the lines on the result screen and the shouts in battle are pictures, not text. They are in a separate table, `translations/pictures.tsv`.

- One row is one area of a picture. `/` marks a line break.
- `kind` is `text` for words, `effect` for sound effects, and `voice` for the shouts and laughs in speech balloons.
- If `en` is empty, a `text` row uses the translation of the same Japanese text in `strings.tsv` (that is how dungeon names work), and an `effect` row keeps the original drawing.
- The shapes of the letters are the PNG files in `translations/pictures/en/`. When the words change, the picture has to be drawn again; the check reports `picture` until then.
- To draw one again, run `python tools/lettering.py name-iron-prison` with its `id`. This needs Pillow and three fonts: Gmarket Sans, NanumSquare and Bebas Neue.
- If you cannot draw it, just send the words. A `picture` error is fine; we will draw the picture.
- Sound effects (`ゴゴゴ`, `ドドド`) keep the original drawing in English, so their `en` column is empty. `tools/effects.py` can only draw Hangul. If you would like English ones, please open an issue first.
