cmake_minimum_required(VERSION 3.10)
project(ManaPPC C CXX)

# Paths to the user's own game data (local.env, never committed).
set(MANA_INSTALL_DIR "" CACHE PATH "Installed German game (Chaos.exe, CFG/, ...)")
set(MANA_CD_DIR "" CACHE PATH "Files of the CD's data track (tools/extract_cd.py)")
set(MANA_MUSIC_DIR "" CACHE PATH "Music/TrackNN.aiff and toc.txt (tools/extract_cd.py)")
set(MANA_LANGUAGE "german" CACHE STRING "Game language (german, english)")
option(MANA_DEBUG_BUILD "Write ManaPPC-Debug.log" ON)
option(MANA_PROFILE "Build the frame profiler and write MANAPROF.csv" OFF)
set_property(CACHE MANA_LANGUAGE PROPERTY STRINGS german english)

if(NOT CMAKE_SYSTEM_NAME MATCHES "RetroPPC")
    message(FATAL_ERROR
        "Use a Retro68 toolchain: -DCMAKE_TOOLCHAIN_FILE=.../powerpc-apple-macos/cmake/retroppc.toolchain.cmake "
        "(the Linux host build is tools/host_run.sh)")
endif()

include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/SDL2Classic.cmake)

# The platform layer: the Windows APIs Chaos.exe imports (C). host.c is the
# Linux host build's shell and stays out of this list (tools/host_run.sh
# reads it from here).
set(MANA_PLATFORM_SOURCES
    Platform/win32_file.c
    Platform/win32_msg.c
    Platform/win32_ini.c
    Platform/mci_cdaudio.c
    Platform/ddraw.cpp
    Platform/amstream.cpp
    Platform/avi.c
    Platform/pcm.c
    Platform/mmio.c
    Platform/dsound.cpp
    third_party/indeo4/indeo4.c
    third_party/indeo4/ivi.c
    third_party/indeo4/ivi_dsp.c
    third_party/indeo4/indeo4_api.c
    third_party/indeo4/compat/ffcompat.c
    Platform/jpeg.c
    third_party/libjpeg/jdapimin.c
    third_party/libjpeg/jdapistd.c
    third_party/libjpeg/jdatasrc.c
    third_party/libjpeg/jdcoefct.c
    third_party/libjpeg/jdcolor.c
    third_party/libjpeg/jddctmgr.c
    third_party/libjpeg/jdhuff.c
    third_party/libjpeg/jdinput.c
    third_party/libjpeg/jdmainct.c
    third_party/libjpeg/jdmarker.c
    third_party/libjpeg/jdmaster.c
    third_party/libjpeg/jdmerge.c
    third_party/libjpeg/jdphuff.c
    third_party/libjpeg/jdpostct.c
    third_party/libjpeg/jdsample.c
    third_party/libjpeg/jcomapi.c
    third_party/libjpeg/jerror.c
    third_party/libjpeg/jidctint.c
    third_party/libjpeg/jidctfst.c
    third_party/libjpeg/jidctflt.c
    third_party/libjpeg/jidctred.c
    third_party/libjpeg/jmemmgr.c
    third_party/libjpeg/jmemnobs.c
    third_party/libjpeg/jquant1.c
    third_party/libjpeg/jquant2.c
    third_party/libjpeg/jutils.c
    third_party/libjpeg/jsimd_none.c
)
# The reconstructed game (C++), one file per original module.
set(MANA_GAME_SOURCES
    Chaos/Main.cpp
    Chaos/CdPlayer.cpp
    Chaos/Prefs.cpp
    Chaos/Screen.cpp
    Chaos/DDraw.cpp
    Chaos/Movie.cpp
    Chaos/Sound.cpp
    Chaos/WaveFile.cpp
    Chaos/File.cpp
    Chaos/Strings.cpp
    Chaos/Sprite.cpp
    Chaos/Font.cpp
    Chaos/Random.cpp
    Chaos/Cpu.cpp
    Chaos/Realm.cpp
    # Stand-ins for the modules not reconstructed yet.
    Chaos/Unported.cpp
)

# Quoted includes only for game headers (-iquote), so Mac headers never
# resolve to game headers of the same name; the Win32 stand-ins come last.
set(MANA_INCLUDE_OPTIONS
    "-iquote;${CMAKE_CURRENT_SOURCE_DIR}/Chaos"
    "-iquote;${CMAKE_CURRENT_SOURCE_DIR}/Platform"
    "-idirafter;${CMAKE_CURRENT_SOURCE_DIR}/Platform/win32-include")
set_source_files_properties(${MANA_PLATFORM_SOURCES} Platform/sdl.c Platform/mana_autotest.c Platform/mana_prof.c PROPERTIES
    COMPILE_OPTIONS "${MANA_INCLUDE_OPTIONS};-std=gnu99;-Wall;-Wextra;-Wno-unused-parameter")
# The COM interfaces of DirectDraw and AMStream are C++.
set_source_files_properties(Platform/ddraw.cpp Platform/amstream.cpp Platform/dsound.cpp PROPERTIES
    COMPILE_OPTIONS "${MANA_INCLUDE_OPTIONS};-iquote;${CMAKE_CURRENT_SOURCE_DIR}/third_party/indeo4;-std=gnu++98;-Wall;-Wextra;-Wno-unused-parameter")
