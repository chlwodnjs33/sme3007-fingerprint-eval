# GUI 자원 (FpEval.qrc로 실행 파일 안에 들어간다)

| 파일 | 내용 | 출처 | 라이선스 |
|---|---|---|---|
| `theme.qss` | 화면 스타일시트. `@이름`은 `Theme.cpp`의 디자인 토큰(색·크기)으로 바뀐다 | 팀 직접 작성 | — |
| `fonts/Pretendard-*.otf` | 본문 글꼴 Pretendard 1.3.9 (Regular / SemiBold / Bold) | https://github.com/orioncactus/pretendard (릴리스 v1.3.9의 `public/static`) | SIL Open Font License 1.1 (`fonts/OFL.txt`) |
| `icons/*.svg` | 단색 선 아이콘 19개 (24 × 24, 선 굵기 2). `chevron-up/down`은 스타일시트가 바로 쓰므로 보조 글자색(#5d6673)으로 그렸다 | 팀 직접 작성 (외부 아이콘 라이브러리 사용 안 함) | — |

아이콘은 검은색으로 그려 두고, `Icons::make()`가 그릴 때 원하는 색으로 바꾼다.
상태 아이콘(`ok`, `fail`, `timeout`, `crash`, `mismatch`)은 색과 함께 써서 색만으로 상태를 구분하지 않게 한다.
