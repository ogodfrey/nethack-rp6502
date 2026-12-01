cmake_minimum_required(VERSION 3.28)

# NetHack for the Picocomputer RP6502. Port files live in sys/rp6502.

include(${CMAKE_CURRENT_LIST_DIR}/tools/rp6502.cmake)

project(NETHACK-RP6502 C ASM)

# Build the game with mons[] and objects[] in XRAM (see include/rp6502xram.h).
# The game does not link yet; this compiles the modules with the accessors.
option(RP6502_XRAM_TABLES "Compile the game with mons[], objects[] and the level map in XRAM" OFF)
option(RP6502_TABLES_FILE "Stream mons[] and objects[] from storage instead of loading them into XRAM (needs RP6502_XRAM_TABLES)" OFF)
if(RP6502_TABLES_FILE AND NOT RP6502_XRAM_TABLES)
    message(FATAL_ERROR "RP6502_TABLES_FILE needs RP6502_XRAM_TABLES")
endif()

# Milestone 1: console/DECgraphics/keyboard test ROM.
add_executable(dectest)
rp6502_asset(dectest help sys/rp6502/dectest.txt)
rp6502_executable(dectest DATA default RESET default)
target_sources(dectest PRIVATE
    sys/rp6502/dectest.c
)

# Milestone 2: the game itself.  cc65 cannot compile it (stack frames
# over 256 bytes; see sys/rp6502/FEASIBILITY.md), so it needs llvm-mos.
if(DEFINED LLVM_MOS_PLATFORM)
    # Headers that makedefs generates (pm.h, onames.h, date.h) come from
    # host-built utilities.
    set(NH_GEN ${CMAKE_BINARY_DIR}/gen)
    # hostgen.sh is a POSIX script with no reliable execute bit on Windows, so
    # run it through sh there (MSYS2 or Git for Windows), with its tools (mkdir,
    # cc) on PATH.
    if(CMAKE_HOST_WIN32)
        find_program(NH_SH NAMES sh
            PATHS C:/msys64/usr/bin "$ENV{ProgramFiles}/Git/usr/bin"
            REQUIRED)
        get_filename_component(NH_SH_BIN "${NH_SH}" DIRECTORY)
        get_filename_component(NH_MSYS "${NH_SH_BIN}/../.." ABSOLUTE)
        set(NH_HOSTGEN_PATH "${NH_SH_BIN};${NH_MSYS}/ucrt64/bin;$ENV{PATH}")
    else()
        set(NH_SH sh)
        set(NH_HOSTGEN_PATH "$ENV{PATH}")
    endif()
    add_custom_command(
        OUTPUT ${NH_GEN}/include/pm.h ${NH_GEN}/include/onames.h
               ${NH_GEN}/include/date.h
        COMMAND ${CMAKE_COMMAND} -E env "PATH=${NH_HOSTGEN_PATH}"
                ${NH_SH} ${CMAKE_SOURCE_DIR}/sys/rp6502/tools/hostgen.sh
                ${CMAKE_SOURCE_DIR} ${NH_GEN}
        DEPENDS sys/rp6502/tools/hostgen.sh util/makedefs.c src/monst.c
                src/objects.c include/monst.h include/objclass.h
                include/permonst.h include/rp6502conf.h
        COMMENT "Generating NetHack headers with host makedefs"
        VERBATIM
    )
    add_custom_target(nethack_gen DEPENDS ${NH_GEN}/include/pm.h)

    file(STRINGS sys/rp6502/sources.txt NH_SOURCES REGEX "^[^#]")

    # String literals in function bodies are read from msg.idx/msg.dat at run
    # time, so the modules are compiled from copies that strtab.py rewrote (see
    # include/msg.h). The monster and object tables keep their literals.
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    set(NH_MSG_DIR ${NH_GEN}/msgsrc)
    set(NH_MSG_FILES ${NH_MSG_DIR}/msg.dat ${NH_MSG_DIR}/msg.idx)
    set(NH_MSG_DEPS sys/rp6502/tools/strtab.py sys/rp6502/msgids.txt
        sys/rp6502/sources.txt)
    set(NH_OBJ_SOURCES)
    foreach(f IN LISTS NH_SOURCES)
        if(f MATCHES "^src/" AND NOT f MATCHES "^src/(monst|monnames|objects)\\.c$")
            list(APPEND NH_MSG_FILES ${NH_MSG_DIR}/${f})
            list(APPEND NH_MSG_DEPS ${f})
            list(APPEND NH_OBJ_SOURCES ${NH_MSG_DIR}/${f})
        else()
            list(APPEND NH_OBJ_SOURCES ${f})
        endif()
    endforeach()
    add_custom_command(
        OUTPUT ${NH_MSG_FILES}
        COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/sys/rp6502/tools/strtab.py
                ${CMAKE_CURRENT_SOURCE_DIR} ${NH_MSG_DIR}
                --sources ${CMAKE_CURRENT_SOURCE_DIR}/sys/rp6502/sources.txt
        DEPENDS ${NH_MSG_DEPS}
        COMMENT "Rewriting string literals to message ids"
        VERBATIM
    )
    add_custom_target(nethack_msg DEPENDS ${NH_MSG_FILES})

    # The full game does not fit in 64K without the overlay system (milestone
    # 3), so for now the modules are compiled as an object library only.
    add_library(nethack_objs OBJECT ${NH_OBJ_SOURCES} sys/share/random.c
                sys/rp6502/msgfetch.c sys/rp6502/rp6502file.c)
    add_dependencies(nethack_objs nethack_gen nethack_msg)
    target_include_directories(nethack_objs PRIVATE ${NH_GEN}/include include)
    target_compile_definitions(nethack_objs PRIVATE RP6502 "MSG_DIR=\"ROM:\"")
    # -Oz -fno-inline is ~4% smaller than -Os and keeps single-caller statics
    # out of line, so no function is too big for an overlay slot.
    target_compile_options(nethack_objs PRIVATE -Oz -fno-inline -fno-lto
        -ffunction-sections -fdata-sections)
    if(RP6502_XRAM_TABLES)
        # monst.c and objects.c drop their arrays in this configuration, so
        # the game image has no RAM copy of mons[] or objects[]. The RAM
        # copies are built only by the xram_monst/xram_objs image libraries.
        target_compile_definitions(nethack_objs PRIVATE RP6502_MONS_XRAM
            RP6502_LEV_XRAM)
    endif()

    # Prototype: mons[] copied to XRAM and read back through the fetch cache.
    # monst.c is built with mons renamed, so the test has a RAM copy to load.
    add_library(xram_monst OBJECT src/monst.c)
    add_dependencies(xram_monst nethack_gen)
    target_include_directories(xram_monst PRIVATE ${NH_GEN}/include include)
    target_compile_definitions(xram_monst PRIVATE RP6502 RP6502_MONS_RAM
        mons=rp6502_ram_mons)
    target_compile_options(xram_monst PRIVATE -Oz -fno-inline -fno-lto
        -ffunction-sections -fdata-sections)

    # Same for objects[]: objects.c is built with the table renamed to a RAM
    # copy for the image. The game itself never has this copy.
    add_library(xram_objs OBJECT src/objects.c)
    add_dependencies(xram_objs nethack_gen)
    target_include_directories(xram_objs PRIVATE ${NH_GEN}/include include)
    target_compile_definitions(xram_objs PRIVATE RP6502 RP6502_MONS_RAM
        objects=rp6502_ram_objects)
    target_compile_options(xram_objs PRIVATE -Oz -fno-inline -fno-lto
        -ffunction-sections -fdata-sections)

    # The names are not part of either image: mons_names[] is ordinary RAM.
    add_library(xram_names OBJECT src/monnames.c)
    add_dependencies(xram_names nethack_gen)
    target_include_directories(xram_names PRIVATE ${NH_GEN}/include include)
    target_compile_definitions(xram_names PRIVATE RP6502)
    target_compile_options(xram_names PRIVATE -Oz -fno-inline -fno-lto
        -ffunction-sections -fdata-sections)

    add_executable(xramtest)
    # The XRAM images of the tables are byproducts of the link: after the
    # link, elfsym.py copies each table's initial data from the output, so the
    # pointers in the image match this program. The addresses come from
    # include/xram.h.
    file(STRINGS include/xram.h MONS_XRAM_LINE REGEX "^#define MONS_XRAM_ADDR")
    string(REGEX MATCH "0x[0-9a-fA-F]+" MONS_XRAM_ADDR "${MONS_XRAM_LINE}")
    file(STRINGS include/xram.h OBJS_XRAM_LINE REGEX "^#define OBJS_XRAM_ADDR")
    string(REGEX MATCH "0x[0-9a-fA-F]+" OBJS_XRAM_ADDR "${OBJS_XRAM_LINE}")
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    add_custom_command(TARGET xramtest POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory $<TARGET_FILE_DIR:xramtest>
        COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/sys/rp6502/tools/elfsym.py
                $<TARGET_FILE:xramtest>.elf rp6502_ram_mons
                $<TARGET_FILE_DIR:xramtest>/mons.bin
        COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/sys/rp6502/tools/elfsym.py
                $<TARGET_FILE:xramtest>.elf rp6502_ram_objects
                $<TARGET_FILE_DIR:xramtest>/objects.bin
        VERBATIM)
    set_property(TARGET xramtest APPEND PROPERTY LINK_DEPENDS
        ${CMAKE_CURRENT_SOURCE_DIR}/sys/rp6502/tools/elfsym.py)
    rp6502_byproduct(xramtest XRAM(${MONS_XRAM_ADDR}) mons.bin)
    rp6502_byproduct(xramtest XRAM(${OBJS_XRAM_ADDR}) objects.bin)
    rp6502_executable(xramtest DATA default RESET default)
    target_sources(xramtest PRIVATE
        sys/rp6502/xramtest.c
        sys/rp6502/rp6502xram.c
        $<TARGET_OBJECTS:xram_monst>
        $<TARGET_OBJECTS:xram_objs>
        $<TARGET_OBJECTS:xram_names>
    )
    # objects[] is not linked into the program; its name is given the XRAM
    # address, so &objects[i] is the address in the image.
    target_link_options(xramtest PRIVATE -Wl,--defsym,objects=${OBJS_XRAM_ADDR})
    add_dependencies(xramtest nethack_gen)
    target_include_directories(xramtest PRIVATE ${NH_GEN}/include include)
    target_compile_definitions(xramtest PRIVATE RP6502 RP6502_MONS_XRAM)
    target_compile_options(xramtest PRIVATE -Oz -fno-inline -fno-lto
        -ffunction-sections -fdata-sections)

    # The whole game as one program, to measure what the link needs. There are
    # no data assets yet, so it cannot run; the link reports what does not fit.
    add_executable(nethack EXCLUDE_FROM_ALL)
    add_dependencies(nethack nethack_objs)
    # The message tables are named assets, opened by the game as ROM:msg.idx
    # and ROM:msg.dat (see sys/rp6502/msgfetch.c).
    rp6502_asset(nethack msg.dat ${NH_MSG_DIR}/msg.dat)
    rp6502_asset(nethack msg.idx ${NH_MSG_DIR}/msg.idx)
    target_sources(nethack PRIVATE $<TARGET_OBJECTS:nethack_objs>)
    target_include_directories(nethack PRIVATE ${NH_GEN}/include include)
    target_compile_definitions(nethack PRIVATE RP6502)
    target_compile_options(nethack PRIVATE -Oz -fno-inline -fno-lto
        -ffunction-sections -fdata-sections)
    if(RP6502_XRAM_TABLES)
        target_sources(nethack PRIVATE sys/rp6502/rp6502xram.c
            sys/rp6502/rp6502lev.c)
        target_compile_definitions(nethack PRIVATE RP6502_MONS_XRAM
            RP6502_LEV_XRAM)
        target_link_options(nethack PRIVATE -Wl,--defsym,objects=${OBJS_XRAM_ADDR})
        # The link map shows what the linker keeps from each module.
        target_link_options(nethack PRIVATE -Wl,-Map=${CMAKE_CURRENT_BINARY_DIR}/nethack.map)
        # The table images come from xramtest. They hold no pointers, so they
        # match this program's layout too.
        add_dependencies(nethack xramtest)
        if(RP6502_TABLES_FILE)
            # The file backend (rp6502xram.c) copies the images from ROM into
            # storage at start, so they are named assets, not XRAM byproducts.
            target_compile_definitions(nethack PRIVATE RP6502_TABLES_FILE)
            rp6502_asset(nethack mons.bin ${CMAKE_CURRENT_BINARY_DIR}/xramtest/mons.bin)
            rp6502_asset(nethack objects.bin ${CMAKE_CURRENT_BINARY_DIR}/xramtest/objects.bin)
        else()
            add_custom_command(TARGET nethack POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy
                    $<TARGET_FILE_DIR:xramtest>/mons.bin
                    $<TARGET_FILE_DIR:nethack>/mons.bin
                COMMAND ${CMAKE_COMMAND} -E copy
                    $<TARGET_FILE_DIR:xramtest>/objects.bin
                    $<TARGET_FILE_DIR:nethack>/objects.bin
                VERBATIM)
            rp6502_byproduct(nethack XRAM(${MONS_XRAM_ADDR}) mons.bin)
            rp6502_byproduct(nethack XRAM(${OBJS_XRAM_ADDR}) objects.bin)
        endif()
    endif()
    rp6502_executable(nethack DATA default RESET default)

    # Storage test for the message tables: msgtest reads every string through
    # msgfetch.c and prints a checksum. The tables are its ROM assets (see
    # sys/rp6502/msgtest.c).
    add_executable(msgtest)
    add_dependencies(msgtest nethack_gen nethack_msg)
    rp6502_asset(msgtest msg.dat ${NH_MSG_DIR}/msg.dat)
    rp6502_asset(msgtest msg.idx ${NH_MSG_DIR}/msg.idx)
    target_sources(msgtest PRIVATE sys/rp6502/msgtest.c sys/rp6502/msgfetch.c)
    target_include_directories(msgtest PRIVATE ${NH_GEN}/include include)
    target_compile_definitions(msgtest PRIVATE RP6502 "MSG_DIR=\"ROM:\"")
    target_compile_options(msgtest PRIVATE -Oz -fno-inline -fno-lto
        -ffunction-sections -fdata-sections)
    rp6502_executable(msgtest DATA default RESET default)

    # Self-check of the XRAM tables the game keeps in XRAM (planetest.c and
    # rp6502lev.c). The expected output is "planes: 0 bad of N".
    add_executable(planetest)
    add_dependencies(planetest nethack_gen)
    target_sources(planetest PRIVATE sys/rp6502/planetest.c sys/rp6502/rp6502lev.c)
    target_include_directories(planetest PRIVATE ${NH_GEN}/include include)
    target_compile_definitions(planetest PRIVATE RP6502 RP6502_LEV_XRAM)
    target_compile_options(planetest PRIVATE -Oz -fno-inline -fno-lto
        -ffunction-sections -fdata-sections)
    rp6502_executable(planetest DATA default RESET default)

    # NetHack 1.3d (nh13d/), the port base chosen on 2026-12-01 (see
    # NEXT_STEPS.md). The RP6502 platform files are rpmain.c, rptty.c and
    # rpunix.c; the files of the other platforms and the build tools are left
    # out. The source is K&R C, so it is compiled as gnu89.
    file(GLOB NH13D_NAMES CONFIGURE_DEPENDS RELATIVE
        ${CMAKE_CURRENT_SOURCE_DIR}/nh13d nh13d/*.c)
    list(FILTER NH13D_NAMES EXCLUDE REGEX
        "^(makedefs|ioctl|unixmain|unixtty|unixunix|pcmain|pctty|pcunix|msdos|dump|livelog)\\.c$")
    set(NH13D_OPTIONS -Oz -fno-inline -fno-lto -ffunction-sections
        -fdata-sections -std=gnu89 -w
        -Wno-error=implicit-function-declaration -Wno-error=implicit-int
        -Wno-error=int-conversion -Wno-error=incompatible-pointer-types
        -Wno-error=return-type)

    # Strings that are passed straight to a function are read from storage
    # (nh13d/msg.h), so the modules are compiled from copies that strtab.py
    # rewrote. Literals that the source stores stay in RAM: --call-args keeps
    # everything that is not a plain call argument, and --keep-callee names
    # the functions that save a string argument for later (found with
    # sys/rp6502/tools/keepargs.py: the occupation text and the cause of
    # death).
    set(NH13D_MSG_DIR ${NH_GEN}/nh13dmsg)
    set(NH13D_KEEP set_occupation,done,losehp,poisoned,thitu)
    string(REPLACE ";" "\n" NH13D_LIST "${NH13D_NAMES}")
    file(WRITE ${NH13D_MSG_DIR}/sources.txt "${NH13D_LIST}\n")
    set(NH13D_MSG_SOURCES)
    set(NH13D_MSG_DEPS sys/rp6502/tools/strtab.py)
    foreach(f IN LISTS NH13D_NAMES)
        list(APPEND NH13D_MSG_SOURCES ${NH13D_MSG_DIR}/${f})
        list(APPEND NH13D_MSG_DEPS nh13d/${f})
    endforeach()
    add_custom_command(
        OUTPUT ${NH13D_MSG_SOURCES} ${NH13D_MSG_DIR}/msg.dat
               ${NH13D_MSG_DIR}/msg.idx
        COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/sys/rp6502/tools/strtab.py
                ${CMAKE_CURRENT_SOURCE_DIR}/nh13d ${NH13D_MSG_DIR}
                ${NH13D_MSG_DIR}/sources.txt --ids "" --call-args
                --max-len 128 --keep-callee ${NH13D_KEEP}
        DEPENDS ${NH13D_MSG_DEPS}
        COMMENT "Rewriting NetHack 1.3d call-argument strings to message ids"
        VERBATIM
    )
    add_custom_target(nh13d_msg DEPENDS ${NH13D_MSG_DIR}/msg.dat)

    add_library(nh13d_objs OBJECT ${NH13D_MSG_SOURCES} sys/rp6502/msgfetch.c)
    add_dependencies(nh13d_objs nh13d_msg)
    target_include_directories(nh13d_objs PRIVATE nh13d)
    target_compile_definitions(nh13d_objs PRIVATE RP6502 "MSG_DIR=\"ROM:\"")
    target_compile_options(nh13d_objs PRIVATE ${NH13D_OPTIONS})

    # The whole game as one program, to measure what the link keeps. The code
    # cannot fit without overlays, so this link fails on region overflow; the
    # map it writes (nh13d.map) is the result. Read it with mapsizes.py.
    add_executable(nh13d EXCLUDE_FROM_ALL)
    add_dependencies(nh13d nh13d_objs)
    target_sources(nh13d PRIVATE $<TARGET_OBJECTS:nh13d_objs>)
    target_link_options(nh13d PRIVATE -Wl,-Map=${CMAKE_CURRENT_BINARY_DIR}/nh13d.map)
    rp6502_executable(nh13d DATA default RESET default)
endif()
