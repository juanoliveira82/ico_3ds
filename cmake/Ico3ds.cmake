# cmake/Ico3ds.cmake: the Nintendo 3DS build (ICO_3DS=ON, the 3ds preset).
#
# Included by the top-level CMakeLists.txt before any target exists, so the
# definitions below reach every source. docs/3DS.md describes the build;
# port/3ds/ holds the 3DS platform files.
#
# The build is cross-compiled with devkitARM through devkitPro's CMake
# toolchain file ($DEVKITPRO/cmake/3DS.cmake), and the program is packaged
# as a .3dsx for the Homebrew Launcher with devkitPro's tools.

if(NOT ICO_3DS)
    return()
endif()

if(NOT DEFINED ENV{DEVKITPRO} AND NOT DEFINED DEVKITPRO)
    message(FATAL_ERROR "ICO_3DS=ON needs devkitPro: set DEVKITPRO and configure with the 3ds "
                        "preset (docs/3DS.md)")
endif()
if(NOT DEFINED DEVKITPRO)
    set(DEVKITPRO "$ENV{DEVKITPRO}")
endif()

# The first milestone is the headless build: the game runs, nothing is drawn
# (docs/3DS.md, "Milestones").
if(NOT ICO_HEADLESS)
    message(FATAL_ERROR "ICO_3DS=ON is headless only for now: configure with -DICO_HEADLESS=ON")
endif()

# ICO_3DS: the 3DS branches of the shared port code.
# The rest are the shared headers' tunables (each one is #ifndef-guarded
# where it is defined), sized for the 3DS's 32-bit address space and its
# 64 MB (Old 3DS) of application memory:
#   ICO_ARENA_PIN_BASE=0      port/platform/arena.h: no pinned arena (the
#                             pinned base only serves save states)
#   ICO_FIBER_POOL_BASE=0     port/platform/fiber.h: no pinned fiber pool
#   ICO_FIBER_STACK_SIZE      256 KB per game thread, as on the PC (128 KB
#                             overflowed thread 14 at stage 1 on an Old 3DS)
#   ICO_FIBER_STACK_COMMIT_BYTES  only the top 32 KB of each stack is
#                             committed up front; the rest is committed when
#                             the thread first touches it
#                             (port/3ds/stack_fault_3ds.c). Whole stacks ran
#                             out of memory after some 40 threads.
#   ICO_FIBER_HOST_STACK_SIZE 1 MB for the host fiber instead of 32 MB
#   ICO_FIBER_SLOT_ALIGN      pool slots rounded to a page, not 64 KB
#   ICO_SCHED_MAX_THREADS,    128 game threads (ids 1..127) instead of 256:
#   ICO_FIBER_POOL_SLOTS      stage 1 starts 13 and InitIcoMisc many more,
#                             and 128 slots of 264 KB (34 MB of address
#                             space) fit beside the arena where 256 would not
#   ICO_EXTRACT_HASH_CHUNK    256 KB reads for the disc hashes instead of
#                             1 MB (two of the buffers are static)
add_compile_definitions(
    ICO_3DS=1
    ICO_ARENA_PIN_BASE=0
    ICO_FIBER_POOL_BASE=0
    ICO_FIBER_STACK_SIZE=262144
    ICO_FIBER_STACK_COMMIT_BYTES=32768
    ICO_FIBER_HOST_STACK_SIZE=1048576
    ICO_FIBER_SLOT_ALIGN=4096
    ICO_SCHED_MAX_THREADS=128
    ICO_FIBER_POOL_SLOTS=128
    ICO_EXTRACT_HASH_CHUNK=262144)

# Enums are 4 bytes, as on the PS2 (and every other build). devkitARM's GCC
# targets the bare-metal Arm EABI, where an enum is as small as its values
# allow by default; the game's records hold enums at fixed offsets
# (the generated tables check them: port/data/gen/*/table_desc.c), so that
# would break them. libctru and newlib are built with small enums: the linker
# warns about the difference for every object, so the warning is turned off.
# Nothing crosses that boundary by layout: the libctru records the port uses
# (PrintConsole) hold no enums, and enum arguments travel in 32-bit registers
# either way.
add_compile_options(-fno-short-enums)
add_link_options(-Wl,--no-enum-size-warning)

# The 3DS sources of the program (the shared ones come from CMakeLists.txt;
# port/3ds/vm_reserve_3ds.c replaces port/platform/vm_reserve.c in
# ico_platform, port/platform/CMakeLists.txt).
set(ICO_3DS_PROGRAM_SOURCES
    port/3ds/disc_check_3ds.c
    port/3ds/main_3ds.c
    port/3ds/heap_3ds.c
    port/3ds/log_3ds.c
    port/3ds/posix_3ds.c
    port/3ds/stack_fault_3ds.c
    port/3ds/status_3ds.c)

