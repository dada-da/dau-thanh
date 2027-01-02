# SPDX-FileCopyrightText: 2026 Cao Duc Anh <anhcd.151635@gmail.com>
# SPDX-License-Identifier: GPL-3.0-or-later

cmake_minimum_required(VERSION 3.20)

project(viet_ime
  VERSION 0.1.0
  DESCRIPTION "Cross-platform Vietnamese input method engine"
  LANGUAGES C CXX)

option(VIETIME_SANITIZE "Bật ASan/UBSan cho build Debug" ON)
option(VIETIME_COVERAGE "Bật đo coverage (gcov)" OFF)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Debug CACHE STRING "" FORCE)
endif()

if(VIETIME_SANITIZE AND VIETIME_COVERAGE)
  message(FATAL_ERROR
    "VIETIME_SANITIZE và VIETIME_COVERAGE loại trừ nhau. Chọn một.")
endif()

# Số ABI: đọc thẳng từ core/ime_api.h
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/core/ime_api.h" VIETIME_ABI_LINE
  REGEX "^#define[ \t]+VIETIME_ABI_VERSION[ \t]+[0-9]+")
string(REGEX REPLACE "^#define[ \t]+VIETIME_ABI_VERSION[ \t]+([0-9]+).*$" "\\1"
  VIETIME_ABI_VERSION "${VIETIME_ABI_LINE}")

if(NOT VIETIME_ABI_VERSION MATCHES "^[0-9]+$")
  message(FATAL_ERROR
    "Không đọc được VIETIME_ABI_VERSION từ core/ime_api.h")
endif()
message(STATUS "vietime ABI version: ${VIETIME_ABI_VERSION}")

