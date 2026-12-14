cmake_minimum_required(VERSION 3.20)
project(ReflecMenu LANGUAGES C CXX)

if(NOT WIN32)
    message(FATAL_ERROR "ReflecMenu targets Windows only.")
endif()
if(NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
    message(FATAL_ERROR "ReflecMenu must be built as 32-bit (x86) for the Windows XP cabinet.")
endif()

# `cmake --install build` collects the deliverables into ./dist unless a prefix is given.
if(CMAKE_INSTALL_PREFIX_INITIALIZED_TO_DEFAULT)
    set(CMAKE_INSTALL_PREFIX "${CMAKE_CURRENT_SOURCE_DIR}/dist" CACHE PATH "Install directory" FORCE)
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Windows XP (5.1) target.
set(REFLEC_DEFINES
    UNICODE _UNICODE
    WINVER=0x0501 _WIN32_WINNT=0x0501
    NOMINMAX WIN32_LEAN_AND_MEAN)

if(MINGW)
    set(REFLEC_LINK_OPTIONS
        -static -static-libgcc -static-libstdc++
        -Wl,--major-os-version,5 -Wl,--minor-os-version,1)
    set(REFLEC_WARNINGS -Wall -Wextra)
else()
    set(REFLEC_LINK_OPTIONS)
    set(REFLEC_WARNINGS /W4)
endif()

# --- Dear ImGui (vendored, unmodified) --------------------------------------
add_library(imgui STATIC
    third_party/imgui/imgui.cpp
    third_party/imgui/imgui_draw.cpp
    third_party/imgui/imgui_tables.cpp
    third_party/imgui/imgui_widgets.cpp
    third_party/imgui/backends/imgui_impl_dx9.cpp)
target_include_directories(imgui PUBLIC third_party/imgui third_party/imgui/backends)
target_compile_definitions(imgui PUBLIC
    ${REFLEC_DEFINES}
    IMGUI_DISABLE_WIN32_DEFAULT_CLIPBOARD_FUNCTIONS
    IMGUI_DISABLE_WIN32_DEFAULT_IME_FUNCTIONS
    IMGUI_DISABLE_DEFAULT_SHELL_FUNCTIONS
    IMGUI_DISABLE_OBSOLETE_FUNCTIONS)

# --- Core logic without graphics (unit tested) ------------------------------
add_library(reflec_core STATIC
    src/util.cpp
    src/config.cpp
    src/touch.cpp
    src/layout.cpp
    src/carousel.cpp
    src/image.cpp
    src/log.cpp)
target_include_directories(reflec_core PUBLIC src)
target_include_directories(reflec_core SYSTEM PRIVATE third_party/stb)
target_compile_definitions(reflec_core PUBLIC ${REFLEC_DEFINES})
target_compile_options(reflec_core PRIVATE ${REFLEC_WARNINGS})

# --- Launcher executable -----------------------------------------------------
add_executable(ReflecMenu WIN32
    src/main.cpp
    src/display.cpp
    src/renderer.cpp
    src/settings.cpp
    src/launcher.cpp)
target_compile_options(ReflecMenu PRIVATE ${REFLEC_WARNINGS})
target_link_libraries(ReflecMenu PRIVATE reflec_core imgui d3d9 user32 gdi32 shell32 comdlg32)
target_link_options(ReflecMenu PRIVATE ${REFLEC_LINK_OPTIONS})
if(MINGW)
    # Replaces Vista/Win7-only imports pulled in by the static winpthreads.
    target_sources(ReflecMenu PRIVATE src/xp_compat.cpp)
    target_link_options(ReflecMenu PRIVATE -Wl,--subsystem,windows:5.01)
endif()

# --- Deliverables (cabinet folder layout) ------------------------------------
install(TARGETS ReflecMenu RUNTIME DESTINATION .)
install(FILES assets/games.ini assets/test.bmp DESTINATION .)

# --- Unit tests --------------------------------------------------------------
enable_testing()
foreach(test_name touch_test config_test layout_test carousel_test image_test)
    add_executable(${test_name} tests/${test_name}.cpp)
    target_link_libraries(${test_name} PRIVATE reflec_core)
    target_compile_options(${test_name} PRIVATE ${REFLEC_WARNINGS})
    target_link_options(${test_name} PRIVATE ${REFLEC_LINK_OPTIONS})
    add_test(NAME ${test_name} COMMAND ${test_name})
endforeach()
