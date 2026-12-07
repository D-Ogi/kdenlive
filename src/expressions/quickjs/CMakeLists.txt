# SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
# The build of the JavaScript engine copy in this folder (see PROVENANCE): the target quickjs_lib, with the
# sources, defines and flags of the upstream library target. This file and .clang-format are Kdenlive's; the
# rest of the folder is the upstream release, unchanged.

add_library(quickjs_lib STATIC
    dtoa.c
    libregexp.c
    libunicode.c
    quickjs.c
)
set_target_properties(quickjs_lib PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON)
target_compile_definitions(quickjs_lib PRIVATE _GNU_SOURCE)
if(WIN32)
    target_compile_definitions(quickjs_lib PRIVATE WIN32_LEAN_AND_MEAN _WIN32_WINNT=0x0601)
endif()
if(MSVC AND NOT CMAKE_C_COMPILER_ID STREQUAL "Clang")
    # C11 atomics; vendored code is not ours to warn about
    target_compile_options(quickjs_lib PRIVATE /experimental:c11atomics /W0)
elseif(MSVC)
    target_compile_options(quickjs_lib PRIVATE /W0)
else()
    target_compile_options(quickjs_lib PRIVATE -w)
endif()
if(NOT WIN32)
    target_link_libraries(quickjs_lib PRIVATE m ${CMAKE_DL_LIBS})
endif()
find_package(Threads REQUIRED)
target_link_libraries(quickjs_lib PUBLIC Threads::Threads)
target_include_directories(quickjs_lib PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
