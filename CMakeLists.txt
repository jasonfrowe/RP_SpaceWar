cmake_minimum_required(VERSION 3.28)

include(${CMAKE_CURRENT_LIST_DIR}/tools/rp6502.cmake)

project(RP_SpaceWar C CXX ASM)

find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(ART_PYTHON ${Python3_EXECUTABLE})

add_executable(RP_SpaceWar)
rp6502_align(RP_SpaceWar "XRAM_(?!IMG_|TILES_|MAP_|SFX_DATA|KEYBOARD|GAMEPAD|TXT$|HUD_|MSG$).*")

function(sw_sheet name w h xram_dest)
    set(out ${CMAKE_CURRENT_BINARY_DIR}/${name}.bin)
    add_custom_command(
        OUTPUT ${out}
        COMMAND ${ART_PYTHON} ${CMAKE_CURRENT_SOURCE_DIR}/tools/png2bin.py
            ${CMAKE_CURRENT_SOURCE_DIR}/images/${name}.png ${out} ${w} ${h} 4
        DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/tools/png2bin.py ${CMAKE_CURRENT_SOURCE_DIR}/images/${name}.png
        VERBATIM
    )
    rp6502_asset(RP_SpaceWar XRAM(${xram_dest}) ${out})
endfunction()

sw_sheet(needle      16 16 XRAM_IMG_NEEDLE)
sw_sheet(wedge       16 16 XRAM_IMG_WEDGE)
sw_sheet(sun         24 24 XRAM_IMG_SUN)
sw_sheet(phaser       8  8 XRAM_IMG_PHASER)
sw_sheet(torp         8  8 XRAM_IMG_TORP)
sw_sheet(flame        8  8 XRAM_IMG_FLAME)
sw_sheet(shield      24 24 XRAM_IMG_SHIELD)
sw_sheet(boom        24 24 XRAM_IMG_BOOM)
sw_sheet(tiles_space  8  8 XRAM_TILES_SPACE)
sw_sheet(tiles_hud    8  8 XRAM_TILES_HUD)

rp6502_asset(RP_SpaceWar XRAM(XRAM_PALETTES) images/palettes.bin)
rp6502_asset(RP_SpaceWar XRAM(XRAM_SFX_DATA) music/sfx.bin)

foreach(track Title Battle)
    rp6502_asset(RP_SpaceWar ${track}.vgm music/${track}.vgm)
endforeach()

rp6502_executable(RP_SpaceWar DATA default RESET default)
rp6502_web(RP_SpaceWar)

target_include_directories(RP_SpaceWar PRIVATE src)
target_compile_options(RP_SpaceWar PRIVATE -Oz -fno-unroll-loops -Wall -Wextra)
target_link_options(RP_SpaceWar PRIVATE -Oz -Wl,-mllvm,-inline-threshold=0)

target_sources(RP_SpaceWar PRIVATE
    src/main.c
    src/input.c
    src/math_fixed.c
    src/music.c
    src/opl.c
    src/sfx.c
    src/spacewar.c
    src/vgm.c
    src/video.c
)
