# ReflecMenu

리플렉비트 기체(Windows XP Embedded, 32bit)에서 **터치패널로 게임 버전을 골라 실행**하는 런처입니다.
게임이 끝나면 메뉴로 돌아옵니다.

A touch-panel launcher for the Reflec Beat cabinet (Windows XP Embedded). Pick a game version on the
panel; when the game exits, the menu comes back.

## 사용법

```
ReflecMenu.exe [games.ini] [--windowed] [--size WxH] [--timeout N] [--setup] [--touch-debug]
```

- `games.ini`를 생략하면 **exe와 같은 폴더의 `games.ini`**를 읽습니다. 예전처럼 `ReflecMenu.exe games.ini`도 그대로 동작합니다.
- 한 화면에 게임 하나가 나옵니다(타이틀 이미지 + `GAME START`). 좌우 버튼이나 스와이프로 넘기고, `GAME START`를 눌렀다 떼면 실행됩니다.
  화면이 세로로 길면 세로 배치로 그립니다(기준 해상도 1920×1080 / 1080×1920).
- 처음에는 **마지막으로 플레이한 게임**이 나옵니다. 런처를 켠 직후의 첫 메뉴에서만, 아무것도 안 만지면 대기 시간 뒤 그 게임이 실행됩니다. 화면을 만지면 자동 시작은 취소됩니다.
- **설정 화면**: 오른쪽 위 버튼을 1.5초 길게 누르거나 `F2`, 또는 `--setup`. 게임 경로·순서·타이틀 이미지·게임 화면 회전, 자동 시작 on/off와 대기 시간, 메뉴 화면 회전·터치 회전·배경을 바꾸고 저장하면 `games.ini`를 다시 씁니다(이전 파일은 `games.ini.bak`).
  파일 찾아보기와 이름 입력은 마우스/키보드가 필요합니다(터치패널은 Windows 마우스가 아님).
- 터치패널과 마우스를 함께 쓸 수 있습니다. 손가락이 패널에 닿아 있는 동안은 터치가 우선이고, 마우스를 움직이면 커서가 나타납니다.
- 키보드: `←/→` 넘기기, `Enter`/`Space` 실행, `1`~`9` 바로 실행, `F2` 설정, `Esc` 런처 종료.
- `--windowed`: 창으로 실행 (PC에서 확인용, 기본 1280×720). `--size 1920x1080`처럼 창 크기 지정. `--timeout N`: 자동 시작 초 변경(0 = 끔).
- 창 모드는 설정 화면의 "창 모드"(INI `windowed=1`, `window_size=1280x720`)로 켜 둘 수도 있습니다. 저장하면 바로 창이 바뀝니다. 기체에서는 꺼 두세요.
- `--touch-debug`: 터치 좌표, 패킷 수, 화면 방향을 화면에 표시합니다 (기체에서 터치 방향 맞출 때).
- 실행 기록은 exe 폴더의 `ReflecMenu.log`, 마지막으로 플레이한 게임은 ini 폴더의 `ReflecMenu.state`에 남습니다.

## games.ini

```ini
[ReflecMenu]
auto_start=1
timeout=5
orientation=0
touch_rotate=0
background=test.bmp
desktop_item=바탕화면

[ReflecBeat Limelight]
launch=D:\LBR-2012082900\contents\gamestart.bat
image=art\limelight.png

[ReflecBeat Colette]
launch=D:\MBR-2014011600\contents\gamestart.bat

[ReflecBeat Groovin'!!]
launch=D:\MBR-2015102100\contents\gamestart.bat

[ReflecBeat Volzza]
launch=D:\MBR-2016100400\contents\gamestart.bat
```

- 게임마다 `[이름]` 섹션과 `launch=` 경로를 적습니다. 적은 순서대로 표시됩니다.
- 게임 섹션의 선택 키: `image=` 타이틀 이미지(BMP/PNG/JPEG, 없거나 못 읽으면 이름을 글자로 표시),
  `orientation=` 게임 실행 중 화면 방향(아래 `orientation`과 같은 값, spice2x `-autoorientation`을 쓰면 비워 둠).
- `[ReflecMenu]` 섹션은 선택 사항입니다.

| 키 | 기본값 | 설명 |
|---|---|---|
| `auto_start` | `1` | 첫 메뉴에서 자동 시작 (`0`/`1`) |
| `timeout` | `5` | 자동 시작 대기 초. `0` = 끔 |
| `orientation` | (빈값) | 메뉴 화면 방향. spice2x `-autoorientation`과 같은 값: `0` 세로, `1` 세로 반전, `2` 가로, `3` 가로 반전. 빈값이면 건드리지 않음 |
| `touch_rotate` | `0` | 터치 좌표 회전(시계방향 `0/90/180/270`). 화면과 터치가 어긋날 때 `--touch-debug`로 보면서 맞춤 |
| `background` | (빈값) | 배경 이미지(BMP/PNG/JPEG). 빈값이면 ini 옆 `test.bmp`. 화면을 꽉 채우고 넘치는 부분은 잘림 |
| `font` | (빈값) | 폰트 파일. 빈값이면 Windows 폰트 폴더에서 한글(맑은 고딕/굴림/바탕) + 일본어(MS Gothic) 폰트를 찾아 씀 |
| `font_size` | `60` | 호환용 (글자 크기는 화면 배율로 정해짐) |
| `com_port`, `baud_rate` | `COM1`, `38400` | 터치패널 포트 |
| `desktop_item` | (빈값) | 값이 있으면 그 이름의 "바탕화면으로" 카드를 마지막 페이지로 추가. 탐색기가 꺼져 있으면 켜고 런처를 종료 |
| `windowed`, `window_size` | `0`, `1280x720` | 창 모드와 창 크기 (PC 테스트용). 창 모드에서는 화면 회전을 하지 않음 |

