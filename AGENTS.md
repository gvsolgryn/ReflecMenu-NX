# AGENTS.md — ReflecMenu 현대화

에이전트가 바로 읽고 작업할 수 있도록 쓴 작업 명세. **이 문서가 사양의 기준이다.**
사양을 바꾸면 이 문서와 README를 같이 고친다. 작업이 끝날 때마다 **12절(진행 기록)**에 한 줄 남긴다.

## 0. 현재 상태 (2026-12-15)

- 2차 구현 완료: **캐러셀 메뉴(한 화면에 한 게임) + 앱 안 설정 화면**. 1920×1080 가로 기준으로 디자인하고 세로 화면에서는 세로 배치로 자동 전환한다.
- PC(Windows 11)에서만 검증했다: 단위 테스트 5종, XP import 감사(기체 SSD의 XPE DLL과 대조), `--size` 창 모드 실행 화면 캡처.
- **기체 검증은 아직 안 했다.** 기체는 친구 집에 있다. 가서 할 일은 **11절 체크리스트**에 있다.

---

## 1. 목적과 배경

리플렉비트 아케이드 기체(일본어 Windows XP Embedded, 32bit)에서 **터치패널로 게임 버전을 골라 실행**하는 런처.

### 배경 결정 (사용자 확정)

- **코나미 부팅 스크립트(`C:\KONAMI\wxpe2_normal.bat`)는 제거한다.** 그래서 이 런처가 기체의 진입점이 된다.
  (로그온 때 런처를 셸로 직접 띄울지, 바탕화면을 두고 자동 실행할지는 아직 미정. 런처는 두 방식 모두에서 동작해야 한다.)
- **게임은 spice2x XP 빌드로 실행한다.** 각 게임의 `gamestart.bat`이 `spice.exe`를 부른다. 런처는 spice2x를 몰라도 된다.
- **게임 화면 회전은 기본적으로 spice2x `-autoorientation`이 담당한다.** spice2x는 실행 중에만 회전하고 종료할 때 원래대로 되돌린다.
  런처에도 게임별 회전 설정(`orientation=`, 4.2)이 있다. spice2x 회전을 쓰면 런처 쪽은 비워 둔다(둘 다 켜면 이중 회전).
  `rotate.exe`(ATI 전용)는 쓰지 않는다.
- **사용법은 개발 중 간소화/현대화할 수 있다.** 단 `ReflecMenu.exe games.ini` 호출과 기존 INI 형식은 항상 계속 동작해야 한다.
- **메뉴 UI는 캐러셀**: 한 화면에 시리즈 하나(타이틀 이미지 + GAME START), 좌우 버튼과 스와이프로 전환. (2026-12-15 사용자 요청)
- **설정은 ReflecMenu 안에서** 한다: 게임 경로, 게임 회전, 타이틀 이미지, 자동 시작 on/off와 대기 시간. 타이틀 이미지가 없으면 이름을 글자로 표시.
- **해상도 기준은 1920×1080.** 화면이 세로로 길면(높이 > 폭) 세로 배치를 쓴다.

### 기체에서 확인된 사실 (근거)

- 터치패널 = **COM1** 시리얼 38400bps, UTL 프로토콜 (5절). 패널 센서는 가로 48 × 세로 76 (세로가 긴 쪽).
- 게임(`reflecbeat.dll`)이 COM1을 **직접** 연다. 런처는 게임 실행 전에 COM1을 반드시 닫는다.
  spice2x는 `-devicehookdisable`로 실행해야 게임이 물리 패널을 직접 읽는다.
- 부팅 스크립트가 하던 일 중 런처가 넘겨받는 것:
  - 메뉴 표시 전 화면 회전 (기존: `rotate.exe -p 90`) → 런처의 `orientation` 설정 (4.4)
  - 현재 폴더 D:\ 설정 → 런처는 **현재 폴더에 의존하지 않는다** (ini는 exe 폴더 기준)
- 게임 설정(`prop/*.xml`)과 `gamestart.bat`은 부팅 스크립트의 환경변수나 E:/F: 드라이브에 의존하지 않는다 (확인 완료).
- `D:` 드라이브 문자는 유지해야 한다 (`games.ini`와 KBR 설정이 `D:\...`를 직접 가리킴).
- **기체 폰트 폴더(`F:\WINDOWS\Fonts`)에는 `arial.ttf`, `msgothic.ttc`만 있다. 한글 폰트가 없다.**
  → 기본 설정이면 한글 게임 이름은 `?`로 나오고 설정 화면은 영어로 나온다. 한글 이름을 쓰려면 한글 TTF를 복사하고 `font=`로 지정한다 (11절).

### 권장 `gamestart.bat` (참고용, 이 저장소 범위 밖)

```bat
@echo off
cd /d %~dp0
if not exist dev\nvram mkdir dev\nvram
if not exist dev\raw mkdir dev\raw
spice.exe -cmdoverride -devicehookdisable -autoorientation 1 reflecbeat.dll
```

`-autoorientation` 값: `0`=Portrait(90°), `1`=Portrait Flipped(270°), `2`=Landscape(0°), `3`=Landscape Flipped(180°).
spicecfg에 저장한 값은 명령줄보다 우선하므로 `-cmdoverride`를 붙인다.

---

## 2. 저장소 / 툴체인

```
CMakeLists.txt
src/                 # 런처 소스 (6절)
tests/               # 단위 테스트 (콘솔 exe)
assets/test.bmp      # 기본 배경 (1920x1080 24bit)
assets/games.ini     # 기체용 예시 설정 (실제 기체 G:\games.ini 기준)
dist/                # cmake --install 산출물 (git 제외)
third_party/imgui/   # Dear ImGui 1.93.1 (core + backends/imgui_impl_dx9.*) — 수정 금지
third_party/stb/     # stb_image.h v2.34 (public domain / MIT) — 수정 금지
README.md
```

