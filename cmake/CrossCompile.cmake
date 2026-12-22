# Cross-compiling (the Android build, android/README.md).
#
# Some tools run during the build: file_to_c (shaders, icon, the patch
# binary), N64Recomp and RSPRecomp (game code and audio microcode from the
# ROM), and the MIPS toolchain for patches/. Built by this project they would
# be built for the target, which the build machine can't run. So when
# cross-compiling:
#
# - file_to_c comes from a desktop build of this project, through
#   BZ_HOST_TOOLS_DIR (its build folder, where file_to_c ends up), and is
#   given to rt64 and the rules in CMakeLists.txt as an imported target.
# - The ROM-derived sources aren't regenerated: RecompiledFuncs/,
#   RecompiledPatches/ and rsp/aspMain.cpp must already exist, made by a
#   desktop build with the ROM in place.

if (NOT CMAKE_CROSSCOMPILING)
    return()
endif()

set(BZ_HOST_TOOLS_DIR "" CACHE PATH "Build folder of a desktop build of this project, for its file_to_c (needed when cross-compiling)")

if (CMAKE_HOST_WIN32)
    set(bz_host_exe_suffix ".exe")
else()
    set(bz_host_exe_suffix "")
endif()

# Visual Studio-style generators put it in a configuration folder.
set(bz_host_file_to_c "")
foreach (candidate IN ITEMS "" "Release/" "RelWithDebInfo/" "Debug/")
    if (NOT bz_host_file_to_c AND EXISTS "${BZ_HOST_TOOLS_DIR}/${candidate}file_to_c${bz_host_exe_suffix}")
        set(bz_host_file_to_c "${BZ_HOST_TOOLS_DIR}/${candidate}file_to_c${bz_host_exe_suffix}")
    endif()
endforeach()
if (NOT BZ_HOST_TOOLS_DIR OR NOT bz_host_file_to_c)
    message(FATAL_ERROR
        "Cross-compiling needs a file_to_c built for this machine. Build the desktop version "
        "first (see BUILDING.md), then pass its build folder as -DBZ_HOST_TOOLS_DIR=<folder> "
        "(Android Studio: bz.hostToolsDir=<folder> in android/local.properties). "
        "Looked in: ${BZ_HOST_TOOLS_DIR}")
endif()
add_executable(file_to_c IMPORTED GLOBAL)
set_target_properties(file_to_c PROPERTIES IMPORTED_LOCATION "${bz_host_file_to_c}")
message(STATUS "Cross-compiling: using host file_to_c at ${bz_host_file_to_c}")

set(bz_missing_inputs "")
file(GLOB bz_recompiled_funcs "${CMAKE_SOURCE_DIR}/RecompiledFuncs/*.c")
if (NOT bz_recompiled_funcs)
    list(APPEND bz_missing_inputs "RecompiledFuncs/*.c")
endif()
foreach (input IN ITEMS
        RecompiledFuncs/recomp_overlays.inl
        RecompiledPatches/patches.c
        RecompiledPatches/patches_bin.c
        rsp/aspMain.cpp)
    if (NOT EXISTS "${CMAKE_SOURCE_DIR}/${input}")
        list(APPEND bz_missing_inputs "${input}")
    endif()
endforeach()
if (bz_missing_inputs)
    list(JOIN bz_missing_inputs "\n  " bz_missing_list)
    message(FATAL_ERROR
        "Cross-compiling uses the sources generated from the ROM by a desktop build, and these "
        "are missing:\n  ${bz_missing_list}\n"
        "Build the desktop version once with the ROM in place (see BUILDING.md); it writes them "
        "into this checkout.")
endif()
