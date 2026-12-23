/* 게임 안의 복사·조합 함수를 찾는 바이트 모양. ??는 아무 값이나. -10과 -03에서 각각 정확히 한 곳이다.
   tools/analyze.py도 이 파일을 읽는다. */
#ifndef PATTERNS_H
#define PATTERNS_H
/* strcpy_s(목적지, 크기, 원본) */
#define PATTERN_STRCPY_S "8B FF 55 8B EC 8B 55 08 56 85 D2 74 11 8B 4D 0C 85 C9 74 0A 8B 75 10 85 F6 75 17 C6 02 00 E8 ?? ?? ?? ?? 6A 16 5E 89 30 E8 ?? ?? ?? ?? 8B C6 5E 5D C3 57 8B FA 2B F2 8A 04 3E 88 07 47 84 C0 74 05"
/* strcat_s(목적지, 크기, 원본) */
#define PATTERN_STRCAT_S "8B FF 55 8B EC 56 8B 75 08 57 85 F6 74 11 8B 4D 0C 85 C9 74 0A 8B 7D 10 85 FF 75 18 C6 06 00 E8 ?? ?? ?? ?? 6A 16 5E 89 30 E8 ?? ?? ?? ?? 5F 8B C6 5E 5D C3 8B D6 80 3A 00 74 06 42 83 E9 01 75 F5"
/* sprintf_s(목적지, 크기, 서식, …) */
#define PATTERN_SPRINTF_S "55 8B EC 83 E4 F8 8B 45 08 8D 4D 14 51 6A 00 FF 75 10 FF 75 0C 50 E8 ?? ?? ?? ?? FF 70 04 FF 30 E8 ?? ?? ?? ?? 83 C9 FF 83 C4 1C 85 C0 0F 48 C1 8B E5 5D C3"
#endif