- 상대경로는 ini 폴더 기준입니다.
- **UTF-8로 저장하세요** (BOM 있어도 됨). 일본어 XPE 기체에서도 한글 이름이 깨지지 않습니다. 메모장의 "유니코드"(UTF-16)도 읽습니다.
- 한글을 표시하려면 기체에 한글 폰트가 있어야 합니다. **기체 기본 XPE에는 한글 폰트가 없습니다**(Arial, MS Gothic뿐) → 한글 TTF를 복사하고 `font=`로 지정하세요. 한글 폰트가 없으면 설정 화면은 영어로 나옵니다.

## spice2x와 함께 쓰기

런처는 게임을 띄우기 직전에 터치패널(COM1)을 닫습니다. 게임이 패널을 직접 읽도록 spice2x는 `-devicehookdisable`로 실행합니다.
게임 화면 방향은 spice2x가 맡고, 게임이 끝나면 spice2x가 원래대로 되돌립니다.

```bat
@echo off
cd /d %~dp0
if not exist dev\nvram mkdir dev\nvram
if not exist dev\raw mkdir dev\raw
spice.exe -cmdoverride -devicehookdisable -autoorientation 1 reflecbeat.dll
```

## 빌드

MinGW-w64 i686(msvcrt) + CMake + Ninja. 결과물은 정적 링크된 32bit exe 하나입니다.

### 준비 (처음 한 번)

1. Windows 10/11 x64 PC에 [MSYS2](https://www.msys2.org/)를 설치합니다 (기본 `C:\msys64`).
2. MSYS2 셸(`C:\msys64\msys2.exe`)에서 패키지를 설치합니다.

   ```sh
   pacman -Syuu    # 셸이 닫히면 다시 열고 한 번 더
   pacman -S --needed mingw-w64-i686-gcc mingw-w64-i686-ninja mingw-w64-ucrt-x86_64-cmake
   ```

   | 패키지 | 내용 |
   |---|---|
   | `mingw-w64-i686-gcc` | 32bit GCC(검증: 16.2.0)와 `objdump` → `C:\msys64\mingw32\bin` |
   | `mingw-w64-i686-ninja` | Ninja → `C:\msys64\mingw32\bin` |
   | `mingw-w64-ucrt-x86_64-cmake` | CMake 3.20 이상(검증: 4.5.1) → `C:\msys64\ucrt64\bin`. MSYS2에는 32bit용 cmake 패키지가 없어 64bit cmake를 씁니다 |

3. 확인: `C:\msys64\mingw32\bin\g++ -dumpmachine` → `i686-w64-mingw32`.

### 빌드 (명령 프롬프트)

```bat
set MSYS2=C:\msys64
set CMAKE=%MSYS2%\ucrt64\bin\cmake.exe
set PATH=%MSYS2%\mingw32\bin;%PATH%
%CMAKE% -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=gcc -DCMAKE_CXX_COMPILER=g++
%CMAKE% --build build
%MSYS2%\ucrt64\bin\ctest.exe --test-dir build
%CMAKE% --install build --strip
```

`cmake --install`은 기체에 복사할 파일만 `dist/`에 모읍니다 (`--prefix <폴더>`로 다른 곳 지정 가능).

| 파일 | 내용 |
|---|---|
| `ReflecMenu.exe` | 런처 (`--strip`으로 디버그 심볼 제거) |
| `games.ini` | 기체용 예시 설정 (`assets/games.ini`) |
| `test.bmp` | 기본 배경 (`assets/test.bmp`) |

`dist/` 폴더 내용을 기체의 같은 폴더(예: `D:\`)에 그대로 복사하면 됩니다.

- 컴파일러의 `bin` 폴더(`C:\msys64\mingw32\bin`)가 `PATH`에 있어야 합니다. 없으면 gcc가 메시지 없이 실패합니다.
- `build/` 폴더는 PC마다 새로 만드세요 (컴파일러 경로가 캐시에 저장됨).
- XP에서 실행되는지 import 목록으로 확인합니다: `objdump -p build/ReflecMenu.exe`.
  `src/xp_compat.cpp`가 정적 링크된 winpthreads의 Vista/Win7 전용 import 세 개(`GetTickCount64`, `Get*GroupAffinity`)를 대신합니다.
- Visual Studio 2019 이후 버전은 XP용 exe를 만들 수 없습니다.

## 라이선스

배경 이미지 `assets/test.bmp`는 예시입니다. Dear ImGui(`third_party/imgui`)는 MIT 라이선스, stb_image(`third_party/stb`)는 퍼블릭 도메인/MIT입니다.
