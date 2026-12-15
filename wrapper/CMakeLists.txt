cmake_minimum_required(VERSION 3.24)
project(bugsbunny_revived C)
if(NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
  message(FATAL_ERROR "The game is 32-bit: configure with -A Win32")
endif()
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# Our ddraw.dll, next to bin\bugs.exe: DirectDraw goes to the system's, the game gets its hooks.
add_library(ddraw SHARED src/main.c src/hooks.c src/gl.c src/audio.c src/iat.c src/log.c src/ddraw.def)
set_target_properties(ddraw PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/ddraw ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/ddraw)
target_compile_definitions(ddraw PRIVATE WIN32_LEAN_AND_MEAN _CRT_SECURE_NO_WARNINGS)
target_compile_options(ddraw PRIVATE /W3 /utf-8)
target_link_libraries(ddraw PRIVATE winmm dxguid psapi)

# deskrun.exe (tests): runs the game on a hidden desktop of its own, so tests never cover the screen or take the focus.
add_executable(deskrun ../tools/deskrun.c)
set_target_properties(deskrun PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/tools)
target_compile_definitions(deskrun PRIVATE _CRT_SECURE_NO_WARNINGS)
target_compile_options(deskrun PRIVATE /W3 /utf-8)
target_link_libraries(deskrun PRIVATE user32 gdi32)

# BugsBunny.exe, in the game folder: the language choice, then bin\bugs.exe.
add_executable(launcher WIN32 ../launcher/launcher.c ../launcher/launcher.manifest)
set_target_properties(launcher PROPERTIES OUTPUT_NAME BugsBunny RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/launcher)
target_compile_definitions(launcher PRIVATE _CRT_SECURE_NO_WARNINGS)
target_compile_options(launcher PRIVATE /W3 /utf-8)
target_link_libraries(launcher PRIVATE comctl32 shell32)
