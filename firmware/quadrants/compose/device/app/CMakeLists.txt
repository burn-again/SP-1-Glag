cmake_minimum_required(VERSION 3.20.0)

# Sixteen harbors of the composer's pieces as an SP-1 firmware. The board, power, watchdog, standby, battery, controls, LEDs, USB and audio are the Living
# LFO's copy of Glag's firmware shell (firmware/living_lfo/device, from Worldwave/Wakes, MIT), and the start-up code and the fast memset are Quadrants'
# (firmware/quadrants/device/app): both used where they are, not copied. The engine is ../engine, a copy of its own. See ../README.md.
set(USE_CCACHE 0 CACHE STRING "Never ccache" FORCE)

set(E ${CMAKE_CURRENT_SOURCE_DIR}/../engine)
set(QDAPP ${CMAKE_CURRENT_SOURCE_DIR}/../../../device/app CACHE PATH "Quadrants' app")
set(LL ${CMAKE_CURRENT_SOURCE_DIR}/../../../../living_lfo CACHE PATH "The Living LFO's folder")
set(SHELL ${LL}/device)
list(APPEND BOARD_ROOT ${SHELL})
set(KCONFIG_ROOT ${SHELL}/app/Kconfig)
set(CONF_FILE ${SHELL}/app/prj.conf)
list(APPEND EXTRA_CONF_FILE ${CMAKE_CURRENT_SOURCE_DIR}/hb.conf)
# -DHB_TOUR=1: the test firmware, which sails itself through everything and logs the load (src/hb_tour.h)
option(HB_TOUR "The tour and its log" OFF)
if(HB_TOUR)
	list(APPEND EXTRA_CONF_FILE ${CMAKE_CURRENT_SOURCE_DIR}/tour.conf)
endif()
set(DTC_OVERLAY_FILE ${SHELL}/app/app.overlay)
list(APPEND DTC_OVERLAY_FILE ${QDAPP}/hot.overlay)

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(harbors-sp1)

set(S ${SHELL}/app/src)
target_sources(app PRIVATE
	${S}/main.c
	${S}/sp1_led.c
	${S}/sp1_power.c
	${S}/sp1_batt.c
	${S}/sp1_standby.c
	${S}/sp1_console.c
	${S}/sp1_logbuf.c
	${S}/sp1_logring.c
	${S}/sp1_threads.c
	${S}/sp1_usbd.c
	${S}/sp1_controls.c
	${S}/sp1_display.c
	${S}/sp1_calib.c
	${S}/sp1_audio.c
	${S}/sp1_meter.c
	${S}/sp1_playrow.c
	src/hb_dev.c
	${QDAPP}/src/qd_mem.c
	${QDAPP}/src/qd_hot.c
)
set_source_files_properties(${QDAPP}/src/qd_mem.c PROPERTIES COMPILE_OPTIONS "-O2;-fno-builtin;-fno-tree-loop-distribute-patterns")
zephyr_linker_sources(SECTIONS ${QDAPP}/hot.ld)
zephyr_linker_sources(RAM_SECTIONS ${QDAPP}/hot_room.ld)
execute_process(COMMAND git -C ${E} rev-parse --short=7 HEAD OUTPUT_VARIABLE HB_COMMIT OUTPUT_STRIP_TRAILING_WHITESPACE)
# (one channel for the one speaker, and stereo as soon as headphones are in)
target_compile_definitions(app PRIVATE HB_COMMIT="${HB_COMMIT}" SP1_SPK_MONO SP1_AUDIO_STACK=5120)
if(HB_TOUR)
	target_compile_definitions(app PRIVATE HB_TOUR)
endif()
target_include_directories(app PRIVATE ${S} ${CMAKE_CURRENT_SOURCE_DIR}/src ${E}/living_lfo/glag)

# the engine at -O2 (the rest stays -Os), with the options the cycle count uses: the composer and the player with the looser float rules, Glag and Quadrants
# without them
set(HB_DEFS CX_DEVICE QD_DEVICE QD_HOT QD_TUNE GL_HOST_TUNE GL_SIN_FLASH LAB_HOT)
zephyr_library_named(harbors)
zephyr_library_sources(${E}/quadrants/compose/compose.c src/hb.c)
zephyr_library_compile_options(-O2 -ffast-math -fno-finite-math-only -ffp-contract=off -funroll-loops --param=max-unroll-times=4 -w)
zephyr_library_compile_definitions(${HB_DEFS})
zephyr_library_include_directories(${E}/quadrants/compose ${CMAKE_CURRENT_SOURCE_DIR}/src)
zephyr_library_named(engines)
zephyr_library_sources(${E}/living_lfo/tuner/lq_glag.c ${E}/living_lfo/tuner/lq.c ${E}/quadrants/compose/cx_tex.c ${E}/quadrants/airs.c ${E}/quadrants/drums.c
	${E}/quadrants/kits.c)
zephyr_library_compile_options(-O2 -ffp-contract=off -fno-math-errno -w)
zephyr_library_compile_definitions(${HB_DEFS})
target_link_libraries(app PRIVATE harbors engines)
