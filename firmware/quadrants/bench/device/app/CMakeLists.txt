cmake_minimum_required(VERSION 3.20.0)

# The sound bench's starred settings as an SP-1 firmware. The board, power, watchdog, standby, battery, controls, LEDs, USB and audio are the Living LFO's
# copy of Glag's firmware shell (firmware/living_lfo/device, from Worldwave/Wakes, MIT), and the start-up code and the fast memset are Quadrants'
# (firmware/quadrants/device/app): both used where they are, not copied. See ../../README.md.
set(USE_CCACHE 0 CACHE STRING "Never ccache" FORCE)

set(LAB ${CMAKE_CURRENT_SOURCE_DIR}/../..)
set(QDAPP ${LAB}/../device/app CACHE PATH "Quadrants' app")
set(LL ${LAB}/../../living_lfo CACHE PATH "The Living LFO's folder")
set(SHELL ${LL}/device)
list(APPEND BOARD_ROOT ${SHELL})
set(KCONFIG_ROOT ${SHELL}/app/Kconfig)
set(CONF_FILE ${SHELL}/app/prj.conf)
list(APPEND EXTRA_CONF_FILE ${CMAKE_CURRENT_SOURCE_DIR}/bench.conf)
set(DTC_OVERLAY_FILE ${SHELL}/app/app.overlay)
list(APPEND DTC_OVERLAY_FILE ${QDAPP}/hot.overlay)

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(bench-sp1)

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
	src/bench_dev.c
	${QDAPP}/src/qd_mem.c
	${QDAPP}/src/qd_hot.c
)
set_source_files_properties(${QDAPP}/src/qd_mem.c PROPERTIES COMPILE_OPTIONS "-O2;-fno-builtin;-fno-tree-loop-distribute-patterns")
zephyr_linker_sources(SECTIONS ${QDAPP}/hot.ld)
zephyr_linker_sources(RAM_SECTIONS ${QDAPP}/hot_room.ld)
execute_process(COMMAND git -C ${LAB} rev-parse --short=7 HEAD OUTPUT_VARIABLE BENCH_COMMIT OUTPUT_STRIP_TRAILING_WHITESPACE)
# (one channel for the one speaker, and stereo as soon as headphones are in)
target_compile_definitions(app PRIVATE BENCH_COMMIT="${BENCH_COMMIT}" SP1_SPK_MONO SP1_AUDIO_STACK=5120)
target_include_directories(app PRIVATE ${S} ${CMAKE_CURRENT_SOURCE_DIR}/src ${LL}/glag)

# the engine and its player, with the options the cycle count uses (../host/cost.sh). TB, WS: buffers of parts none of these settings has (the effects XOR
# tape, Walkaway echo and Wavesets). A setting with one of them needs its own size back (lab.c), and the RAM for it
zephyr_library_named(bench)
zephyr_library_sources(${LAB}/lab.c src/bp.c)
zephyr_library_compile_options(-O2 -ffast-math -fno-finite-math-only -ffp-contract=off -funroll-loops --param=max-unroll-times=4 -w)
zephyr_library_compile_definitions(LAB_LIBC LAB_HOT LAB_NOTAP TB=16 WS=16)
zephyr_library_include_directories(${LAB})
set_source_files_properties(${LAB}/lab.c PROPERTIES COMPILE_OPTIONS "-include;${CMAKE_CURRENT_SOURCE_DIR}/src/bp.h")
target_link_libraries(app PRIVATE bench)
