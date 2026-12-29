cmake_minimum_required(VERSION 3.20.0)

# Quadrants for the SP-1. The board, power, watchdog, standby, battery, controls, LEDs, USB and
# audio are the Living LFO's copy of Glag's firmware shell (../../../living_lfo/device, from
# Worldwave/Wakes, MIT), used where they are and not copied. This folder adds the controls and
# the instrument. See ../README.md.
set(USE_CCACHE 0 CACHE STRING "Never ccache" FORCE)

set(QD ${CMAKE_CURRENT_SOURCE_DIR}/../..)
set(SHELL ${QD}/../living_lfo/device)
list(APPEND BOARD_ROOT ${SHELL})
set(KCONFIG_ROOT ${SHELL}/app/Kconfig)
set(CONF_FILE ${SHELL}/app/prj.conf)
list(APPEND EXTRA_CONF_FILE ${CMAKE_CURRENT_SOURCE_DIR}/quadrants.conf)
# -DQD_TOUR=1: the test firmware, which plays itself through the harbors and logs the load (src/qd_tour.h)
option(QD_TOUR "The tour and its log" OFF)
if(QD_TOUR)
	list(APPEND EXTRA_CONF_FILE ${CMAKE_CURRENT_SOURCE_DIR}/tour.conf)
endif()
if(QD_SIDEC AND NOT QD_TOUR)
	list(APPEND EXTRA_CONF_FILE ${CMAKE_CURRENT_SOURCE_DIR}/sidec.conf)
endif()
# QD_HOT: what runs every ms goes to RAM (hot.ld)
option(QD_HOT "The busiest code runs from RAM" ON)
set(DTC_OVERLAY_FILE ${SHELL}/app/app.overlay)
if(QD_HOT)
	list(APPEND DTC_OVERLAY_FILE ${CMAKE_CURRENT_SOURCE_DIR}/hot.overlay)
endif()

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(quadrants-sp1)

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
	src/qd_dev.c
	src/qd_mem.c
)
set_source_files_properties(src/qd_mem.c PROPERTIES COMPILE_OPTIONS "-O2;-fno-builtin;-fno-tree-loop-distribute-patterns")
if(QD_TOUR)
	execute_process(COMMAND git -C ${QD} rev-parse --short=7 HEAD OUTPUT_VARIABLE QD_COMMIT OUTPUT_STRIP_TRAILING_WHITESPACE)
	target_compile_definitions(app PRIVATE QD_TOUR QD_COMMIT="${QD_COMMIT}")
endif()
# (one channel for the one speaker, and stereo as soon as headphones are in)
target_compile_definitions(app PRIVATE SP1_SPK_MONO SP1_AUDIO_STACK=4096)   # (1.9 KB of the stack's 5 were never used on the SP-1)
if(QD_HOT)
	target_sources(app PRIVATE src/qd_hot.c)
	zephyr_linker_sources(SECTIONS hot.ld)
	zephyr_linker_sources(RAM_SECTIONS hot_room.ld)
endif()
# -DQD_SIDEC=1: with side C (../../sidec.c), its notes made up as it plays (../../RULES.md)
option(QD_SIDEC "Side C, past the rocker's x4" OFF)
option(QD_OPEN "The players change one at a time between harbors (with QD_SIDEC)" OFF)
target_include_directories(app PRIVATE ${S} ${QD} ${QD}/../living_lfo/glag)

# the instrument, at -O2 (the rest stays -Os), with the options the cycle count uses
zephyr_library_named(quadrants)
zephyr_library_sources(${QD}/quadrants.c ${QD}/harbor.c ${QD}/char.c ${QD}/rocker.c ${QD}/panel.c ${QD}/drama.c
	${QD}/arps.c ${QD}/percs.c ${QD}/texs.c ${QD}/pads.c ${QD}/room.c ${QD}/drums.c ${QD}/kits.c ${QD}/airs.c ${QD}/offworld.c ${QD}/noir.c ${QD}/qd_glag.c)
zephyr_library_compile_options(-O2 -ffp-contract=off -fno-math-errno)
zephyr_library_compile_definitions(QD_DEVICE)
if(QD_HOT)
	zephyr_library_compile_definitions(QD_HOT)
endif()
set_source_files_properties(${QD}/qd_glag.c PROPERTIES COMPILE_OPTIONS -w)
if(QD_SIDEC)
	target_compile_definitions(app PRIVATE QD_SIDEC)        # (the tour's log says so)
	zephyr_library_sources(${QD}/sidec.c ${QD}/sidec_rules.c)
	zephyr_library_compile_definitions(QD_SIDEC SIDEC_BELOW)        # (SIDEC_BELOW: the rules have a thread of their own, in src/qd_dev.c)
	# -DQD_OPEN=1: and with the crossings (../../OPEN_WATER.md)
	if(QD_OPEN)
		target_compile_definitions(app PRIVATE QD_OPEN)
		zephyr_library_sources(${QD}/open.c)
		zephyr_library_compile_definitions(QD_OPEN)
	endif()
endif()
target_link_libraries(app PRIVATE quadrants)
