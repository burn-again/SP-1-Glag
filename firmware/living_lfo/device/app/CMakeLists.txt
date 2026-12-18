cmake_minimum_required(VERSION 3.20.0)

# Glag for the SP-1: Wakes' board, power, watchdog, standby, battery, controls, LEDs and audio
# bring-up (src/sp1_*, from Worldwave/Wakes, MIT), with the Glag engine and controls (../glag)
# as the audio source. See ../README.md.
#
# No ccache, as in Wakes (it once mixed object layouts across header overrides).
set(USE_CCACHE 0 CACHE STRING "Never ccache" FORCE)

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(living-lfo-sp1)

target_sources(app PRIVATE
	src/main.c
	src/sp1_led.c
	src/sp1_power.c
	src/sp1_batt.c
	src/sp1_standby.c
	src/sp1_console.c
	src/sp1_logbuf.c
	src/sp1_logring.c
	src/sp1_threads.c
	src/sp1_usbd.c
	src/sp1_controls.c
	src/sp1_display.c
	src/sp1_calib.c
	src/sp1_audio.c
	src/sp1_meter.c
	src/sp1_playrow.c
)
target_include_directories(app PRIVATE src)

if(CONFIG_SP1_GLAG)
	# The engine runs in the audio thread: its own library, so it gets -O2 while the rest
	# of the firmware stays -Os. -ffp-contract=off: on the Cortex-M4 a fused multiply-add
	# takes 3 cycles and a separate multiply and add 2 (measured in ../host/cpu).
	# The Living LFO: its engine, the lean synth, harbor 0001's glue and the vendored Glag
	# (../../glag), with src/ll_dev.c in place of Glag's controls. The device build's cuts:
	# Glag's demo pieces only, no Haze, reverse-reverb or XP buffers, its lean reverb and kit
	# always, at most 12 notes, the Living LFO's own synth playing through Glag's voices.
	set(LL ${CMAKE_CURRENT_SOURCE_DIR}/../..)
	set(GLAG ${LL}/glag)
	set(LL_DEFS GL_DEMO_PIECES GL_NO_HAZE_RAM GL_NO_REVERSE_RAM GL_NO_XP_RAM GL_LEAN_ALWAYS GL_FM_CAP=12 LL_LEAN LL_DEVICE)
	zephyr_library_named(glag)
	zephyr_library_sources(${GLAG}/glag_engine.c ${LL}/living_lfo.c ${LL}/web/ll_synth.c ${LL}/web/ll_glag.c)
	zephyr_library_include_directories(${GLAG} ${LL} ${LL}/web)
	zephyr_library_compile_options(-O2 -ffp-contract=off -fno-math-errno)
	zephyr_library_compile_definitions(${LL_DEFS})
	target_compile_definitions(app PRIVATE ${LL_DEFS})
	target_sources(app PRIVATE src/ll_dev.c)
	target_include_directories(app PRIVATE ${LL} ${LL}/web)
	if(CONFIG_SP1_GLAG_CITY_TEST)
		zephyr_library_compile_definitions(GL_CITY_TEST)
		target_compile_definitions(app PRIVATE GL_CITY_TEST)
	endif()
	if(CONFIG_SP1_GLAG_NOIR_TEST)
		# the noir album as the CPU test: the audition pieces, Haze on the echo's tape, no script, no
		# reverse (none of its pieces has it: its 32 KB of RAM left free)
		zephyr_library_compile_definitions(GL_PROF GL_DEMO_PIECES GL_NO_HAZE_RAM GL_NO_REVERSE_RAM GL_NOIR_TEST GL_TEST_HOOKS)
		target_compile_definitions(app PRIVATE GL_PROF GL_DEMO_PIECES GL_NO_HAZE_RAM GL_NO_REVERSE_RAM GL_NOIR_TEST GL_TEST_HOOKS)
	elseif(CONFIG_SP1_GLAG_CPU_TEST)
		# its parts timed and its output checked; the four heaviest pieces as 17-20; the
		# controls' test hooks for the scenario script (glag_test.h, run from main.c)
		zephyr_library_compile_definitions(GL_PROF GL_TEST_PIECES GL_TEST_HOOKS)
		target_compile_definitions(app PRIVATE GL_PROF GL_TEST_PIECES GL_TEST_HOOKS)   # (main and glag_ui agree)
	endif()
	if(DEFINED GLAG_DEFS)   # audition builds: -DGLAG_DEFS=PULSE_SOFT (engine options, glag_engine.c)
		zephyr_library_compile_definitions(${GLAG_DEFS})
	endif()
	target_link_libraries(app PRIVATE glag)
	target_include_directories(app PRIVATE ${GLAG})
endif()