### 2.1 빌드 전제 조건 (새 PC 세팅)

| 필요한 것 | 버전 (검증) | 설치 위치 |
|---|---|---|
| Windows 10/11 x64 | | 빌드 PC. 산출물은 XP용 32bit exe |
| [MSYS2](https://www.msys2.org/) | | 기본 `C:\msys64` (이하 `<MSYS2>`) |
| `mingw-w64-i686-gcc` | GCC 16.2.0 (msvcrt) | `<MSYS2>\mingw32\bin`. 의존성으로 binutils(`objdump`)도 설치됨 |
| `mingw-w64-i686-ninja` | Ninja 1.13.2 | `<MSYS2>\mingw32\bin` |
| `mingw-w64-ucrt-x86_64-cmake` | CMake 4.5.1 (3.20 이상) | `<MSYS2>\ucrt64\bin` |
| git | | |

MSYS2 셸(`<MSYS2>\msys2.exe`)에서:

```sh
pacman -Syuu    # 셸이 닫히면 다시 열고 한 번 더 (1회차는 pacman/core만 갱신)
pacman -S --needed mingw-w64-i686-gcc mingw-w64-i686-ninja mingw-w64-ucrt-x86_64-cmake
```

- 확인: `<MSYS2>\mingw32\bin\g++ -dumpmachine` → `i686-w64-mingw32`.
- MSYS2에는 i686용 cmake 패키지(`mingw-w64-i686-cmake`)가 **없다**. 64bit 네이티브 cmake(UCRT64 또는 Kitware 설치판)로 32bit 컴파일러를 쓰면 된다.
  msys 저장소의 `cmake`(`/usr/bin/cmake`)는 MSYS 플랫폼용이라 쓰지 않는다.
- cmake는 전체 경로로 부른다. PATH에는 `mingw32\bin`만 넣는다(64bit 런타임 DLL이 섞이지 않게).
- 미러가 429나 timeout으로 실패하면 `--disable-download-timeout`을 붙여 다시 실행한다.
- `build/`는 PC마다 새로 만든다(CMake 캐시에 컴파일러 절대경로가 들어감, git 제외).

알려진 PC:

| PC | MinGW i686 (`gcc`/`objdump`) | CMake | Ninja |
|---|---|---|---|
| 집 PC | `C:\Users\GVSolgryn\tools\msys64\mingw32\bin` | `C:\Users\GVSolgryn\tools\cmake\bin` | `C:\Users\GVSolgryn\tools\ninja` |
| 두 번째 PC (2026-12-15 세팅) | `C:\msys64\mingw32\bin` | `C:\msys64\ucrt64\bin` | `C:\msys64\mingw32\bin` |

최종 산출물은 반드시 MinGW-w64 i686으로 빌드한다. (VS2026에는 XP 툴셋이 없다.)

---

## 3. 타겟 플랫폼 제약 (XP / XPE 32-bit)

- x86 32-bit. 매크로 `UNICODE`, `_UNICODE`, `WINVER=0x0501`, `_WIN32_WINNT=0x0501`, `NOMINMAX`, `WIN32_LEAN_AND_MEAN`.
- ImGui 정의: `IMGUI_DISABLE_WIN32_DEFAULT_CLIPBOARD_FUNCTIONS`, `IMGUI_DISABLE_WIN32_DEFAULT_IME_FUNCTIONS`, `IMGUI_DISABLE_DEFAULT_SHELL_FUNCTIONS`, `IMGUI_DISABLE_OBSOLETE_FUNCTIONS`.
- stb_image 정의(`src/image.cpp`): `STBI_NO_STDIO`, `STBI_NO_THREAD_LOCALS`(thread_local은 Vista+ TLS를 끌어올 수 있음), `STBI_ONLY_BMP/PNG/JPEG`.
- 링크: `-static -static-libgcc -static-libstdc++ -Wl,--subsystem,windows:5.01` + OS 버전 5.1. 라이브러리 `d3d9 user32 gdi32 shell32 comdlg32 kernel32`.
- **금지 API**(import되면 XP에서 실행 불가): `GetTickCount64`, `GetSystemTimePreciseAsFileTime`, `SetProcessDPIAware`, `SetProcessDpiAwareness*`, `GetDpiFor*`, `GetSystemMetricsForDpi`, `AdjustWindowRectExForDpi`, `*SRWLock*`, `*ConditionVariable*`, `InitOnce*`, `FlsAlloc`, `IFileDialog`(Vista 공용 대화상자) 등 Vista+ 전용 API.
- **금지 STL**: `std::chrono`, `std::thread`, `std::mutex`, `std::filesystem`. 시간은 `QueryPerformanceCounter`/`GetTickCount`.
- D3DX 금지. `imgui_impl_win32` 금지(자체 glue).
- 빌드 후 import 감사 필수(7.3).

---

## 4. 요구 동작

### 4.1 실행

```
ReflecMenu.exe [games.ini] [--windowed] [--size WxH] [--timeout N] [--setup] [--touch-debug]
```

- ini 생략 시 **exe와 같은 폴더의 `games.ini`**. 지정 시 상대경로는 현재 폴더 기준으로 절대경로화.
- `--windowed`: 창 모드(INI `window_size`, 기본 1280×720) + 커서 표시, 화면 회전 안 함 (개발용).
- `--size WxH`: 창 크기 지정(`--windowed` 포함). 예: `--size 1920x1080`, 세로 배치 확인은 `--size 1080x1920`.
- 창 모드는 INI `windowed=1`(설정 화면 "창 모드")로도 켤 수 있다. 명령줄 `--windowed`/`--size`가 INI보다 우선한다(INI에는 저장되지 않음).
- `--timeout N`: 자동 시작 대기 초 오버라이드 (0 = 끔). INI에는 저장되지 않는다.
- `--setup`: 설정 화면으로 바로 시작.
- `--touch-debug`: 터치 좌표/패킷 수/회전 정보 오버레이 (기체 보정용).
- ini 파일이 **없으면** 설정 화면으로 시작한다(저장하면 생성). 파일은 있는데 못 읽으면 `MessageBoxW` 에러 후 종료 코드 1.
- 게임이 0개면 설정 화면으로 시작한다. 설정을 취소했는데 게임이 0개면 종료.

### 4.2 INI

```ini
[ReflecMenu]
auto_start=1
timeout=5
orientation=0
touch_rotate=0
background=test.bmp
font=
font_size=60
com_port=COM1
baud_rate=38400
desktop_item=

[ReflecBeat Limelight]
launch=D:\LBR-2012082900\contents\gamestart.bat
image=art\limelight.png

[ReflecBeat Volzza]
launch=D:\MBR-2016100400\contents\gamestart.bat
image=art\volzza.png
orientation=
```

- `[섹션]` = 게임 이름(타이틀 이미지가 없을 때 표시하는 글자), 섹션 순서 = 표시 순서. `launch` 없는 섹션은 무시.
- 게임 섹션 키:

| 키 | 기본 | 설명 |
|---|---|---|
| `launch` | (필수) | 실행 파일/배치 경로 |
| `image` | (빈값) | 타이틀 이미지(BMP/PNG/JPEG). 비었거나 못 읽으면 이름을 글자로 표시 |
| `orientation` | (빈값) | 게임 실행 중 화면 방향(값은 spice2x와 동일 `0..3`). 빈값 = 건드리지 않음 (spice2x `-autoorientation` 사용 시) |

- `[ReflecMenu]`(대소문자 무시)는 설정 섹션. 모든 키는 선택.

| 키 | 기본 | 설명 |
|---|---|---|
| `auto_start` | `1` | 부팅 후 첫 메뉴에서 자동 시작. `0/1`, `true/false`, `on/off`, `yes/no` |
| `timeout` | `5` | 자동 시작 대기 초. `0`이면 자동 시작 끔(예전 의미 유지). 0..3600 클램프 |
| `orientation` | (빈값) | 메뉴 표시 중 화면 방향. 값은 spice2x와 동일 `0..3`. 빈값 = 건드리지 않음 |
| `touch_rotate` | `0` | 터치 좌표 회전(시계방향) `0/90/180/270`. 메뉴 방향과 패널 방향이 어긋날 때 보정 |
| `background` | (빈값) | 배경 이미지(BMP/PNG/JPEG). 빈값이면 ini 옆 `test.bmp`가 있으면 사용 |
| `font` | (빈값) | TTF/TTC. 빈값이면 자동 탐색(4.3) |
| `font_size` | `60` | 8..256 클램프. 호환용으로만 읽고 저장한다: 캐러셀과 설정 화면 글자 크기는 화면 배율로 정해진다 |
| `com_port` | `COM1` | 터치 포트 |
| `baud_rate` | `38400` | 터치 보레이트 |
| `desktop_item` | (빈값) | 비어 있지 않으면 마지막 페이지로 "바탕화면으로" 카드 추가 |
| `windowed` | `0` | `1`이면 전체 화면 대신 창으로 실행(PC 테스트용). 창 모드에서는 메뉴/게임 화면 회전을 하지 않는다 |
| `window_size` | `1280x720` | 창 모드 크기 `WxH`. 320×240..8192×8192, 형식이 틀리면 무시 |

- 상대경로(`background`, `font`, `launch`, `image`)는 **ini 폴더 기준**.
- 인코딩: UTF-8(BOM 무관)/UTF-16LE(BOM) 우선, UTF-8 디코딩 실패 시 `CP_ACP`.
- 줄: `\r` 제거, 앞뒤 공백 trim, 빈 줄과 `;`/`#` 주석 무시. 키는 대소문자 무시, `key = value` 허용. 중복 키는 마지막 값.
- **저장(설정 화면)**: `SerializeConfig`로 전체를 다시 쓴다. UTF-8 **BOM 포함**(XP 메모장 인식용), CRLF, ini 폴더 안의 경로는 상대경로로.
  `<ini>.tmp`에 쓴 뒤 기존 파일을 `<ini>.bak`으로 복사하고 `MoveFileExW(REPLACE_EXISTING|WRITE_THROUGH)`로 교체.
  **주석은 보존되지 않는다**(사용자 손 편집 주석은 `.bak`에 남는다).
  저장 전 `ValidateConfig`: 게임 1개 이상, 이름 비지 않음/앞뒤 공백 없음/`[ ]`·줄바꿈 금지/`;`·`#`로 시작 금지/`ReflecMenu` 금지/중복 금지(ASCII 대소문자 무시), `launch` 필수, 값에 줄바꿈 금지.

### 4.3 폰트

- ImGui 1.92+는 글리프를 동적으로 만든다. 글리프 범위 지정은 필요 없다.
- `font` 지정 시 그 파일 하나. 미지정 시 `%WINDIR%\Fonts\`에서 그룹마다 처음 찾은 파일 하나씩:
  한글 `malgun.ttf` → `gulim.ttc` → `batang.ttc`(주 폰트, 라틴 포함), 일본어 `msgothic.ttc` → `meiryo.ttc`(`MergeMode=true`로 병합).
  둘 다 없을 때만 `arial.ttf`.
- 아무것도 없으면 `AddFontDefaultVector()`.
- 폰트 파일은 시작 시 한 번 읽어 프로세스 수명 동안 보관하고 `FontDataOwnedByAtlas=false`로 넘긴다.
- **설정 화면 언어**: 로드된 폰트에 `한`(U+D55C) 글리프가 있으면 한국어, 없으면 영어 (`ImFont::IsGlyphInFont`). 기체 기본 폰트면 영어다.
- 캐러셀 글자(GAME START, DESKTOP, 카운트다운)는 영어 고정.

### 4.4 화면

- 메뉴 표시 순서: 메뉴 `orientation` 적용 → 창 생성 → D3D9 초기화.
- `orientation` 적용 방식: `EnumDisplaySettingsW(nullptr, ENUM_CURRENT_SETTINGS)` → `dmDisplayOrientation` 설정
  (`0`→`DMDO_90`, `1`→`DMDO_270`, `2`→`DMDO_DEFAULT`, `3`→`DMDO_180`), 가로세로 방향이 바뀌면 폭/높이 교환
  → `ChangeDisplaySettingsW(&dm, CDS_FULLSCREEN)`. spice2x와 같은 방식이다. 실패하면 로그만 남기고 계속.
- 메뉴 세션 종료 시(게임 실행 직전 포함)와 런처 종료 시 `ChangeDisplaySettingsW(nullptr, 0)`으로 복원.
- 창: 기본 `WS_POPUP` + `WS_EX_TOPMOST`, 크기 `SM_CXSCREEN`×`SM_CYSCREEN`, 커서 숨김(설정 화면에서는 표시). 해상도 하드코딩 금지.
- 배경: 화면을 **꽉 채우되 비율 유지**(넘치는 부분은 가운데 기준으로 잘라냄). 설정 화면에서도 같은 배경 위에 그린다.

### 4.5 캐러셀 레이아웃 (`src/layout.cpp`)

- 기준 캔버스: 가로 **1920×1080**, 세로(높이 > 폭) **1080×1920**. 화면에 맞게 균일 축소/확대 후 가운데 정렬 (`scale = min(w/ref_w, h/ref_h)`).
- 기준 좌표 (x0, y0, x1, y1):

| 영역 | 가로 1920×1080 | 세로 1080×1920 |
|---|---|---|
| 타이틀 | 260,70 – 1660,750 | 100,150 – 980,1250 |
| 이름(이미지 있을 때) | 260,760 – 1660,830 | 100,1270 – 980,1350 |
| 페이지 점 | 260,840 – 1660,880 | 100,1380 – 980,1420 |
| GAME START | 610,900 – 1310,1040 | 190,1480 – 890,1640 |
| 이전 ◀ | 40,290 – 200,530 (타이틀 왼쪽) | 30,1480 – 170,1640 (START 왼쪽) |
| 다음 ▶ | 1720,290 – 1880,530 (타이틀 오른쪽) | 910,1480 – 1050,1640 (START 오른쪽) |
| 설정(길게 누르기) | 1800,20 – 1900,120 | 960,20 – 1060,120 |

- 페이지 그리기: 이미지가 있으면 타이틀 영역에 **비율 유지 맞춤**(FitContain) + **바로 아래 반투명 띠 위에 이름**(56px×scale, 띠 폭 = 이미지 폭과 글자 폭+여백 중 큰 쪽, 이름 행 폭 이내).
  이미지 + 간격 + 이름 행 묶음을 타이틀 위~이름 행 아래 영역의 세로 가운데에 놓는다(`PlaceTitleWithName`) → 납작한 이미지여도 이름이 바로 붙는다. 이미지가 타이틀 높이를 다 쓰면 표의 고정 위치와 같다.
  이미지가 없거나 못 읽으면 반투명 패널 안에 이름을 크게(최대 180px×scale, 폭에 맞춰 축소).
- 페이지 전환 애니메이션: 페이지 위치 `scroll`(연속값)에 따라 현재/다음 페이지를 화면 폭만큼 가로로 밀어 그린다.
- 자동 시작 중: GAME START 라벨에 남은 초(`GAME START  3`), 버튼이 왼쪽부터 채워진다.
- `desktop_item` 카드: 이름 패널 + 버튼 라벨 `DESKTOP`.

### 4.6 입력 (`src/carousel.cpp`, 순수 로직)

- **터치와 마우스를 동시에 받는다.** 둘은 ImGui의 포인터 하나를 나눠 쓴다.
  - 손가락이 패널에 닿아 있는 동안(`touch_active`)은 터치가 포인터를 가진다: 매 프레임 `AddMouseSourceEvent(TouchScreen)` + `AddMousePosEvent(x*w, y*h)` + `AddMouseButtonEvent(0, true)`. 이 동안 마우스 메시지는 무시.
  - 손가락을 떼는 순간 한 번만 `AddMouseButtonEvent(0, false)` + 위치 무효. 패널이 쉬는 동안에는 아무 이벤트도 보내지 않아 마우스 상태를 덮어쓰지 않는다.
  - 그 외에는 WndProc 마우스 메시지(`WM_MOUSEMOVE`/`WM_LBUTTON*`, `AddMouseSourceEvent(Mouse)`). 휠은 설정 화면 스크롤용.
  - COM 포트가 없거나 못 열면 마우스/키보드만 쓴다.
- 커서: 전체 화면 메뉴에서는 숨겼다가 **마우스를 실제로 움직이거나 클릭하면 표시**, 다시 터치하면 숨긴다(창이 뜰 때 오는 제자리 `WM_MOUSEMOVE`는 무시). 설정 화면과 `--windowed`에서는 항상 표시.
- **버튼은 뗄 때 실행**(누른 버튼 안에서 떼야 함). 누른 채 버튼 밖으로 나가면 취소. (1차 구현의 "누르는 순간 실행"에서 변경: 스와이프와 구분하기 위해)
- **스와이프**: 누른 뒤 가로로 화면 폭의 3% 넘게 움직이면 드래그 시작(페이지가 손가락을 따라감). 떼었을 때 이동량이 폭의 **12% 이상**이면 한 페이지 이동, 아니면 가까운 페이지로 복귀. GAME START에서 시작한 스와이프는 실행하지 않는다.
- 페이지는 **순환**(마지막 다음 = 첫 번째). 페이지가 1개면 화살표 숨김, 스와이프 무시.
- **설정 버튼은 1.5초 길게 누르기**(진행 원호 표시). 플레이어가 실수로 열지 않게.
- **메뉴가 뜬 뒤 한 번이라도 "안 눌림" 상태를 본 다음부터** 입력을 받는다. (게임에서 돌아왔을 때 손가락이 남아 있어도 반응하지 않게)
- 키보드: `←/↑` 이전, `→/↓` 다음, `Enter/Space` 현재 게임 실행, `1..9` 해당 게임 바로 실행, `F2` 설정, `Esc` 런처 종료.
- 첫 페이지: **마지막으로 플레이한 게임**(`ReflecMenu.state`, 4.8). 없으면 첫 게임.

### 4.7 자동 시작

- 런처 시작 후 **첫 메뉴에서만**, `auto_start=1`이고 `timeout>0`이면 `timeout`초 뒤 **현재 페이지(=마지막으로 플레이한 게임)** 실행.
- **화면을 만지거나(누르기) 키로 페이지를 바꾸면 취소된다.** 설정을 열어도 취소. (1차 구현의 "터치해도 리셋 안 함"에서 변경: 고르는 도중 실행되면 안 되므로)
- `--timeout N`은 INI 값을 대신한다(0 = 끔).

### 4.8 생명주기 (메뉴 → 게임 → 메뉴)

```
시작 → [메뉴 세션(캐러셀 ⇄ 설정)] → 선택?
  게임 선택 → 정리(ImGui/D3D/창/COM1/화면복원) → ReflecMenu.state 기록 → 게임 orientation 적용(있으면)
            → 게임 실행(종료까지 대기) → 화면 복원 → 다시 [메뉴 세션] (그 게임 페이지에서)
  바탕화면 카드 → 정리 → explorer가 없으면(`Shell_TrayWnd` 창 없음) explorer.exe 실행 → 종료
  Esc / 창 닫힘 → 정리 → 종료
```

- 게임 실행:
  - `.bat`/`.cmd` → `cmd.exe /c ""<path>""`, 그 외 → 직접 `CreateProcessW`.
  - 작업 폴더 = `launch` 파일의 폴더. 콘솔 창은 숨김(`CREATE_NO_WINDOW`).
  - `WaitForSingleObject(INFINITE)` 후 메뉴로 복귀. 실패 시 로그 남기고 메뉴로 복귀.
- `ReflecMenu.state`: ini 폴더에 `last=<게임 이름>` 한 줄(UTF-8). 게임 실행 직전에 기록.
- 복귀 시 COM1 재오픈은 실패하면 200ms 간격 최대 10회 재시도(게임 쪽 핸들 정리 대기).
- 로그: exe 폴더의 `ReflecMenu.log`에 추가 기록(UTF-8). 시작, 설정 요약, COM/폰트/이미지/회전 결과, 자동 시작, 설정 저장, 실행/종료 코드, 오류.

### 4.9 설정 화면 (`src/settings.cpp`)

- 여는 법: 캐러셀 우상단 버튼 **1.5초 길게 누르기**, 키보드 `F2`, 명령줄 `--setup`, ini 없음/게임 0개.
- ImGui 위젯 화면(전체 화면, 세로 스크롤, 스크롤바 36px×scale — 손가락으로 끌 수 있게). 상단에 항상 `저장`/`취소`.
- 항목:
  - 자동 시작: 체크박스 + 대기 시간(초, 1..3600)
  - 메뉴 화면: 메뉴 화면 회전(변경 안 함/세로 90°/세로 270°/가로 0°/가로 180°), 터치 회전(0/90/180/270), 창 모드(체크박스 + 창 크기 W×H, 저장 시 범위로 클램프), 배경 이미지(경로 + 찾아보기 + 지우기 + 미리보기)
  - 게임 목록(게임마다): 순서 ▲▼, 이름, 삭제, 실행 파일(경로 + 찾아보기, 파일 없으면 빨간 경고), 타이틀 이미지(경로 + 찾아보기 + 지우기 + 미리보기/오류 표시), 게임 화면 회전
  - `+ 게임 추가`
- 위젯이 없는 설정(`font`, `font_size`, `com_port`, `baud_rate`, `desktop_item`)은 그대로 유지해 저장한다.
- 찾아보기 = XP 공용 대화상자 `GetOpenFileNameW`(comdlg32). **터치패널은 COM 장치라 이 대화상자에서는 동작하지 않는다** → 기체에서는 USB 마우스/키보드가 필요(이름 입력도 키보드 필요). 경로는 직접 입력해도 된다.
- 저장 성공 → 새 설정으로 캐러셀 복귀(이미지는 경로별 캐시라 바로 반영). 실제 창 모드/크기가 바뀌면 메뉴 세션을 끝내고(`Outcome::Reload`) 새 창으로 다시 연다(자동 시작 없음, 같은 페이지). 실패 → 화면 상단에 빨간 오류. 취소/`Esc` → 변경 버림.
- 글자 입력: `WM_CHAR` → `AddInputCharacterUTF16`(한글 IME 조합 완료 글자 포함). 클립보드는 미지원.

---

## 5. 터치 프로토콜 (COM1, UTL) — 기존 구현 그대로 (보정 금지)

### 5.1 포트

- `CreateFileW(port, GENERIC_READ|GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr)`. `COM10+`이면 `\\.\` 접두.
- `GetCommState` → 지정 보레이트, 8N1, 흐름제어 전부 off, DTR/RTS disable → `SetCommState`.
- `SetCommTimeouts`: `ReadIntervalTimeout=MAXDWORD`, 나머지 0 (비블로킹).
- `PurgeComm(PURGE_RXABORT|PURGE_RXCLEAR|PURGE_TXABORT|PURGE_TXCLEAR)`.
- 열기 실패해도 앱은 계속(마우스/키보드).

### 5.2 패킷 (21바이트 + 후행 0)

- `p[0..2]="UTL"`, 데이터 `p[3..19]`, 체크섬 `p[20] = (0xFF + Σp[3..19] + 0xA0) & 0xFF`.
- `bit(i) = (p[3 + i/8] >> (i%8)) & 1`
  - 세로 76센서: `vertical[75 - y] = bit(y)` (y=0..75)
  - 가로 48센서: `horizontal[x] = bit(88 + x)` (x=0..47)
- `horizontal[x] && vertical[y]`인 모든 (x,y)의 min/max. 없으면 `held=false`.
  있으면 `x = ((minx+maxx)/2)/48`, `y = ((miny+maxy)/2)/76`.

### 5.3 수신

- `Poll()`은 읽을 수 있는 만큼 블록으로 읽는다(1바이트씩 금지). 버퍼 1024B 슬라이딩.
- `"UTL"` 탐색 → 21B 미만이면 대기 → 체크섬 통과 시 상태 갱신 후 21B 소비(다음 바이트가 0이면 1B 추가 소비) → 실패 시 1B 전진.
- 버퍼가 가득 차면 헤더 후보만 남기고 버린다.

### 5.4 회전 (`touch_rotate`, 시계방향)

| 값 | 변환 |
|---|---|
| 0 | (x, y) |
| 90 | (1-y, x) |
| 180 | (1-x, 1-y) |
| 270 | (y, 1-x) |

---

## 6. 모듈

```
src/util.h/.cpp      UTF-8/UTF-16/ANSI 디코딩, 문자열·경로 헬퍼(RelativeTo 포함), 파일 읽기/쓰기
src/config.h/.cpp    ParseConfig(순수), LoadConfig, SerializeConfig, ValidateConfig, SaveConfig, Load/SaveLastPlayed
src/touch.h/.cpp     ParseTouchPacket, TouchStream(순수 재조립), TouchPanel(COM), RotateTouch
src/layout.h/.cpp    ComputeCarouselLayout, FitContain, CoverUV (ImGui 무관)
src/carousel.h/.cpp  Carousel: 페이지/스와이프/버튼/길게 누르기 상태 기계 (ImGui 무관)
src/image.h/.cpp     DecodeImage(24/32bit BMP 자체 디코더 → 그 외 stb_image), LoadImageFile
src/log.h/.cpp       파일 로그
src/display.h/.cpp   ApplyOrientation, RestoreDisplay
src/renderer.h/.cpp  D3D9 + ImGui_ImplDX9, 경로별 이미지 텍스처 캐시(GetImage, D3DPOOL_MANAGED A8R8G8B8)
src/settings.h/.cpp  SettingsScreen (ImGui 위젯, GetOpenFileNameW)
src/launcher.h/.cpp  LaunchAndWait, explorer 실행
src/xp_compat.cpp    winpthreads의 Vista/Win7 import 대체 (MinGW 전용, exe에만 링크)
src/main.cpp         인자, Win32 창/WndProc, 폰트, 메뉴 세션 루프(캐러셀 그리기 ⇄ 설정), 게임 실행, 생명주기
tests/{touch,config,layout,carousel,image}_test.cpp   reflec_core만 링크하는 콘솔 테스트
```

- `reflec_core`(util/config/touch/layout/carousel/image/log)는 그래픽 의존이 없어 테스트 대상이다.
- stb_image v2.34는 **top-down BMP(높이 음수)를 "bad size"로 거부하는 버그**가 있다. 그래서 24/32bit 무압축 BMP는 자체 디코더가 먼저 처리한다.
- MSYS2 i686 GCC의 정적 libstdc++는 winpthreads(Win7 대상 빌드)를 끌어온다.
  `xp_compat.cpp`가 `__imp__GetTickCount64@0`, `__imp__GetProcessGroupAffinity@12`, `__imp__GetThreadGroupAffinity@8`를 정의해
  import 생성을 막는다. 새 Vista+ import가 생기면 같은 방식으로 추가하고 7.3 감사로 확인한다.
- ImGui 1.93.1 API 주의: `AddRect(p0, p1, col, rounding, thickness, flags)` / `PathStroke(col, thickness, flags)` — 1.92.8에서 인자 순서가 바뀌었다(옛 순서는 `= delete`). `GetWindowContentRegionMax` 없음.

---

## 7. 빌드와 검증

### 7.1 빌드

```bat
set MSYS2=C:\msys64
set CMAKE=%MSYS2%\ucrt64\bin\cmake.exe
set PATH=%MSYS2%\mingw32\bin;%PATH%
%CMAKE% -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=gcc -DCMAKE_CXX_COMPILER=g++
%CMAKE% --build build
%MSYS2%\ucrt64\bin\ctest.exe --test-dir build
%CMAKE% --install build --strip
```

- 경로는 2.1의 PC별 표를 따른다. 집 PC는 ninja가 `mingw32\bin`에 없으므로 configure에 `-DCMAKE_MAKE_PROGRAM=C:/Users/GVSolgryn/tools/ninja/ninja.exe`를 붙이고,
  `CMAKE`는 `C:\Users\GVSolgryn\tools\cmake\bin\cmake.exe`(ctest도 같은 폴더)를 쓴다.
- `-DCMAKE_C_COMPILER=gcc`는 PATH의 `mingw32\bin`에서 찾는다. 생략하면 PATH에 있는 다른 컴파일러(cl, clang)를 집을 수 있다.

`--install`은 기본 prefix를 저장소의 `dist/`로 잡는다(직접 `-DCMAKE_INSTALL_PREFIX`나 `--prefix`를 주면 그쪽).
산출물은 기체에 그대로 복사할 파일만: `ReflecMenu.exe`, `games.ini`(`assets/games.ini`), `test.bmp`. 테스트 exe는 설치하지 않는다.

컴파일러 bin 폴더가 PATH에 있어야 `cc1.exe`가 자기 DLL(gmp/isl 등)을 찾는다. 없으면 gcc가 메시지 없이 실패한다.
이 저장소의 bash 도구에서는 Windows 형식으로 넣어야 한다: `export PATH="C:\\msys64\\mingw32\\bin;$PATH"` (집 PC는 `C:\\Users\\GVSolgryn\\tools\\msys64\\mingw32\\bin`).

### 7.2 단위 테스트 (`ctest --test-dir build`)

- touch: 정상 패킷 좌표, 무터치, 체크섬 오류, 경계 센서, 잡음+후행 0+연속 패킷, 깨진 패킷 재동기화, 회전 4종.
- config: 표준 예시, UTF-8 BOM 한글, `[ReflecMenu]` 설정과 클램프, CRLF/공백/주석, `launch` 없는 섹션, 상대경로, 없는 파일,
  게임 키(`image`/`orientation`)와 `auto_start`, 직렬화 왕복(상대경로화 포함), 검증 규칙, 저장(BOM/.bak/원자 교체/잘못된 설정 거부), state 파일.
- layout: 가로/세로 기준 배치, 축소·가운데 정렬, 7개 해상도에서 화면 안·버튼 비겹침·최소 크기, FitContain, 이미지 아래 이름 배치(PlaceTitleWithName), CoverUV.
- carousel: 초기 페이지/순환, 뗄 때 실행, 밖에서 떼면 취소, 남아 있던 손가락 무시, 스와이프(다음/이전/복귀/따라가기), START에서 시작한 스와이프, 페이지 1개, 길게 누르기.
- image: 24bit 패딩, 32bit top-down, PNG 알파, 잘린 PNG, 잘못된 입력, 8192 초과, 없는 파일.

### 7.3 XP import 감사 (필수)

```bat
objdump -p build/ReflecMenu.exe
```

- DLL은 `KERNEL32, USER32, GDI32, SHELL32, COMDLG32, d3d9, msvcrt` 수준.
- 3절 금지 API 0건. PE machine i386, subsystem/OS 버전 5.01.
- **가장 확실한 방법**: 기체 SSD(F:)의 실제 XPE DLL 수출 목록과 비교. import 전부가 `F:\WINDOWS\system32\<dll>`
  수출 목록에 있어야 한다 (`objdump -p F:/WINDOWS/system32/kernel32.dll`의 `[Ordinal/Name Pointer] Table`).
  2차 구현 기준 **196개 import 전부 존재 확인**(comdlg32 2, d3d9 1, gdi32 1, kernel32 87, msvcrt 81, shell32 1, user32 23).
  창 모드 추가 후 **197개**(user32 24: `AdjustWindowRect` 추가, Windows 2000부터 있는 API). 이 1개는 기체 DLL과 아직 대조하지 않았다.

### 7.4 로컬 실행 (Windows 11)

- 집 PC에는 **COM1이 실제로 열린다**(터치패널은 아님, 패킷 0). 마우스와 터치를 같이 받으므로 그대로 마우스로 시험할 수 있다.
- `build/ReflecMenu.exe <test.ini> --size 1280x720 --timeout 0` (가로), `--size 720x1280` (세로), `--setup` (설정).
- 자동화: PowerShell에서 `PostMessage`로 `WM_KEYDOWN`/`WM_MOUSEMOVE`/`WM_LBUTTONDOWN`/`WM_MOUSEWHEEL`을 창에 보내고
  `PrintWindow(hwnd, hdc, 3)`(PW_CLIENTONLY|PW_RENDERFULLCONTENT)로 캡처한다. `CopyFromScreen`은 창이 가려지면 다른 화면을 찍는다.
  한글이 든 `.ps1`은 **UTF-8 BOM으로 저장**해야 PowerShell 5가 깨뜨리지 않는다. `FindWindow`의 창 제목 인자는 `[NullString]::Value`.

### 7.5 기체 확인 → 11절 체크리스트

---

## 8. 구 구현에서 물려받지 말 것

| 구 버그 | 새 구현 |
|---|---|
| `delete wString` (`new[]` 오용) | `std::wstring` |
| 매 페인트 `LoadBitmap`, 선택된 GDI 객체 삭제 | 텍스처 1회 로드(경로별 캐시) |
| `BitBlt 1920×1080` 하드코딩 | 화면 크기 기준 |
| INI 파서 `buffer[-1]`, `hFile==0`, `CloseHandle` 누락, `strcpy_s` off-by-one | 길이 검사 + RAII + `std::wstring` |
| `timeb` 초 단위 타임아웃 | `GetTickCount` ms |
| CPU 100% 폴링 | vsync Present + 최소 대기 |
| `system()` ANSI | `CreateProcessW` |
| 1바이트씩 시리얼 읽기 | 블록 읽기 + 슬라이딩 파서 |
| 포트 실패 미검사 | `IsOpen()` 가드 |
| 9개 초과 시 화면 밖 | 캐러셀(개수 무관) |
| 커서 복원 누락 | 모든 종료 경로에서 복원 |
| rc 절대경로, Release Console+동적 CRT | 외부 이미지, WIN32+정적 |
| `CP_ACP` 의존 | UTF-8 우선 |
| 현재 폴더 의존(`D:` 후 `games.ini`) | exe/ini 폴더 기준 |

---

## 9. 범위 밖

- 기체의 부팅 스크립트 제거, 로그온 셸/자동 실행 설정, `gamestart.bat` 수정, spice2x 배치.
- BT4 잔여 파일 정리, 파티션 통합, `D:\MBR` 회수.
- 터치→마우스 브리지, SpiceAPI, Win7 전환.
- ImGui/stb 소스 수정.

## 10. 다음 후보 (사용자 결정 필요, 아직 안 함)

- **터치 전용 파일 선택기**(ImGui 안에서 드라이브/폴더 목록): 기체에서 마우스 없이 경로/이미지 지정. 이름 입력은 여전히 키보드 또는 화면 키보드 필요.
- 설정 화면의 `desktop_item`/`font` 편집 위젯.
- 캐러셀 글자(GAME START 등) 사용자 지정, 타이틀 이미지 페이드 효과.
- ReflecMenu 밖의 큰 아이디어(터치 에뮬레이터 MCU 장치, 고주사율 터치 모니터, 갤럭시 탭)는 **`docs/IDEAS.md`**. 구상만, 미착수.

---

## 11. 기체 체크리스트 (친구 집에서 할 일)

준비물: USB 메모리(`dist/` 내용 + 아래 파일), **USB 키보드와 마우스**(설정 화면 입력/파일 선택용).

1. **복사**: `dist/`의 `ReflecMenu.exe`, `games.ini`, `test.bmp`를 기체 런처 폴더(예: `D:\`)에 복사. 기존 `ReflecMenu.exe`는 이름 바꿔 백업.
   타이틀 이미지를 쓸 거면 `D:\art\` 같은 폴더에 함께 복사(PNG/JPEG/BMP, 1400×680 정도 권장 — 가로 타이틀 영역 비율).
2. **한글 폰트**: 게임 이름에 한글을 쓰면 `malgun.ttf`(또는 Nanum 등 TTF)를 `D:\` 등에 복사하고 `games.ini`의 `[ReflecMenu]`에 `font=malgun.ttf`.
   안 하면 한글은 `?`로 나온다(일본어·영어는 MS Gothic으로 나옴).
3. **첫 실행**: `ReflecMenu.exe --touch-debug` → 화면 하단에 `touch COM1 open`, 패널을 만지면 `packets`가 증가하는지.
   - 십자선이 손가락 위치와 어긋나면 `touch_rotate`를 0/90/180/270 중에서 맞춘다(설정 화면 "터치 회전"에서도 가능).
4. **메뉴 회전**: 메뉴가 옆으로 누워 보이면 설정 화면 "메뉴 화면 회전"(=`orientation`)을 세로 90° 또는 270°로 → 저장 → 재시작.
   - 로그에 `display: orientation N failed`가 나오면 ATI XP 드라이버가 표준 회전을 거부한 것 → 기록하고 `rotate.exe` 대안 검토.
   - 세로로 서면 화면이 1080×1920이 되어 **세로 배치**로 그려지는지 확인.
5. **캐러셀 조작**: 좌우 버튼, 스와이프(폭의 12% 이상), GAME START(뗄 때 실행), 우상단 버튼 1.5초 길게 누르기 → 설정.
   USB 마우스를 꽂은 채로 터치와 마우스가 둘 다 되는지, 마우스를 움직이면 커서가 보이고 터치하면 다시 숨는지.
6. **설정 화면**: 게임 경로/이미지 찾아보기(마우스), 게임 회전, 자동 시작 on/off와 초 → 저장 → `games.ini`와 `games.ini.bak` 생성 확인.
7. **게임 실행**: spice2x `gamestart.bat`(`-devicehookdisable -autoorientation N`)으로 게임이 뜨고 패널이 동작하는지 → 게임 종료 후 메뉴 복귀, 터치 재동작(COM1 재오픈, 로그 `touch: COM1 opened`).
   - spice2x 회전을 쓰면 설정의 "게임 화면 회전"은 **변경 안 함**. spice2x 회전이 안 되면 대신 런처의 게임 회전을 써 본다.
8. **자동 시작**: 재부팅(또는 런처 재시작) 후 아무것도 안 만지면 대기 시간 뒤 **마지막으로 한 게임**이 실행되는지. 만지면 취소되는지.
9. 결과를 12절에 기록하고 `ReflecMenu.log`를 가져온다.

---

## 12. 진행 기록

| 날짜 | 내용 |
|---|---|
| 2026-12-1x | 1차 구현: 목록형 메뉴, MinGW i686 XP 빌드, UTL 터치 파서, 게임 실행/복귀, `orientation`/`touch_rotate`, `cmake --install` → `dist/` |
| 2026-12-15 | `docs/IDEAS.md`: 터치 에뮬레이터 장치·터치 모니터·갤럭시 탭 구상 기록 (구현 없음) |
| 2026-12-15 | 설정 화면/INI에 창 모드(`windowed`, `window_size`) 추가, 저장하면 창을 다시 만들어 바로 적용 |
| 2026-12-15 | 터치와 마우스 동시 입력(손가락이 닿아 있는 동안만 터치 우선), 마우스를 쓰면 커서 표시 |
| 2026-12-15 | 2차 구현: 캐러셀(1920×1080 기준, 세로 자동 배치, 스와이프/좌우 버튼, 뗄 때 실행), 타이틀 이미지(BMP/PNG/JPEG, 없으면 이름 글자), 앱 안 설정 화면(게임 경로/회전/이미지, 자동 시작 on/off+초, 저장 시 .bak), 마지막 플레이 게임 기억, 자동 시작은 터치하면 취소. PC 검증만 완료, 기체 미검증 |
| 2026-12-15 | 두 번째 PC 개발 환경 세팅(MSYS2 `C:\msys64`, i686 GCC 16.2.0 + Ninja 1.13.2 + UCRT64 CMake 4.5.1). 빌드 전제 조건을 2.1/README에 정리. 빌드, 테스트 5/5, import 감사(197개, 금지 API 0) 통과 |
| 2026-12-15 | 타이틀 이미지가 있을 때 이름을 이미지 바로 아래 반투명 띠에 표시(이미지+이름을 세로 가운데 정렬, `PlaceTitleWithName`) |