# ime_core — thư viện tĩnh nội bộ. Không ai ngoài repo này được link vào nó.
# KHÔNG chứa ime_api.cpp: file đó thuộc target vietime.
add_library(ime_core STATIC
  core/tone_table.cpp
  core/key_processor.cpp
  core/config.c
  core/utf8.cpp
  core/normalize.cpp
  core/syllable.cpp
  core/transform_engine.cpp
  core/case_map.cpp
  core/api_util.cpp
  core/rime_table.cpp
  core/spelling.cpp
)
target_include_directories(ime_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/core")

set_target_properties(ime_core PROPERTIES
  POSITION_INDEPENDENT_CODE ON
  C_VISIBILITY_PRESET hidden
  CXX_VISIBILITY_PRESET hidden
  VISIBILITY_INLINES_HIDDEN ON
)

# vietime — thư viện động công khai
add_library(vietime SHARED
  core/ime_api.cpp
)

target_include_directories(vietime PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/core")

target_link_libraries(vietime PRIVATE ime_core)

target_compile_definitions(vietime PRIVATE VIETIME_EXPORTS)

set_target_properties(vietime PROPERTIES
  CXX_VISIBILITY_PRESET hidden
  VISIBILITY_INLINES_HIDDEN ON
  VERSION ${PROJECT_VERSION}
  SOVERSION ${VIETIME_ABI_VERSION}
)

# Chương trình thử nghiệm nội bộ
add_executable(ime core/main.cpp)
target_link_libraries(ime PRIVATE ime_core)

enable_testing()

# ime_tests — test cho logic bên trong core. Link ime_core TĨNH, không
# đụng tới libvietime.
add_executable(ime_tests
  tests/check.cpp
  tests/test_main.cpp
  tests/test_utf8.cpp
  tests/test_normalize.cpp
  tests/test_tone_table.cpp
  tests/test_key_processor.cpp
  tests/test_syllable.cpp
  tests/test_telex.cpp
  tests/test_vni.cpp
  tests/test_uppercase.cpp
  tests/test_case_map.cpp
  tests/test_undo.cpp
  tests/test_api_util.cpp
  tests/test_unicode.cpp
  tests/test_rime_table.cpp
  tests/test_all_syllables.cpp
  tests/test_restore.cpp
)
target_link_libraries(ime_tests PRIVATE ime_core)
target_include_directories(ime_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/tests")
add_test(NAME core COMMAND ime_tests)

add_executable(api_tests
  tests/check.cpp
  tests/api_test_main.cpp
  tests/test_edge_case.cpp
  tests/test_api_contract.cpp
  tests/test_repeat_vowel.cpp
  platform/windows-hook/diff_apply.cpp
  tests/test_hook_apply.cpp
  platform/windows/typist.cpp
  platform/windows/game_chat.cpp
  platform/windows/settings.cpp
  platform/windows/macros.cpp
  core/utf8.cpp
  core/case_map.cpp
  tests/test_typist.cpp
  tests/test_macros.cpp
  tests/test_windows_settings.cpp
  platform/macos/composer.cpp
  tests/test_mac_composer.cpp
)
target_link_libraries(api_tests PRIVATE vietime)
target_include_directories(api_tests PRIVATE
  "${CMAKE_CURRENT_SOURCE_DIR}/tests"
  "${CMAKE_CURRENT_SOURCE_DIR}/platform/windows-hook"
  "${CMAKE_CURRENT_SOURCE_DIR}/platform/windows"
  "${CMAKE_CURRENT_SOURCE_DIR}/platform/macos")
add_test(NAME api COMMAND api_tests)

add_executable(type_sentence tests/type_sentence.c)
target_link_libraries(type_sentence PRIVATE vietime)
add_test(NAME c_sentence COMMAND type_sentence)

add_executable(fuzz_keys tests/fuzz_keys.cpp)
target_link_libraries(fuzz_keys PRIVATE vietime)
add_test(NAME fuzz COMMAND fuzz_keys 1 20000)

if(VIETIME_SANITIZE AND NOT MSVC AND NOT MINGW)
  set_tests_properties(core api c_sentence fuzz PROPERTIES
    ENVIRONMENT "ASAN_OPTIONS=detect_leaks=1:abort_on_error=1;UBSAN_OPTIONS=print_stacktrace=1:halt_on_error=1")
endif()

set_tests_properties(fuzz PROPERTIES TIMEOUT 300)

set(APP_VERSION 0.1.2)

if(WIN32 OR APPLE)
  add_library(vietime_static STATIC core/ime_api.cpp)
  target_include_directories(vietime_static PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/core")
  target_compile_definitions(vietime_static PUBLIC VIETIME_STATIC)
  target_link_libraries(vietime_static PUBLIC ime_core)
endif()

if(APPLE)
  enable_language(OBJCXX)
  set(CMAKE_OBJCXX_STANDARD 17)
  set(CMAKE_OBJCXX_STANDARD_REQUIRED ON)

  add_library(mac_session STATIC
    platform/macos/session.mm
    platform/macos/controller.mm
    platform/macos/composer.cpp
    platform/windows/typist.cpp
    platform/windows/macros.cpp
    platform/windows-hook/diff_apply.cpp
  )
  target_include_directories(mac_session PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/platform/macos"
    "${CMAKE_CURRENT_SOURCE_DIR}/platform/windows"
    "${CMAKE_CURRENT_SOURCE_DIR}/platform/windows-hook")
  target_link_libraries(mac_session PUBLIC
    vietime_static "-framework Cocoa" "-framework Carbon" "-framework InputMethodKit")
  target_compile_options(mac_session PUBLIC $<$<COMPILE_LANGUAGE:OBJCXX>:-fobjc-arc>)

  configure_file(platform/macos/Info.plist.in "${CMAKE_CURRENT_BINARY_DIR}/Info.plist" @ONLY)
  set_source_files_properties(platform/macos/letter.tiff PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
  add_executable(dauthanh MACOSX_BUNDLE platform/macos/main.mm platform/macos/letter.tiff)
  set_target_properties(dauthanh PROPERTIES
    OUTPUT_NAME DauThanh
    MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_BINARY_DIR}/Info.plist")
  target_link_libraries(dauthanh PRIVATE mac_session)
  target_link_options(dauthanh PRIVATE -ObjC)

  add_executable(test_session platform/macos/test_session.mm)
  target_link_libraries(test_session PRIVATE mac_session)
  add_test(NAME mac_session COMMAND test_session)
endif()

if(WIN32)
  enable_language(RC)

  string(REPLACE "." "," APP_VERSION_COMMAS "${APP_VERSION}")
  configure_file(platform/windows/app.rc.in "${CMAKE_CURRENT_BINARY_DIR}/app.rc" @ONLY)

  add_executable(dauthanh WIN32
    platform/windows/main.cpp
    platform/windows/panel.cpp
    platform/windows/draw.cpp
    platform/windows/hook.cpp
    platform/windows/system.cpp
    platform/windows/typist.cpp
    platform/windows/game_chat.cpp
    platform/windows/settings.cpp
    platform/windows/macros.cpp
    platform/windows/macro_window.cpp
    "${CMAKE_CURRENT_BINARY_DIR}/app.rc"
    platform/windows-hook/vk_to_cp.cpp
    platform/windows-hook/diff_apply.cpp
  )
  target_include_directories(dauthanh PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/platform/windows-hook")
  set_target_properties(dauthanh PROPERTIES OUTPUT_NAME DauThanh)
  target_compile_definitions(dauthanh PRIVATE UNICODE _UNICODE _WIN32_WINNT=0x0601)
  target_link_libraries(dauthanh PRIVATE
    vietime_static user32 gdi32 gdiplus comctl32 shell32 advapi32 version ole32 comdlg32 uxtheme)
  if(MINGW)
    target_link_options(dauthanh PRIVATE -static $<$<CONFIG:Release>:-s>)
  endif()

  add_executable(test_decode
    tests/check.cpp
    platform/windows-hook/test_windows_hook_main.cpp
    platform/windows-hook/test_decode.cpp
    platform/windows-hook/vk_to_cp.cpp
  )
  target_link_libraries(test_decode PRIVATE user32)
  target_include_directories(test_decode PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/platform/windows-hook"
    "${CMAKE_CURRENT_SOURCE_DIR}/tests")
  add_test(NAME decode COMMAND test_decode)
endif()

add_executable(type_keys tests/type_keys.cpp)
target_link_libraries(type_keys PRIVATE vietime)

set(vietime_targets
  ime_core vietime ime ime_tests api_tests type_sentence fuzz_keys type_keys)
if(WIN32)
  list(APPEND vietime_targets vietime_static dauthanh test_decode)
elseif(APPLE)
  list(APPEND vietime_targets vietime_static mac_session dauthanh test_session)
endif()
foreach(t ${vietime_targets})
  if(MSVC)
    target_compile_options(${t} PRIVATE /W4 /utf-8 $<$<CONFIG:Debug>:/WX>)
  else()
    target_compile_options(${t} PRIVATE
      $<$<COMPILE_LANGUAGE:C,CXX,OBJCXX>:-Wall;-Wextra;-Wshadow>
      $<$<AND:$<COMPILE_LANGUAGE:C,CXX,OBJCXX>,$<CONFIG:Debug>>:-Werror>)

    if(NOT MINGW AND NOT CMAKE_SYSTEM_NAME STREQUAL "Windows")
      target_compile_options(${t} PRIVATE
        "$<$<AND:$<CONFIG:Debug>,$<BOOL:${VIETIME_SANITIZE}>>:-fsanitize=address,undefined;-fno-sanitize-recover=all;-fno-omit-frame-pointer;-g>")
      target_link_options(${t} PRIVATE
        "$<$<AND:$<CONFIG:Debug>,$<BOOL:${VIETIME_SANITIZE}>>:-fsanitize=address,undefined>")
    endif()

    if(VIETIME_COVERAGE)
      target_compile_options(${t} PRIVATE --coverage -O0 -g)
      target_link_options(${t} PRIVATE --coverage)
    endif()
  endif()
endforeach()
