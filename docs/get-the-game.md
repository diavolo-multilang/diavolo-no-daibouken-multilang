# 게임 받는 곳 · Where to get the game

이 저장소와 배포 파일에는 게임 본체가 없습니다. 제작진이 다시 나눠 주는 것을 허락하지 않았기 때문입니다. 원래 올라온 곳에서 받아 주세요.

**아래의 업로더(getuploader.com)는 2027년 1월 20일에 문을 닫습니다.** 그 전에 받아 두세요. 새로 받을 수 있는 곳이 확인되면 이 쪽을 고치겠습니다. 알고 있는 곳이 있으면 [Issues](../../../issues/new/choose)에 알려 주세요.

The game itself is not included here, because its makers did not allow others to redistribute it. Please get it from where it was originally uploaded. **The upload site below (getuploader.com) closes on 20 January 2027**, so download it before then. This page will be updated when another place is confirmed.

| 버전 · Version | 받는 곳 · Download | `diavo.exe` MD5 |
|---|---|---|
| **0.16-10** (추천 · recommended) | [getuploader 382](https://u7.getuploader.com/1243448/download/382) | `cdabc2a2644077cfb11c8f7a36435999` |
| 0.16-03 | [getuploader 303](https://u7.getuploader.com/1243448/download/303) | `efe26dc065d4fa7ffe3edbc2142fecb7` |

압축 비밀번호와 자세한 설명은 [디아볼로의 대모험 마이너 갤러리의 안내 글](https://gall.dcinside.com/mgallery/board/view/?id=diavolonodaibouken&no=45)에 있습니다. (The archive password is in that post, in Korean.)

## 원본이 맞는지 확인하기 · Check that it is the original

다른 곳에서 받았다면 꼭 확인하세요. PowerShell에서 게임 폴더로 간 뒤 아래 명령을 치고, 나온 값을 표와 견줍니다. 값이 다르면 누군가 고친 파일입니다.

If you got the game somewhere else, run this in the game folder and compare the result with the table. If it differs, somebody has changed the file.

```powershell
Get-FileHash diavo.exe -Algorithm MD5
```

다른 버전의 값은 [버전 표](versions.tsv)에 있습니다. · Other versions are listed in [versions.tsv](versions.tsv).