# FFmpeg's Indeo 4 decoder (LGPL 2.1+) on its compatibility headers;
# changes for the port are marked "Mana PPC" in the sources (profiler
# zones, speed). It mixes int and int32_t pointers, which differ in name
# only (Retro68's int32_t is long).
set(MANA_INDEO4_SOURCES
    third_party/indeo4/indeo4.c third_party/indeo4/ivi.c third_party/indeo4/ivi_dsp.c
    third_party/indeo4/indeo4_api.c third_party/indeo4/compat/ffcompat.c)
# libjpeg-turbo's C decoder (IJG/BSD licences) for jpeg_read.
file(GLOB MANA_LIBJPEG_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/third_party/libjpeg/*.c)
set_source_files_properties(${MANA_LIBJPEG_SOURCES} PROPERTIES
    COMPILE_OPTIONS "-I${CMAKE_CURRENT_SOURCE_DIR}/third_party/libjpeg;-std=gnu99;-O3;-w")
set_source_files_properties(Platform/jpeg.c PROPERTIES
    COMPILE_OPTIONS "${MANA_INCLUDE_OPTIONS};-I${CMAKE_CURRENT_SOURCE_DIR}/third_party/libjpeg;-std=gnu99;-Wall")
set_source_files_properties(${MANA_INDEO4_SOURCES} PROPERTIES
    COMPILE_OPTIONS "-I${CMAKE_CURRENT_SOURCE_DIR}/third_party/indeo4/compat;-I${CMAKE_CURRENT_SOURCE_DIR}/third_party/indeo4;-iquote;${CMAKE_CURRENT_SOURCE_DIR}/Platform;-std=gnu99;-O3;-mcpu=604;-mtune=750;-w;-Wno-error=incompatible-pointer-types")
# The game is MSVC 6 C++ (Latin-1 strings).
set_source_files_properties(${MANA_GAME_SOURCES} PROPERTIES
    COMPILE_OPTIONS "${MANA_INCLUDE_OPTIONS};-std=gnu++98;-finput-charset=ISO-8859-1;-Wall;-Wno-unused-parameter;-Wno-stringop-truncation")

add_application(ManaPPC
    ${MANA_PLATFORM_SOURCES}
    Platform/sdl.c
    Platform/mana_autotest.c
    Platform/mana_prof.c
    Platform/sdl2_gl_stub.c
    ${MANA_GAME_SOURCES}
    Platform/mana_mac.r
    CREATOR MANA
)
set_target_properties(ManaPPC PROPERTIES
    COMPILE_OPTIONS "-O2;-ffunction-sections"
    LINK_FLAGS "-Wl,-gc-sections"
)
target_link_sdl2_classic(ManaPPC)
# HideMenuBar/ShowMenuBar (MenusLib, Mac OS 8.5 and later); the Display
# Manager for display_mode=switch (DisplayLib).
target_link_libraries(ManaPPC MenusLib DisplayLib)
string(TOUPPER "${MANA_LANGUAGE}" MANA_LANGUAGE_UPPER)
target_compile_definitions(ManaPPC PRIVATE MANA_LANGUAGE_${MANA_LANGUAGE_UPPER}=1)
if(MANA_PROFILE)
    target_compile_definitions(ManaPPC PRIVATE MANA_PROFILE=1)
endif()
if(MANA_DEBUG_BUILD)
    target_compile_definitions(ManaPPC PRIVATE MANA_DEBUG_BUILD=1)
endif()

# "ManaPPC Bundle": the application with the installed game, the CD's
# movies (the CD check measures them) and the Redbook tracks. Built from
# the user's own files; never committed.
if(MANA_INSTALL_DIR)
    set(MANA_BUNDLE_DIR "${CMAKE_CURRENT_BINARY_DIR}/ManaPPC Bundle")
    set(MANA_BUNDLE_STAMP "${MANA_BUNDLE_DIR}/.bundle-complete")
    set(MANA_BUNDLE_COMMANDS
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${MANA_BUNDLE_DIR}"
        COMMAND "${CMAKE_COMMAND}" -E copy_directory "${MANA_INSTALL_DIR}" "${MANA_BUNDLE_DIR}"
        COMMAND "${CMAKE_COMMAND}" -E remove -f "${MANA_BUNDLE_DIR}/Chaos.exe" "${MANA_BUNDLE_DIR}/jpeg.dll"
            "${MANA_BUNDLE_DIR}/Uninst.isu")
    if(MANA_CD_DIR)
        list(APPEND MANA_BUNDLE_COMMANDS
            COMMAND "${CMAKE_COMMAND}" -E copy_directory "${MANA_CD_DIR}/FMV" "${MANA_BUNDLE_DIR}/FMV")
    endif()
    if(MANA_MUSIC_DIR)
        list(APPEND MANA_BUNDLE_COMMANDS
            COMMAND "${CMAKE_COMMAND}" -E copy_directory "${MANA_MUSIC_DIR}" "${MANA_BUNDLE_DIR}/Music")
    endif()
    # The data is copied once per build dir (delete the stamp to refresh).
    add_custom_command(
        OUTPUT "${MANA_BUNDLE_STAMP}"
        ${MANA_BUNDLE_COMMANDS}
        COMMAND "${CMAKE_COMMAND}" -E touch "${MANA_BUNDLE_STAMP}"
        VERBATIM
    )
    add_custom_target(ManaPPC_BUNDLE ALL
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different
            "${CMAKE_CURRENT_BINARY_DIR}/ManaPPC.bin" "${MANA_BUNDLE_DIR}/ManaPPC.bin"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/options.cfg" "${MANA_BUNDLE_DIR}/options.cfg"
        DEPENDS "${MANA_BUNDLE_STAMP}" ManaPPC_APPL
        VERBATIM
    )
endif()