# The stack fault handler runs between two instructions of a game thread,
# and the kernel saves only the core registers for it: it must leave the
# VFP registers alone (port/3ds/stack_fault_3ds.c).
include(CheckCCompilerFlag)
check_c_compiler_flag(-mgeneral-regs-only ICO_3DS_CC_GENERAL_REGS_ONLY)
if(ICO_3DS_CC_GENERAL_REGS_ONLY)
    set_source_files_properties("${CMAKE_SOURCE_DIR}/port/3ds/stack_fault_3ds.c"
        PROPERTIES COMPILE_OPTIONS "-mgeneral-regs-only")
endif()

# ico_3ds_package(target): the target's ELF packaged as ico.3dsx, with the
# Homebrew Launcher's title, description, author and icon (an .smdh file).
# The target `ico_3dsx` builds it: cmake --build --preset 3ds.
function(ico_3ds_package target)
    find_program(ICO_SMDHTOOL smdhtool HINTS "${DEVKITPRO}/tools/bin" REQUIRED)
    find_program(ICO_3DSXTOOL 3dsxtool HINTS "${DEVKITPRO}/tools/bin" REQUIRED)
    # the project's logo, 48 x 48 (libctru's default icon if it is missing)
    set(icon "${CMAKE_SOURCE_DIR}/port/3ds/icon.png")
    if(NOT EXISTS "${icon}")
        set(icon "${DEVKITPRO}/libctru/default_icon.png")
    endif()
    set(smdh "${CMAKE_BINARY_DIR}/ico.smdh")
    set(out "${CMAKE_BINARY_DIR}/ico.3dsx")
    add_custom_command(
        OUTPUT "${smdh}"
        COMMAND "${ICO_SMDHTOOL}" --create "ICO" "ICO for the Nintendo 3DS (unofficial port)"
                "ico_3ds contributors" "${icon}" "${smdh}"
        DEPENDS "${icon}"
        VERBATIM)
    add_custom_command(
        OUTPUT "${out}"
        COMMAND "${ICO_3DSXTOOL}" "$<TARGET_FILE:${target}>" "${out}" "--smdh=${smdh}"
        DEPENDS ${target} "${smdh}"
        VERBATIM)
    add_custom_target(ico_3dsx ALL DEPENDS "${out}")
    ico_3ds_package_cia(${target} "${smdh}")
endfunction()

# The .cia's memory mode (port/3ds/ico.rsf.in lists them). 96MB crashed the
# HOME Menu on an Old 3DS, which stays loaded beside the game and is left
# too little memory, so the default is 80MB: about 60 MB to commit, enough
# for the arena. Try another with -DICO_3DS_CIA_SYSTEM_MODE=72MB.
set(ICO_3DS_CIA_SYSTEM_MODE "80MB" CACHE STRING
    "Memory mode of the .cia build on an Old 3DS: 64MB, 72MB, 80MB or 96MB")
set_property(CACHE ICO_3DS_CIA_SYSTEM_MODE PROPERTY STRINGS 64MB 72MB 80MB 96MB)

# ico_3ds_package_cia(target smdh): the same ELF as an installable ico.cia,
# in the memory mode above (port/3ds/ico.rsf.in says why). Needs makerom,
# which devkitPro does not ship (docs/3DS.md, "The .cia build"); without it
# the target is left out with one message. The HOME Menu banner is
# port/3ds/banner.bnr, made once from banner.png and banner.wav beside it
# (the command is in docs/3DS.md). The target `ico_cia` builds it:
# cmake --build --preset 3ds-cia.
function(ico_3ds_package_cia target smdh)
    find_program(ICO_MAKEROM makerom HINTS "${DEVKITPRO}/tools/bin")
    if(NOT ICO_MAKEROM)
        message(STATUS "ico_cia: not built (needs makerom; docs/3DS.md)")
        return()
    endif()
    set(out "${CMAKE_BINARY_DIR}/ico.cia")
    set(rsf "${CMAKE_BINARY_DIR}/ico.rsf")
    configure_file("${CMAKE_SOURCE_DIR}/port/3ds/ico.rsf.in" "${rsf}" @ONLY)
    message(STATUS "ico_cia: memory mode ${ICO_3DS_CIA_SYSTEM_MODE}")
    set(banner "${CMAKE_SOURCE_DIR}/port/3ds/banner.bnr")
    # the .smdh is the HOME Menu icon, as for the .3dsx
    add_custom_command(
        OUTPUT "${out}"
        COMMAND "${ICO_MAKEROM}" -f cia -o "${out}" -elf "$<TARGET_FILE:${target}>"
                -rsf "${rsf}" -icon "${smdh}" -banner "${banner}" -exefslogo -target t
        DEPENDS ${target} "${smdh}" "${banner}" "${rsf}"
        VERBATIM)
    add_custom_target(ico_cia DEPENDS "${out}")
endfunction()
