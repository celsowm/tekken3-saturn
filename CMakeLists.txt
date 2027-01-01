cmake_minimum_required(VERSION 3.24)
project(tekken3_saturn VERSION 0.1.0 LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

# Platform-free deterministic core. Only the frontend uses LibSaturn hardware;
# the core also consumes its standalone integer-math header.
add_library(tekken3_fight STATIC src/game/sha256.c src/game/fight.c src/game/input_history.c src/game/divmot.c src/game/move_index.c src/game/move_vm.c src/game/move_clock.c src/game/branch_rules.c src/game/attack_records.c src/game/psx_collision.c src/game/psx_motion.c src/game/psx_pose.c src/game/psx_ik.c src/game/psx_contact.c src/game/psx_root.c src/game/psx_trace.c src/game/psx_shadow_combat.c src/game/psx_hit_damage.c src/game/psx_reaction.c src/game/psx_hit_apply.c src/game/psx_hit_test_gate.c src/game/psx_move_events.c src/game/psx_combat_pipeline.c src/game/psx_state_transition.c src/game/psx_movevm_bridge.c)
target_include_directories(tekken3_fight PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/src/game>")
target_compile_options(tekken3_fight PRIVATE -Wall -Wextra -Wpedantic)
target_sources(tekken3_fight PRIVATE src/game/move_lifecycle.c)
target_sources(tekken3_fight PRIVATE src/game/psx_ground.c src/game/psx_body.c src/game/psx_exact_contact.c src/game/psx_hit_transaction.c)
target_sources(tekken3_fight PRIVATE src/game/psx_match.c src/game/psx_round.c src/game/psx_round_flow.c src/game/team_fill.c src/game/team_battle.c)
set_source_files_properties(src/game/team_battle.c PROPERTIES COMPILE_OPTIONS "-Os")
target_sources(tekken3_fight PRIVATE src/game/psx_replay.c)
target_sources(tekken3_fight PRIVATE src/game/psx_replay_sounds.c)
target_sources(tekken3_fight PRIVATE src/game/psx_spark.c)
target_sources(tekken3_fight PRIVATE src/game/psx_vertex_exchange.c src/game/psx_vertex_project.c src/game/psx_projected_mesh.c src/game/psx_fighter_ot.c src/game/psx_face_coverage.c src/game/psx_scene_ot.c src/game/psx_particle_projection.c src/game/psx_particle_assets.c src/game/psx_particle_snapshot.c src/game/psx_particle_prepare.c src/game/psx_particle_order.c src/game/psx_particle_tile.c src/game/psx_flipbook.c)
target_sources(tekken3_fight PRIVATE src/game/psx_effect_pool.c src/game/psx_effect_fire.c src/game/psx_match_effects.c)
target_sources(tekken3_fight PRIVATE src/game/psx_blend_math.c src/game/psx_blend.c src/game/psx_attachment.c)
target_sources(tekken3_fight PRIVATE src/game/psx_force_level.c src/game/psx_force_target.c src/game/psx_force_walls.c src/game/psx_force_floor.c src/game/psx_force_camera.c src/game/psx_force_handoff.c src/game/force_progress.c src/game/psx_head.c src/game/psx_blink.c src/game/psx_hands.c src/game/psx_fighter_sounds.c)
target_sources(tekken3_fight PRIVATE src/game/psx_ai.c src/game/psx_ai_game.c src/game/ball_rules.c src/game/ball_flow.c src/game/ball_progress.c src/game/ball_hud.c src/game/ball_game.c src/game/ball_backdrop.c src/game/ball_ai.c src/game/ball_pose.c src/game/ball_light.c)
# Tekken Ball runs once per tick on the Slave; the high Work RAM image has no slack (docs/TEKKEN_BALL_PLAN.md), so it is built for size.
set_source_files_properties(src/game/ball_rules.c src/game/ball_game.c src/game/ball_flow.c src/game/ball_hud.c src/game/ball_ai.c PROPERTIES COMPILE_OPTIONS "-Os")
target_sources(tekken3_fight PRIVATE src/game/psx_camera.c src/game/psx_match_camera.c src/game/select_grid.c src/game/run_rules.c src/game/run_records.c src/game/name_entry.c
    src/game/arcade_ladder.c src/game/unlocks.c src/game/game_options.c src/game/key_config.c)
target_sources(tekken3_fight PRIVATE src/game/stage_backdrop.c src/game/stage_floor_center.c src/game/stage_rules.c src/game/practice_data.c src/game/practice_dummy.c src/game/practice_menu.c src/game/pause_menu.c src/game/practice_keys.c src/game/practice_signal.c src/game/practice_guide.c src/game/practice_replay.c src/game/practice_commands.c)
target_sources(tekken3_fight PRIVATE src/game/tick_clock.c)
# Most fields one image may catch up; below 60/N images/s the game plays slower.
set(T3_CATCH_UP_FIELDS "6" CACHE STRING "Most fields of game time one image catches up")
target_compile_definitions(tekken3_fight PUBLIC T3_CATCH_UP_FIELDS=${T3_CATCH_UP_FIELDS})
target_sources(tekken3_fight PRIVATE src/game/psx_local_pose.c)
target_sources(tekken3_fight PRIVATE src/game/psx_hud_bar.c)
target_sources(tekken3_fight PRIVATE src/game/psx_hud_messages.c)
set_source_files_properties(src/game/psx_hud_messages.c PROPERTIES COMPILE_OPTIONS "-Os")
target_sources(tekken3_fight PRIVATE src/game/psx_tap_latch.c)
target_sources(tekken3_fight PRIVATE src/game/psx_reversal.c)
target_sources(tekken3_fight PRIVATE src/game/psx_match_reversal.c)
target_sources(tekken3_fight PRIVATE src/game/branch_input_filter.c)
target_sources(tekken3_fight PRIVATE src/game/psx_world_pose.c)
# W5: validate each part table's immutable topology once instead of per tick.
# Promoted 2026-11-06 after the bit-exact digest and two Mednafen A/Bs
# (primary +0.13 marked/+0.16 worst in 6/7 spans, pair 7,4 +0.11/+0.23).
option(T3_POSE_TOPOLOGY_FAST "Validate pose part topology once per part table (P5)" ON)
if(T3_POSE_TOPOLOGY_FAST)
    target_compile_definitions(tekken3_fight PRIVATE T3_POSE_TOPOLOGY_FAST=1)
endif()

# Tekken Force game library: same sources as tekken3_fight but with T3_PSX_FIGHTERS=3.
# This keeps the versus program at 2 fighters while Force uses 3.
add_library(tekken3_fight_force STATIC
    src/game/sha256.c src/game/fight.c src/game/input_history.c src/game/divmot.c src/game/move_index.c src/game/move_vm.c src/game/move_clock.c src/game/branch_rules.c src/game/attack_records.c src/game/psx_collision.c src/game/psx_motion.c src/game/psx_pose.c src/game/psx_ik.c src/game/psx_contact.c src/game/psx_root.c src/game/psx_trace.c src/game/psx_shadow_combat.c src/game/psx_hit_damage.c src/game/psx_reaction.c src/game/psx_hit_apply.c src/game/psx_hit_test_gate.c src/game/psx_move_events.c src/game/psx_combat_pipeline.c src/game/psx_state_transition.c src/game/psx_movevm_bridge.c
    src/game/move_lifecycle.c
    src/game/psx_ground.c src/game/psx_body.c src/game/psx_exact_contact.c src/game/psx_hit_transaction.c
    src/game/psx_match.c src/game/psx_round.c src/game/psx_round_flow.c
    src/game/psx_replay.c
    src/game/psx_replay_sounds.c
    src/game/psx_spark.c
    src/game/psx_vertex_exchange.c src/game/psx_vertex_project.c src/game/psx_projected_mesh.c src/game/psx_fighter_ot.c src/game/psx_face_coverage.c src/game/psx_scene_ot.c src/game/psx_particle_projection.c src/game/psx_particle_assets.c src/game/psx_particle_snapshot.c src/game/psx_particle_prepare.c src/game/psx_particle_order.c src/game/psx_particle_tile.c src/game/psx_flipbook.c
    src/game/psx_effect_pool.c src/game/psx_effect_fire.c src/game/psx_match_effects.c
    src/game/psx_blend_math.c src/game/psx_blend.c src/game/psx_attachment.c
    src/game/psx_force_level.c src/game/psx_force_target.c src/game/psx_force_walls.c src/game/psx_force_floor.c src/game/psx_force_camera.c src/game/psx_force_handoff.c src/game/force_progress.c src/game/psx_head.c src/game/psx_blink.c src/game/psx_hands.c src/game/psx_fighter_sounds.c
    src/game/psx_ai.c src/game/psx_ai_game.c src/game/ball_rules.c src/game/ball_flow.c src/game/ball_progress.c src/game/ball_hud.c src/game/ball_game.c src/game/ball_backdrop.c src/game/ball_ai.c src/game/ball_pose.c src/game/ball_light.c
    src/game/psx_camera.c src/game/psx_match_camera.c src/game/select_grid.c src/game/run_rules.c
        src/game/arcade_ladder.c src/game/unlocks.c src/game/game_options.c src/game/key_config.c
    src/game/stage_backdrop.c src/game/stage_floor_center.c src/game/stage_rules.c src/game/practice_data.c src/game/practice_dummy.c src/game/practice_menu.c src/game/pause_menu.c src/game/practice_keys.c src/game/practice_signal.c src/game/practice_guide.c src/game/practice_replay.c src/game/practice_commands.c
    src/game/tick_clock.c
    src/game/psx_local_pose.c
    src/game/psx_hud_bar.c
    src/game/psx_hud_messages.c
    src/game/psx_tap_latch.c
    src/game/psx_reversal.c
    src/game/psx_match_reversal.c
    src/game/branch_input_filter.c
    src/game/psx_world_pose.c)
target_include_directories(tekken3_fight_force PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/src/game>")
target_compile_options(tekken3_fight_force PRIVATE -Wall -Wextra -Wpedantic)
target_compile_definitions(tekken3_fight_force PUBLIC T3_CATCH_UP_FIELDS=${T3_CATCH_UP_FIELDS} T3_PSX_FIGHTERS=3 T3_FORCE_PROGRAM=1)
if(T3_POSE_TOPOLOGY_FAST)
    target_compile_definitions(tekken3_fight_force PRIVATE T3_POSE_TOPOLOGY_FAST=1)
endif()

# PRIVATE original fight camera tables (scripts/build_local_camera_assets.py):
# the USA executable's tables from the private import and the fighter's raw
# DIVMOT bank (BNS record; its camera sections). Never in public builds.
set(T3_LOCAL_CAMERA_BANK "" CACHE FILEPATH "Private raw DIVMOT bank (BNS record) for the original fight camera")
set(T3_LOCAL_CAMERA_EXE "${CMAKE_SOURCE_DIR}/assets/imported/tekken3-usa/SLUS_004.02"
    CACHE FILEPATH "Private USA executable containing the original fight camera tables")
set(T3_LOCAL_SECOND_CAMERA_BANK "" CACHE FILEPATH "Private raw P2 DIVMOT bank for its fight camera")
set(T3_SECOND_CHARACTER_ID "1" CACHE STRING "Original character id of the second bank (1: Law, 6: Hwoarang)")
option(T3_FIGHTER_PACKS "Play the whole roster: load the two fighters chosen on the select screen from Fnn.BIN packs" OFF)
set(T3_BOOT_FIGHTERS "" CACHE STRING "Test builds: the pair of character ids (P1;P2) to start with, skipping the menus")
set(T3_PSX_FIGHTERS_COUNT "2" CACHE STRING "Fighter records in the owned match: 2, or 3 for Tekken Force (the player and two enemies)")
if(NOT T3_PSX_FIGHTERS_COUNT STREQUAL "2")
    add_compile_definitions(T3_PSX_FIGHTERS=${T3_PSX_FIGHTERS_COUNT})
endif()
option(T3_COMPACT_CAMERA_STREAMS "Keep original compact camera stream words" OFF)
option(T3_COLD_CAMERA_STREAMS "Load compact camera stream words from CAMERA.BIN to Low WRAM" OFF)
set(T3_LOCAL_CAMERA_SPLINE "${CMAKE_SOURCE_DIR}/assets/imported/tekken3-usa/pose-tables/psx_spline.bin"
    CACHE FILEPATH "Private 0x660-byte PS1 spline window for the camera streams")
function(t3_add_private_camera target)
    if(NOT EXISTS "${T3_LOCAL_CAMERA_BANK}" OR NOT EXISTS "${T3_LOCAL_CAMERA_SPLINE}" OR NOT EXISTS "${T3_LOCAL_CAMERA_EXE}")
        message(FATAL_ERROR "The original fight camera requires T3_LOCAL_CAMERA_BANK, T3_LOCAL_CAMERA_SPLINE and T3_LOCAL_CAMERA_EXE")
    endif()
    set(_t3_second_camera_args "")
    set(_t3_camera_format_args "")
    set(_t3_camera_outputs "")
    if(T3_FIGHTER_PACKS)
        # Each pack carries its own choices and streams.
        if(NOT T3_COMPACT_CAMERA_STREAMS OR T3_COLD_CAMERA_STREAMS OR T3_LOCAL_SECOND_CAMERA_BANK)
            message(FATAL_ERROR "T3_FIGHTER_PACKS requires compact streams, no CAMERA.BIN and no second camera bank")
        endif()
        list(APPEND _t3_camera_format_args --tables-only)
    endif()
    if(T3_COLD_CAMERA_STREAMS)
        if(NOT T3_COMPACT_CAMERA_STREAMS OR NOT T3_COLD_LOW_WRAM)
            message(FATAL_ERROR "T3_COLD_CAMERA_STREAMS requires compact streams and cold Low WRAM")
        endif()
        list(APPEND _t3_camera_format_args --cold-streams)
        list(APPEND _t3_camera_outputs "${CMAKE_BINARY_DIR}/generated/private_camera/CAMERA.BIN")
        set(_t3_camera_disc_file "${CMAKE_BINARY_DIR}/generated/private_camera/CAMERA.BIN" PARENT_SCOPE)
    endif()
    if(T3_COMPACT_CAMERA_STREAMS)
        list(APPEND _t3_camera_format_args --compact-streams)
    endif()
    if(T3_LOCAL_SECOND_CAMERA_BANK)
        if(NOT EXISTS "${T3_LOCAL_SECOND_CAMERA_BANK}")
            message(FATAL_ERROR "T3_LOCAL_SECOND_CAMERA_BANK does not exist")
        endif()
        list(APPEND _t3_second_camera_args --second-bank "${T3_LOCAL_SECOND_CAMERA_BANK}")
    endif()
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    set(_gen "${CMAKE_BINARY_DIR}/generated/private_camera")
    add_custom_command(OUTPUT "${_gen}/t3_local_camera.c" "${_gen}/t3_local_camera.h"
            ${_t3_camera_outputs}
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/build_local_camera_assets.py"
            --bank "${T3_LOCAL_CAMERA_BANK}" --spline-tables "${T3_LOCAL_CAMERA_SPLINE}" --exe "${T3_LOCAL_CAMERA_EXE}"
            --output "${_gen}" ${_t3_second_camera_args} ${_t3_camera_format_args}
        DEPENDS "${CMAKE_SOURCE_DIR}/scripts/build_local_camera_assets.py"
            "${CMAKE_SOURCE_DIR}/scripts/psx_camera_tables.py"
            "${CMAKE_SOURCE_DIR}/scripts/divmot_to_logic.py"
            "${T3_LOCAL_CAMERA_BANK}" "${T3_LOCAL_CAMERA_SPLINE}" "${T3_LOCAL_CAMERA_EXE}"
            ${T3_LOCAL_SECOND_CAMERA_BANK}
        VERBATIM COMMENT "Embed PRIVATE original fight camera tables (never distribute)")
    target_sources(${target} PRIVATE "${_gen}/t3_local_camera.c")
    target_include_directories(${target} PRIVATE "${_gen}")
endfunction()

if(CMAKE_SYSTEM_NAME STREQUAL "Generic")
    # The pose kernels in SH-2 assembly (docs/PERF_PLAN_2026-12-11.md, step 3); the C in
    # psx_pose.c stays the definition. The verify build runs both on every call and counts
    # differences in t3_sh2_kernel_verify, and fuzzes them once at boot (kernel_verify.c).
    enable_language(ASM)
    target_sources(tekken3_fight PRIVATE src/game/psx_pose_sh2.s)
    target_sources(tekken3_fight_force PRIVATE src/game/psx_pose_sh2.s)
    option(T3_SH2_KERNEL_VERIFY "Diagnostic: run the C beside each SH-2 pose kernel and count differences" OFF)
    if(T3_SH2_KERNEL_VERIFY)
        target_compile_definitions(tekken3_fight PUBLIC T3_SH2_KERNEL_VERIFY=1)
        target_compile_definitions(tekken3_fight_force PUBLIC T3_SH2_KERNEL_VERIFY=1)
        set(T3_KERNEL_VERIFY_SOURCES src/saturn/kernel_verify.c)
    endif()
    # These new blend routines otherwise exceed High WRAM's stack boundary.
    # Restrict size optimization to this small component; retain the measured
    # O3 pose/skinning/owned-match path. Runtime cadence is checked separately.
    set_source_files_properties(src/game/psx_blend.c src/game/psx_blend_math.c src/game/psx_attachment.c
        PROPERTIES COMPILE_OPTIONS "-Os")
    # Load-time and menu-only code: size wins. The libsaturn scene3d speed-ups of
    # 2026-11-26 grew the code by 5.6 KB (indexed.cpp near-clip and tiled-grid
    # paths, faces.cpp); this frees High WRAM for them without touching the fight path.
    set_source_files_properties(src/saturn/fighter_pack.c src/saturn/disc.c src/saturn/cold_data.c
        src/saturn/stage_cdda.c src/saturn/roster_names.c src/saturn/practice_hud.c
        src/saturn/practice_font.c src/saturn/practice_icons.c src/saturn/sfx.c
        src/saturn/original_hud.c src/saturn/stage_vdp2.c src/saturn/vs_screen.c src/saturn/flipbook_burst.c src/saturn/combat_events.c
        src/saturn/fighter_hands.c src/game/psx_hands.c src/game/key_config.c
        PROPERTIES COMPILE_OPTIONS "-Os")
    # The CPU AI's bus glue: its hot reads are memoized, so size wins.
    # The AI itself costs about 280 of a tick's 2,000 FRC/128 in Mednafen; -Os
    # frees 17 KB of High WRAM against -O3.
    set_source_files_properties(src/game/psx_ai_game.c src/game/psx_ai.c
        PROPERTIES COMPILE_OPTIONS "-Os")
    # A freestanding GCC 13 SH-2 toolchain has no hosted system stdint.h.
    # Without -ffreestanding, GCC's own stdint.h attempts include_next.
    # The linker already collects unused sections. Keep optional original-flow
    # entry points independently collectible while the frontend uses mode 1.
    target_compile_options(tekken3_fight PRIVATE -m2 -mb -ffreestanding -ffunction-sections -fdata-sections)
    find_package(LibSaturn 0.2 CONFIG REQUIRED)
    target_include_directories(tekken3_fight PRIVATE
        "$<TARGET_PROPERTY:LibSaturn::Saturn,INTERFACE_INCLUDE_DIRECTORIES>")

    # The Force executable needs optimized simulation even in a build with no
    # CMAKE_BUILD_TYPE: otherwise the unoptimized library wastes High WRAM
    # and leaves too little headroom for initialization and rendering stacks.
    target_compile_options(tekken3_fight_force PRIVATE -O2 -fomit-frame-pointer -m2 -mb -ffreestanding -ffunction-sections -fdata-sections)
    target_include_directories(tekken3_fight_force PRIVATE
        "$<TARGET_PROPERTY:LibSaturn::Saturn,INTERFACE_INCLUDE_DIRECTORIES>")
    set_source_files_properties(src/game/psx_blend.c src/game/psx_blend_math.c src/game/psx_attachment.c
        PROPERTIES COMPILE_OPTIONS "-Os")
    set_source_files_properties(src/game/psx_ai_game.c src/game/psx_ai.c
        PROPERTIES COMPILE_OPTIONS "-Os")

    # LibSaturn is an installed runtime dependency. Its uninstalled source
    # tree supplies the offline original-humanoid/SKA1 generator only.
    set(LIBSATURN_SOURCE_DIR "" CACHE PATH "LibSaturn checkout for host asset tooling")
    if(NOT EXISTS "${LIBSATURN_SOURCE_DIR}/tools/generate_character_examples.py")
        message(FATAL_ERROR "Set -DLIBSATURN_SOURCE_DIR=/path/to/libsaturn "
            "for the original skeletal asset compiler.")
    endif()
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    set(_t3_gen "${CMAKE_BINARY_DIR}/generated/characters")
    file(GLOB _t3_pipeline CONFIGURE_DEPENDS
        "${LIBSATURN_SOURCE_DIR}/tools/model_pipeline/*.py")
    if(T3_FIGHTER_PACKS)
        if(NOT T3_LOCAL_SFX OR NOT T3_COLD_LOW_WRAM OR NOT T3_ORIGINAL_HUD)
            message(FATAL_ERROR "T3_FIGHTER_PACKS requires T3_LOCAL_SFX, T3_COLD_LOW_WRAM and T3_ORIGINAL_HUD")
        endif()
        set(_t3_pack_gen "${CMAKE_BINARY_DIR}/generated/fighters")
        set(_t3_pack_files "")
        foreach(_t3_pack_id RANGE 0 20)
            if(_t3_pack_id LESS 10)
                set(_t3_pack_id "0${_t3_pack_id}")
            endif()
            list(APPEND _t3_pack_files "${_t3_pack_gen}/F${_t3_pack_id}.BIN")
        endforeach()
        # 0 keeps the 8x8 INDEX8 face patches; N bakes native-density LUT4 patches of at most N
        # texels a side with each face's original 16-colour table (docs/FIGHTER_FIDELITY.md).
        set(T3_FIGHTER_TEXTURE_CAP "32" CACHE STRING "Fighter face textures: 0 = 8x8 patches, N = native LUT4 up to N")
        # Rewritten only when the value changes, so a new cap rebuilds the packs.
        # Hand and jaw vertex variants from the original hand channels (docs/FIGHTER_FIDELITY.md).
        # Off: the A/B costs 0.09 img/s. The packs store the variants and the channels compile only with it.
        option(T3_FIGHTER_HAND_VARIANTS "Show the original hand and jaw poses" OFF)
        set(_t3_pack_hands "")
        # Only Gon's and Kuma's heads (rows 19 and 20: the mouth and the eyelids), simulated for those
        # two characters alone and with the Master's skin share off only while one is actor 1.
        option(T3_FIGHTER_JAW_VARIANTS "Show the original jaw and eyelid poses of Gon, Kuma and Panda" ON)
        if(T3_FIGHTER_JAW_VARIANTS AND NOT T3_FIGHTER_HAND_VARIANTS)
            set(_t3_pack_hands "--hand-variants --hand-rows 2,19,20,22")
        elseif(T3_FIGHTER_HAND_VARIANTS)
            set(_t3_pack_hands "--hand-variants")
        endif()
        # The original's per-normal light as VDP1 Gouraud (docs/FIGHTER_FIDELITY.md): on, with
        # the native LUT4 textures it needs, for about 0.8 img/s. The packs carry the light
        # data only with it: it stays in High Work RAM for the match.
        option(T3_FIGHTER_LIGHTING "Light fighter faces from the PS1 part rotations" ON)
        # The costume attachments' spring dynamics (Gon's tail, hair, belts; src/game/psx_attachment.c):
        # about 2.2 KB of High Work RAM the fight program does not have to spare (docs/FIGHTER_FIDELITY.md).
        option(T3_ATTACHMENT_DYNAMICS "Costume attachments swing as the original's (needs High WRAM)" OFF)
        if(T3_ATTACHMENT_DYNAMICS)
            string(APPEND _t3_pack_hands " --attachment-dynamics")
        endif()
        if(NOT T3_FIGHTER_LIGHTING)
            string(APPEND _t3_pack_hands " --no-lighting")
        endif()
        if(NOT T3_FIGHTER_LIGHTING OR T3_ATTACHMENT_DYNAMICS OR T3_FIGHTER_JAW_VARIANTS)
            string(STRIP "${_t3_pack_hands}" _t3_pack_hands)
            separate_arguments(_t3_pack_hands)
        endif()
        file(CONFIGURE OUTPUT "${_t3_pack_gen}/texture_cap.txt" CONTENT "${T3_FIGHTER_TEXTURE_CAP} ${_t3_pack_hands}\n")
        add_custom_command(OUTPUT ${_t3_pack_files} "${_t3_pack_gen}/t3_roster.h"
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/build_fighter_packs.py"
                --raw "${T3_LOCAL_SFX}/raw" --exe "${T3_LOCAL_SFX}/SLUS_004.02"
                --libsaturn-source "${LIBSATURN_SOURCE_DIR}" --out "${_t3_pack_gen}"
                --texture-cap "${T3_FIGHTER_TEXTURE_CAP}" ${_t3_pack_hands}
            DEPENDS "${CMAKE_SOURCE_DIR}/scripts/build_fighter_packs.py"
                "${_t3_pack_gen}/texture_cap.txt"
                "${CMAKE_SOURCE_DIR}/scripts/fighter_roster.py"
                "${CMAKE_SOURCE_DIR}/scripts/build_local_camera_assets.py"
                "${CMAKE_SOURCE_DIR}/scripts/build_local_kmd_assets.py"
                "${CMAKE_SOURCE_DIR}/scripts/kmd_to_ska.py"
                "${CMAKE_SOURCE_DIR}/scripts/divmot_to_logic.py"
                "${CMAKE_SOURCE_DIR}/scripts/extract_psx_char_flipbook.py"
                "${CMAKE_SOURCE_DIR}/scripts/extract_psx_hud.py"
                "${CMAKE_SOURCE_DIR}/scripts/extract_psx_sfx.py"
                "${CMAKE_SOURCE_DIR}/scripts/psx_character_textures.py"
                ${_t3_pipeline}
            VERBATIM COMMENT "Build the PRIVATE fighter packs (never distribute)")
    endif()
    # Explicit opt-in, private author-owned local data only. Neither normal
    # builds nor CI extract a game image or include Namco model bytes.
    set(T3_LOCAL_KMD "" CACHE FILEPATH
        "Optional absolute path to a locally extracted Tekken 3 KMD (private bind-pose preview)")
    set(T3_LOCAL_CHARACTER_ARC "" CACHE FILEPATH "Private matching original character texture ARC")
    set(T3_LOCAL_ACTOR0_KMD "" CACHE FILEPATH "Private P1 skeleton override; render mesh still uses T3_LOCAL_KMD")
    set(T3_LOCAL_ACTOR1_KMD "" CACHE FILEPATH "Private P2 skeleton override; render mesh still uses T3_LOCAL_KMD")
    set(T3_LOCAL_ACTOR1_MESH_KMD "" CACHE FILEPATH "Private P2 render mesh of a second character")
    set(T3_LOCAL_ACTOR1_ARC "" CACHE FILEPATH "Private texture ARC matching T3_LOCAL_ACTOR1_MESH_KMD")
    if((T3_LOCAL_ACTOR0_KMD OR T3_LOCAL_ACTOR1_KMD OR T3_LOCAL_ACTOR1_MESH_KMD) AND NOT T3_LOCAL_KMD)
        message(FATAL_ERROR "T3_LOCAL_ACTOR0_KMD, T3_LOCAL_ACTOR1_KMD and T3_LOCAL_ACTOR1_MESH_KMD require T3_LOCAL_KMD")
    endif()
    if(T3_LOCAL_ACTOR1_ARC AND NOT T3_LOCAL_ACTOR1_MESH_KMD)
        message(FATAL_ERROR "T3_LOCAL_ACTOR1_ARC requires T3_LOCAL_ACTOR1_MESH_KMD")
    endif()
    if(T3_LOCAL_CHARACTER_ARC AND NOT T3_LOCAL_KMD)
        message(FATAL_ERROR "T3_LOCAL_CHARACTER_ARC requires T3_LOCAL_KMD")
    endif()
    if(T3_FIGHTER_PACKS)
        add_custom_command(
            OUTPUT "${_t3_gen}/t3_generated_character.c"
                "${_t3_gen}/t3_generated_character.h"
                "${_t3_gen}/manifest.json"
            COMMAND "${Python3_EXECUTABLE}"
                "${CMAKE_SOURCE_DIR}/scripts/build_local_kmd_assets.py"
                --fighter-packs --libsaturn-source "${LIBSATURN_SOURCE_DIR}" --output "${_t3_gen}"
            DEPENDS "${CMAKE_SOURCE_DIR}/scripts/build_local_kmd_assets.py"
                ${_t3_pipeline}
            VERBATIM COMMENT "Generate the roster's character limits")
    elseif(T3_LOCAL_KMD)
        get_filename_component(T3_LOCAL_KMD "${T3_LOCAL_KMD}" ABSOLUTE)
        if(NOT EXISTS "${T3_LOCAL_KMD}")
            message(FATAL_ERROR "T3_LOCAL_KMD file not found: ${T3_LOCAL_KMD}")
        endif()
        set(_t3_texture_args "")
        if(T3_LOCAL_ACTOR0_KMD)
            get_filename_component(T3_LOCAL_ACTOR0_KMD "${T3_LOCAL_ACTOR0_KMD}" ABSOLUTE)
            if(NOT EXISTS "${T3_LOCAL_ACTOR0_KMD}")
                message(FATAL_ERROR "Private P1 KMD not found")
            endif()
            list(APPEND _t3_texture_args --actor0-kmd "${T3_LOCAL_ACTOR0_KMD}")
        endif()
        if(T3_LOCAL_ACTOR1_KMD)
            get_filename_component(T3_LOCAL_ACTOR1_KMD "${T3_LOCAL_ACTOR1_KMD}" ABSOLUTE)
            if(NOT EXISTS "${T3_LOCAL_ACTOR1_KMD}")
                message(FATAL_ERROR "Private P2 KMD not found")
            endif()
            list(APPEND _t3_texture_args --actor1-kmd "${T3_LOCAL_ACTOR1_KMD}")
        endif()
        foreach(_t3_input T3_LOCAL_ACTOR1_MESH_KMD T3_LOCAL_ACTOR1_ARC)
            if(${_t3_input})
                get_filename_component(${_t3_input} "${${_t3_input}}" ABSOLUTE)
                if(NOT EXISTS "${${_t3_input}}")
                    message(FATAL_ERROR "${_t3_input} not found")
                endif()
            endif()
        endforeach()
        if(T3_LOCAL_ACTOR1_MESH_KMD)
            list(APPEND _t3_texture_args --actor1-mesh-kmd "${T3_LOCAL_ACTOR1_MESH_KMD}")
        endif()
        if(T3_LOCAL_ACTOR1_ARC)
            list(APPEND _t3_texture_args --actor1-textures-arc "${T3_LOCAL_ACTOR1_ARC}")
        endif()
        if(T3_LOCAL_CHARACTER_ARC)
            get_filename_component(T3_LOCAL_CHARACTER_ARC "${T3_LOCAL_CHARACTER_ARC}" ABSOLUTE)
            if(NOT EXISTS "${T3_LOCAL_CHARACTER_ARC}")
                message(FATAL_ERROR "Private character texture ARC not found")
            endif()
            list(APPEND _t3_texture_args --textures-arc "${T3_LOCAL_CHARACTER_ARC}")
        endif()
        add_custom_command(
            OUTPUT "${_t3_gen}/t3_generated_character.c"
                "${_t3_gen}/t3_generated_character.h"
                "${_t3_gen}/manifest.json"
            COMMAND "${Python3_EXECUTABLE}"
                "${CMAKE_SOURCE_DIR}/scripts/build_local_kmd_assets.py"
                --kmd "${T3_LOCAL_KMD}"
                ${_t3_texture_args}
                --libsaturn-source "${LIBSATURN_SOURCE_DIR}"
                --output "${_t3_gen}"
            DEPENDS "${T3_LOCAL_KMD}"
                ${T3_LOCAL_ACTOR0_KMD}
                ${T3_LOCAL_ACTOR1_KMD}
                ${T3_LOCAL_ACTOR1_MESH_KMD}
                ${T3_LOCAL_ACTOR1_ARC}
                ${T3_LOCAL_CHARACTER_ARC}
                "${CMAKE_SOURCE_DIR}/scripts/build_local_kmd_assets.py"
                "${CMAKE_SOURCE_DIR}/scripts/kmd_to_ska.py"
                "${CMAKE_SOURCE_DIR}/scripts/compiled_render_plan.py"
                "${CMAKE_SOURCE_DIR}/scripts/psx_character_textures.py"
                ${_t3_pipeline}
            VERBATIM COMMENT "Compile local Tekken 3 KMD into PRIVATE LibSaturn bind-pose archive"
        )
    else()
        add_custom_command(
            OUTPUT "${_t3_gen}/t3_generated_character.c"
                "${_t3_gen}/t3_generated_character.h"
                "${_t3_gen}/manifest.json"
            COMMAND "${Python3_EXECUTABLE}"
                "${CMAKE_SOURCE_DIR}/scripts/build_fighter_assets.py"
                --libsaturn-source "${LIBSATURN_SOURCE_DIR}" --output "${_t3_gen}"
            DEPENDS "${CMAKE_SOURCE_DIR}/scripts/build_fighter_assets.py"
                "${LIBSATURN_SOURCE_DIR}/tools/generate_character_examples.py"
                ${_t3_pipeline}
            VERBATIM COMMENT "Generate original low-poly 24-joint SKA1 fighter"
        )
    endif()
    add_executable(tekken3_saturn src/saturn/main.c ${T3_KERNEL_VERIFY_SOURCES}
        src/saturn/characters.c src/saturn/move_probe.c src/saturn/psx_skin_bridge.c src/saturn/perf.c src/saturn/sim_profile.c
        src/saturn/disc.c src/saturn/cold_data.c src/saturn/combat_events.c
        "${_t3_gen}/t3_generated_character.c")
    if(T3_FIGHTER_PACKS AND EXISTS "${T3_LOCAL_CAMERA_EXE}")
        set(_t3_team_recovery "${_t3_gen}/t3_team_recovery.h")
        set(_t3_team_layout "${CMAKE_SOURCE_DIR}/third_party/Tekken3Remake/tools/remake_import/layouts/usa.json")
        add_custom_command(OUTPUT "${_t3_team_recovery}"
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/extract_team_recovery.py"
                "${T3_LOCAL_CAMERA_EXE}" "${_t3_team_layout}" "${_t3_team_recovery}"
            DEPENDS "${T3_LOCAL_CAMERA_EXE}" "${_t3_team_layout}"
                "${CMAKE_SOURCE_DIR}/scripts/extract_team_recovery.py"
                "${CMAKE_SOURCE_DIR}/scripts/extract_psx_ai_tables.py" VERBATIM)
        target_sources(tekken3_saturn PRIVATE "${_t3_team_recovery}")
        target_compile_definitions(tekken3_saturn PRIVATE T3_TEAM_RECOVERY=1)
    endif()
    option(T3_COMPILED_RENDERER "Experimental original-asset rendering path (reference remains default)" OFF)
    option(T3_NATIVE_COMMANDS "Experimental native command preparation (requires experimental SDK)" OFF)
    if(T3_NATIVE_COMMANDS)
        if(NOT T3_COMPILED_RENDERER)
            message(FATAL_ERROR "T3_NATIVE_COMMANDS requires T3_COMPILED_RENDERER")
        endif()
        target_compile_definitions(tekken3_saturn PRIVATE T3_NATIVE_COMMANDS=1)
    endif()
    if(T3_COMPILED_RENDERER)
        if(NOT T3_LOCAL_KMD)
            message(FATAL_ERROR "T3_COMPILED_RENDERER requires a private original KMD")
        endif()
        target_sources(tekken3_saturn PRIVATE src/saturn/compiled_renderer.c)
        target_compile_definitions(tekken3_saturn PRIVATE T3_COMPILED_RENDERER=1)
    endif()
    option(T3_VERIFY_COMPILED_RENDERER "Compare compiled world vertices with reference skinning every frame" OFF)
    if(T3_VERIFY_COMPILED_RENDERER)
        if(NOT T3_COMPILED_RENDERER)
            message(FATAL_ERROR "T3_VERIFY_COMPILED_RENDERER requires T3_COMPILED_RENDERER")
        endif()
        target_compile_definitions(tekken3_saturn PRIVATE T3_VERIFY_COMPILED_RENDERER=1)
    endif()
    option(T3_PARALLEL_GEOMETRY "Prepare the second actor using the existing Slave executor" OFF)
    option(T3_PARALLEL_SKINNING "Parallelize actor skinning before geometry prep" ${T3_PARALLEL_GEOMETRY})
    option(T3_DIRECT_FACE_SPANS "Prepare worker faces directly in the scene queue" ${T3_PARALLEL_GEOMETRY})
    if(T3_DIRECT_FACE_SPANS)
        target_compile_definitions(tekken3_saturn PRIVATE T3_DIRECT_FACE_SPANS=1)
    endif()
    option(T3_PROJECTED_FACE_QUEUE "Keep compact projected scene records in High WRAM" ON)
    # One switch for the original-particle path (docs/PARTICLE_INTEGRATION_PLAN.md):
    # it forces the options the path needs and the memory settings that make it
    # link on stock RAM. It still requires the original HUD, camera, VDP2 floor and
    # owned match; the individual option checks report anything missing.
    # ON by default exactly when the configuration already has everything the path
    # needs (the private HUD, stage and fighter data and the original renderer
    # options); public builds without private assets keep it OFF. Pass
    # -DT3_PARTICLES=OFF to keep the plain SDK fighters and the unshifted stage.
    if(T3_ORIGINAL_HUD AND T3_ORIGINAL_HUD_BARS AND T3_LOCAL_HUD_EXE AND T3_LOCAL_STAGES AND
       T3_VDP2_FLOOR AND T3_PSX_CAMERA AND T3_ENABLE_PSX_OWNED_MATCH AND T3_ENABLE_PSX_COMBAT AND
       T3_SKIN_TO_SCREEN AND T3_MASTER_WORKER_FACES AND T3_FUSED_ACTOR_PREPARATION AND
       T3_SLAVE_SIMULATION AND T3_FRAME_ON_SUBMIT AND T3_PROJECTED_FACE_QUEUE)
        set(_t3_particles_default ON)
    else()
        set(_t3_particles_default OFF)
    endif()
    option(T3_PARTICLES "Draw the original hit particles (see PARTICLE_INTEGRATION_PLAN.md)" ${_t3_particles_default})
    if(T3_PARTICLES)
        foreach(_t3_option T3_PARTICLE_FIGHTER_OT T3_PARTICLE_IMAGE_SNAPSHOT
                T3_PARTICLE_PREPARE T3_PARTICLE_TEXTURE_PROBE T3_PARTICLE_SWAP_PROBE
                T3_PARTICLE_POSITION_PROBE T3_PARTICLE_MULTI_PROBE T3_STAGE_ADD_PROBE
                T3_ORIGINAL_FIGHTER_PROJECTION T3_ORIGINAL_FIGHTER_OT T3_MIXED_OT_DIAGNOSTIC
                T3_PARTICLE_ORDERED_MASK_PROBE T3_PARTICLE_GENERAL_MASK_PROBE
                T3_STAGE_ORIGINAL_VERTICAL_PROBE)
            set(${_t3_option} ON CACHE BOOL "Forced by T3_PARTICLES" FORCE)
        endforeach()
        # Gating is the default; -DT3_PARTICLE_GATED_PROJECTION=OFF keeps the original
        # projection in every image (the slow reference for comparisons).
        set(T3_PARTICLE_GATED_PROJECTION ON CACHE BOOL "Default from T3_PARTICLES")
        # The default since RC2 (the speed plan for special moves; the SAROO test read it fluid): the fighters keep the SDK
        # path and the particles are composed without the original projection or
        # the mixed OT. This costs the particles' ordering against the fighters;
        # the fighters keep their Gouraud lighting (T3_FIGHTER_LIGHTING).
        option(T3_PARTICLE_PLAIN_COMPOSE "Particles without fighter projection or mixed OT (lighting stays): the default since RC2, fluid special moves on the SAROO" ON)
        if(T3_PARTICLE_PLAIN_COMPOSE)
            foreach(_t3_option T3_ORIGINAL_FIGHTER_PROJECTION T3_ORIGINAL_FIGHTER_OT T3_MIXED_OT_DIAGNOSTIC
                    T3_PARTICLE_ORDERED_MASK_PROBE T3_PARTICLE_GENERAL_MASK_PROBE T3_MIXED_OT_LIVE_ENTRIES
                    T3_MIXED_OT_OUTCODES T3_PARTICLE_GATED_PROJECTION T3_PARTICLE_FIGHTER_OT
                    T3_STAGE_ORIGINAL_VERTICAL_PROBE)
                set(${_t3_option} OFF CACHE BOOL "Off with T3_PARTICLE_PLAIN_COMPOSE" FORCE)
            endforeach()
        endif()
        # Stock-RAM defaults for the particle path. An explicit -D from the
        # memory-layout experiment (POST_VRAM_FRAME_RATE_PLAN.md, P0) must
        # survive; only an untouched cache entry takes the default. Existing
        # build directories keep their configured values either way.
        if(NOT DEFINED T3_HIGH_GEOMETRY_SCRATCH)
            set(T3_HIGH_GEOMETRY_SCRATCH OFF CACHE BOOL "Default from T3_PARTICLES")
        endif()
        if(NOT DEFINED T3_COLD_FACES)
            set(T3_COLD_FACES "320" CACHE STRING "Default from T3_PARTICLES")
        endif()
        set(T3_PARTICLE_CELLS "52" CACHE STRING "Default from T3_PARTICLES")
        # The hit burst and the attacker's flipbook; -DT3_FLIPBOOK_BURST=OFF keeps the sparks only.
        set(T3_FLIPBOOK_BURST ON CACHE BOOL "Default from T3_PARTICLES")
        if(NOT DEFINED T3_LOCAL_POSE_CACHE_ENTRIES)
            if(T3_FIGHTER_PACKS)
                set(T3_LOCAL_POSE_CACHE_ENTRIES "4" CACHE STRING "Default from T3_PARTICLES")
            else()
                set(T3_LOCAL_POSE_CACHE_ENTRIES "8" CACHE STRING "Default from T3_PARTICLES")
            endif()
        endif()
    endif()
    set(T3_COLD_FACES "640" CACHE STRING "Capacity of Low WRAM cold scene face records")
    if(T3_COLD_FACES LESS 320 OR T3_COLD_FACES GREATER 1562)
        message(FATAL_ERROR "T3_COLD_FACES must be between 320 and 1562")
    endif()
    target_compile_definitions(tekken3_saturn PRIVATE T3_COLD_FACES=${T3_COLD_FACES})
    if(T3_NATIVE_COMMANDS AND NOT T3_PROJECTED_FACE_QUEUE)
        message(FATAL_ERROR "T3_NATIVE_COMMANDS requires T3_PROJECTED_FACE_QUEUE")
    endif()
    if(T3_DIRECT_FACE_SPANS AND (NOT T3_PROJECTED_FACE_QUEUE OR NOT T3_PARALLEL_GEOMETRY))
        message(FATAL_ERROR "T3_DIRECT_FACE_SPANS requires projected queue and parallel geometry")
    endif()
    if(T3_PROJECTED_FACE_QUEUE)
        target_compile_definitions(tekken3_saturn PRIVATE T3_PROJECTED_FACE_QUEUE=1)
    endif()
    option(T3_TRUSTED_SCENE_FLUSH "Skip the per-face residency census at flush; assets never leave after load" ON)
    if(T3_TRUSTED_SCENE_FLUSH)
        if(NOT T3_PROJECTED_FACE_QUEUE)
            message(FATAL_ERROR "T3_TRUSTED_SCENE_FLUSH requires the projected face queue")
        endif()
        target_compile_definitions(tekken3_saturn PRIVATE T3_TRUSTED_SCENE_FLUSH=1)
    endif()
    option(T3_HIGH_GEOMETRY_SCRATCH "Place hot actor geometry in High WRAM" ON)
    option(T3_HIGH_MATERIAL_PROGRAMS "Place compiled material prefixes in High WRAM" ON)
    option(T3_HIGH_TEXTURE_DESCRIPTORS "Place native texture descriptors in High WRAM" ON)
    foreach(_bank_control MATERIAL_PROGRAMS TEXTURE_DESCRIPTORS)
        if(T3_HIGH_${_bank_control})
            target_compile_definitions(tekken3_saturn PRIVATE T3_HIGH_${_bank_control}=1)
        endif()
    endforeach()
    if(T3_HIGH_GEOMETRY_SCRATCH)
        target_compile_definitions(tekken3_saturn PRIVATE T3_HIGH_GEOMETRY_SCRATCH=1)
    endif()
    option(T3_PERF_SAMPLES "Retain a bounded ring of stage timings (diagnostic overhead)" OFF)
    option(T3_SIM_PROFILE "Record nested per-tick simulation FRT costs (diagnostic overhead)" OFF)
    option(T3_MATCH_FAILURE_TRACE "Publish the last original-match phase on a guest failure" OFF)
    if(T3_MATCH_FAILURE_TRACE)
        target_compile_definitions(tekken3_fight PRIVATE T3_MATCH_FAILURE_TRACE=1)
        target_compile_definitions(tekken3_fight_force PRIVATE T3_MATCH_FAILURE_TRACE=1)
        target_compile_definitions(tekken3_saturn PRIVATE T3_MATCH_FAILURE_TRACE=1)
    endif()
    option(T3_POSE_TRACE "Publish paired debugger pose records every simulation tick" OFF)
    set(T3_SIM_PROFILE_CAPACITY "128" CACHE STRING "Simulation profile ticks retained individually (totals cover all)")
    if(T3_SIM_PROFILE)
        target_compile_definitions(tekken3_fight PRIVATE T3_SIM_PROFILE=1)
        target_compile_definitions(tekken3_saturn PRIVATE T3_SIM_PROFILE=1
            T3_SIM_PROFILE_CAPACITY=${T3_SIM_PROFILE_CAPACITY})
    endif()
    option(T3_CLOSE_CAMERA "Frame fighters at a readable distance with separation-based zoom" ON)
    if(T3_CLOSE_CAMERA)
        target_compile_definitions(tekken3_saturn PRIVATE T3_CLOSE_CAMERA=1)
    endif()
    set(T3_PERF_MODE "0" CACHE STRING "Diagnostic only: 0 full game, 1 no drawing, 2 one rendered actor")
    if(NOT T3_PERF_MODE MATCHES "^[012]$")
        message(FATAL_ERROR "T3_PERF_MODE must be 0, 1 or 2")
    endif()
    target_compile_definitions(tekken3_saturn PRIVATE T3_PERF_MODE=${T3_PERF_MODE})
    if(T3_PERF_SAMPLES)
        target_compile_definitions(tekken3_saturn PRIVATE T3_PERF_SAMPLES=1)
    endif()
    option(T3_VERIFY_PARALLEL_GEOMETRY "Compare every worker-prepared face with serial preparation (diagnostic overhead)" OFF)
    if(T3_VERIFY_PARALLEL_GEOMETRY AND NOT T3_PARALLEL_GEOMETRY)
        message(FATAL_ERROR "T3_VERIFY_PARALLEL_GEOMETRY requires T3_PARALLEL_GEOMETRY")
    endif()
    if(T3_PARALLEL_GEOMETRY)
        target_compile_definitions(tekken3_saturn PRIVATE T3_PARALLEL_GEOMETRY=1)
        if(T3_VERIFY_PARALLEL_GEOMETRY)
            target_compile_definitions(tekken3_saturn PRIVATE T3_VERIFY_PARALLEL_GEOMETRY=1)
        endif()
    endif()
    if(T3_PARALLEL_SKINNING)
        target_compile_definitions(tekken3_saturn PRIVATE T3_PARALLEL_SKINNING=1)
    endif()
    set(T3_RENDER_BENCH_TICK "0" CACHE STRING "Private fixed-pose render benchmark tick; 0 keeps live gameplay")
    option(T3_HIDE_FRAME_COUNTER "Hide the render submission counter in the live HUD" OFF)
    if(T3_HIDE_FRAME_COUNTER)
        target_compile_definitions(tekken3_saturn PRIVATE T3_HIDE_FRAME_COUNTER=1)
    endif()
    option(T3_RENDER_BENCH_HIDE_STATUS "Diagnostic: hide benchmark label in fixed-pose screenshots" OFF)
    if(T3_RENDER_BENCH_HIDE_STATUS)
        if(T3_RENDER_BENCH_TICK EQUAL 0)
            message(FATAL_ERROR "T3_RENDER_BENCH_HIDE_STATUS requires a fixed render tick")
        endif()
        target_compile_definitions(tekken3_saturn PRIVATE T3_RENDER_BENCH_HIDE_STATUS=1)
    endif()
    if(NOT T3_RENDER_BENCH_TICK MATCHES "^(0|[1-9][0-9]*)$" OR T3_RENDER_BENCH_TICK GREATER 3600)
        message(FATAL_ERROR "T3_RENDER_BENCH_TICK must be 0..3600")
    endif()
    if(T3_RENDER_BENCH_TICK GREATER 0)
        target_compile_definitions(tekken3_saturn PRIVATE T3_RENDER_BENCH_TICK=${T3_RENDER_BENCH_TICK})
    endif()
    target_include_directories(tekken3_saturn PRIVATE
        "${_t3_gen}" "${CMAKE_SOURCE_DIR}/src/saturn" "${CMAKE_SOURCE_DIR}/src/game")
    # Deliberate local-only diagnostic: embeds copyrighted authored bank data
    # ONLY when a developer passes a local filename. Public CI never sets it.
    set(T3_LOCAL_DIVMOT "" CACHE FILEPATH
        "Private compact character DIVMOT bank (.t3logic), never for distribution")
    if(T3_POSE_TRACE)
        if(NOT T3_LOCAL_DIVMOT)
            message(FATAL_ERROR "T3_POSE_TRACE requires a private T3_LOCAL_DIVMOT bank")
        endif()
        target_compile_definitions(tekken3_saturn PRIVATE T3_POSE_TRACE=1)
    endif()
    set(T3_LOCAL_COMMON_DIVMOT "" CACHE FILEPATH
        "Private compact divmot99 bank (optional)")
    set(T3_LOCAL_PSX_SEQUENCES "" CACHE FILEPATH
        "Private US PS1 original 104-command sequence manifest")
    set(T3_LOCAL_PSX_COMMON_BRANCHES "" CACHE FILEPATH
        "Private original EXE common-branch table (12-byte rows)")
    set(T3_LOCAL_PSX_REACTIONS "" CACHE FILEPATH "Private original reaction records")
    set(T3_LOCAL_PSX_BODY_TABLES "" CACHE FILEPATH "Private sqrt/joint/Paul body-radius tables")
    set(T3_LOCAL_PSX_RSQRT_TABLE "" CACHE FILEPATH "Private 768-byte original blend coefficient window")
    set(T3_LOCAL_PSX_GROUND_TABLES "" CACHE FILEPATH "Private concatenated atan/push tables")
    set(T3_LOCAL_PSX_AI_TABLES "" CACHE FILEPATH
        "Private CPU opponent EXE tables (scripts/extract_psx_ai_tables.py)")
    if(T3_LOCAL_PSX_COMMON_BRANCHES AND NOT T3_LOCAL_DIVMOT)
        message(FATAL_ERROR "T3_LOCAL_PSX_COMMON_BRANCHES requires T3_LOCAL_DIVMOT")
    endif()
    if(T3_LOCAL_PSX_SEQUENCES AND NOT T3_LOCAL_DIVMOT)
        message(FATAL_ERROR "T3_LOCAL_PSX_SEQUENCES requires T3_LOCAL_DIVMOT")
    endif()
    set(T3_LOCAL_PSX_SPLINE_TABLES "" CACHE FILEPATH
        "Private 0x660-byte normalized original PlayStation spline lookup tables")
    if(T3_LOCAL_PSX_SPLINE_TABLES AND NOT T3_LOCAL_DIVMOT)
        message(FATAL_ERROR "T3_LOCAL_PSX_SPLINE_TABLES requires T3_LOCAL_DIVMOT")
    endif()
    set(T3_LOCAL_PSX_TRIG_TABLE "" CACHE FILEPATH
        "Private original PS1 0x2800-byte sine/cosine lookup window")
    if(T3_LOCAL_PSX_TRIG_TABLE AND NOT T3_LOCAL_DIVMOT)
        message(FATAL_ERROR "T3_LOCAL_PSX_TRIG_TABLE requires T3_LOCAL_DIVMOT")
    endif()
    set(T3_LOCAL_PSX_IK_TABLES "" CACHE FILEPATH
        "Private original 0x1F2-byte normalized PS1 IK constants")
    if(T3_LOCAL_PSX_IK_TABLES AND NOT T3_LOCAL_PSX_TRIG_TABLE)
        message(FATAL_ERROR "T3_LOCAL_PSX_IK_TABLES requires T3_LOCAL_PSX_TRIG_TABLE")
    endif()
    option(T3_ENABLE_PSX_SHADOW_CONTACT
        "Private read-only PS1 contact probe with debugger-supplied world roots" OFF)
    if(T3_ENABLE_PSX_SHADOW_CONTACT)
        if(NOT T3_LOCAL_KMD OR NOT T3_LOCAL_DIVMOT OR
           NOT T3_LOCAL_PSX_TRIG_TABLE OR NOT T3_LOCAL_PSX_IK_TABLES)
            message(FATAL_ERROR "PS1 shadow contact requires private KMD, "
                "DIVMOT, trig and IK tables; no guessed inputs allowed")
        endif()
        target_compile_definitions(tekken3_saturn PRIVATE
            T3_ENABLE_PSX_SHADOW_CONTACT=1)
    endif()
    option(T3_ENABLE_PSX_SKIN_PREVIEW
        "Private visual preview of fully decoded original PS1 pose matrices" ON)
    if(T3_ENABLE_PSX_SKIN_PREVIEW)
        if(NOT T3_LOCAL_KMD OR NOT T3_LOCAL_DIVMOT OR
           NOT T3_LOCAL_PSX_TRIG_TABLE OR NOT T3_LOCAL_PSX_IK_TABLES)
            message(FATAL_ERROR "PS1 skin preview requires PRIVATE KMD, "
                "DIVMOT, trig and IK tables; no generated fallback allowed")
        endif()
        target_compile_definitions(tekken3_saturn PRIVATE
            T3_ENABLE_PSX_SKIN_PREVIEW=1)
    endif()
    option(T3_ENABLE_PSX_MOVE_LIFECYCLE "Experimental original begin/queue move clock (not combat parity)" OFF)
    if(T3_COMPILED_RENDERER AND NOT T3_ENABLE_PSX_SKIN_PREVIEW)
        message(FATAL_ERROR "T3_COMPILED_RENDERER requires T3_ENABLE_PSX_SKIN_PREVIEW")
    endif()
    option(T3_ENABLE_PSX_OWNED_MATCH "Experimental original owned movement state (damage not enabled)" ON)
    option(T3_FRAME_ON_SUBMIT "Show completed VDP1 lists rather than automatic redraws" ON)
    set(_t3_overlap_default OFF)
    if(T3_LOCAL_KMD AND T3_ENABLE_PSX_OWNED_MATCH AND T3_FRAME_ON_SUBMIT)
        set(_t3_overlap_default ON)
    endif()
    option(T3_OVERLAP_VDP1 "Prepare the next staged image while the preceding image draws/swaps" ${_t3_overlap_default})
    if(T3_OVERLAP_VDP1)
        if(NOT T3_FRAME_ON_SUBMIT)
            message(FATAL_ERROR "T3_OVERLAP_VDP1 requires complete-list frame-on-submit presentation")
        endif()
        target_compile_definitions(tekken3_saturn PRIVATE T3_OVERLAP_VDP1=1)
    endif()
    set(T3_WORLD_POSE_CACHE_ENTRIES "0" CACHE STRING "Experimental exact post-blend composition cache; 0 disables")
    if(NOT T3_WORLD_POSE_CACHE_ENTRIES MATCHES "^(0|4|8|16|32|64|128|256)$")
        message(FATAL_ERROR "T3_WORLD_POSE_CACHE_ENTRIES must be 0 or a power of two from 4 to 256")
    endif()
    if(T3_WORLD_POSE_CACHE_ENTRIES GREATER 0 AND NOT T3_ENABLE_PSX_OWNED_MATCH)
        message(FATAL_ERROR "World composition reuse requires the owned match")
    endif()
    target_compile_definitions(tekken3_saturn PRIVATE T3_WORLD_POSE_CACHE_ENTRIES=${T3_WORLD_POSE_CACHE_ENTRIES})
    option(T3_CPU_DIAGNOSTICS "Inspect actual cache state at boot on both SH-2 CPUs" OFF)
    option(T3_SHARE_ACTOR_RESOURCES "Experimental shared immutable textures/programs for identical original actors" OFF)
    option(T3_ASSET_TOPOLOGY "Read immutable decoded topology directly from the resident original archive" OFF)
    if(T3_ASSET_TOPOLOGY)
        if(NOT T3_LOCAL_KMD)
            message(FATAL_ERROR "Resident asset topology requires the private original asset")
        endif()
        target_compile_definitions(tekken3_saturn PRIVATE T3_ASSET_TOPOLOGY=1)
    endif()
    if(T3_SHARE_ACTOR_RESOURCES)
        if(NOT T3_LOCAL_KMD OR NOT T3_LOCAL_CHARACTER_ARC)
            message(FATAL_ERROR "Shared actor resources require the original mesh and texture archive")
        endif()
        target_compile_definitions(tekken3_saturn PRIVATE T3_SHARE_ACTOR_RESOURCES=1)
    endif()
    set(T3_LOCAL_STAGES "" CACHE PATH "Private USA import containing the stage records in raw/ and SLUS_004.02")
    set(T3_ARCADE_ROMS "" CACHE PATH "Private MAME tekken3 ROM set (directory or zip) for arcade-derived VDP2 stages 0-12")
    option(T3_ARCADE_STAGES "Arcade stage edition with mandatory 4 MiB RAM cart; PS1 packs stay default" OFF)
    # Older caches may still contain the former independent cart switch.
    set(T3_ARCADE_CART "${T3_ARCADE_STAGES}" CACHE INTERNAL "Arcade stages require a 4 MiB cart")
    set(_t3_stage_default OFF)
    if(T3_LOCAL_STAGES)
        set(_t3_stage_default ON)
    endif()
    option(T3_TITLE_SCREEN "Show a title screen and wait for START before the first fight" OFF)
    if(T3_TITLE_SCREEN)
        target_compile_definitions(tekken3_saturn PRIVATE T3_TITLE_SCREEN=1)
    endif()
    set(T3_LOCAL_TITLE_OVERLAY "" CACHE FILEPATH "Private USA title.ovl record for original title artwork")
    if(T3_TITLE_SCREEN AND T3_LOCAL_TITLE_OVERLAY AND NOT T3_FIGHTER_PACKS)
        set(_t3_title_gen "${CMAKE_BINARY_DIR}/generated/private_title")
        add_custom_command(OUTPUT "${_t3_title_gen}/TITLE.BIN"
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/extract_title_art.py"
                --overlay "${T3_LOCAL_TITLE_OVERLAY}" --out "${_t3_title_gen}"
            DEPENDS "${CMAKE_SOURCE_DIR}/scripts/extract_title_art.py" "${T3_LOCAL_TITLE_OVERLAY}" VERBATIM)
        target_sources(tekken3_saturn PRIVATE "${_t3_title_gen}/TITLE.BIN")
        list(APPEND _t3_stage_disc_files "${_t3_title_gen}/TITLE.BIN")
        target_compile_definitions(tekken3_saturn PRIVATE T3_ORIGINAL_TITLE=1)
    endif()
    set(T3_LOCAL_SFX "" CACHE PATH "Private USA import (SLUS_004.02, raw/072, 073, 080; Law ARC via T3_LOCAL_ACTOR1_ARC): adds the original combat sounds and voices")
    set(T3_STAGE_CDDA_WAV "" CACHE FILEPATH "Private stage music WAV for the mixed-mode disc")
    # Experimental ADX stream (docs/IMA_STREAM_EXPERIMENT.md): the output of scripts/encode_adx_stream.py (ima.bin,
    # ima_meta.h; private, never in Git). The fight plays it instead of CD-DA, from the player's own arena in .bss;
    # the menu opens it from the title with L+R+A held and START.
    set(T3_ADX_MUSIC_DIR "" CACHE PATH "Encoded ADX track for the fight and the menu's stream test (private)")
    option(T3_FIGHT_ADX_MUSIC "Play the ADX stream in the fight (needs T3_ADX_MUSIC_DIR; see docs/IMA_STREAM_EXPERIMENT.md)" OFF)
    if(T3_FIGHT_ADX_MUSIC AND NOT T3_ADX_MUSIC_DIR)
        message(FATAL_ERROR "T3_FIGHT_ADX_MUSIC needs T3_ADX_MUSIC_DIR")
    endif()
    if(T3_FIGHT_ADX_MUSIC)
        get_filename_component(_t3_adx_dir "${T3_ADX_MUSIC_DIR}" ABSOLUTE)
        target_sources(tekken3_saturn PRIVATE src/saturn/adx_music.c)
        target_include_directories(tekken3_saturn PRIVATE "${_t3_adx_dir}")
        target_compile_definitions(tekken3_saturn PRIVATE T3_ADX_MUSIC=1 T3_ADX_MUSIC_RESIDENT=1)
    endif()
    option(T3_STAGE_CDDA "Play the stage theme from audio track 2 after boot loading" OFF)
    if(T3_STAGE_CDDA)
        if(NOT T3_LOCAL_SFX OR NOT EXISTS "${T3_STAGE_CDDA_WAV}")
            message(FATAL_ERROR "T3_STAGE_CDDA requires T3_LOCAL_SFX and T3_STAGE_CDDA_WAV")
        endif()
        target_sources(tekken3_saturn PRIVATE src/saturn/stage_cdda.c)
        target_compile_definitions(tekken3_saturn PRIVATE T3_STAGE_CDDA=1)
        # build_stage_themes.py leaves this table beside the joined themes.
        get_filename_component(_t3_music_dir "${T3_STAGE_CDDA_WAV}" DIRECTORY)
        if(EXISTS "${_t3_music_dir}/t3_music.h")
            target_include_directories(tekken3_saturn PRIVATE "${_t3_music_dir}")
            target_compile_definitions(tekken3_saturn PRIVATE T3_MUSIC_TABLE=1)
        endif()
    endif()
    set(T3_LOCAL_ACTOR1_VAB "${T3_LOCAL_SFX}/raw/080.bin" CACHE FILEPATH "Private P2 voice header (BNS 72+4n; 80 Law, 120 Hwoarang)")
    set(T3_ACTOR1_NAME_WIDTH "26" CACHE STRING "P2 name sprite width in texels (26 Law, 71 Hwoarang)")
    if(T3_LOCAL_SFX)
        set(_t3_sfx_gen "${CMAKE_BINARY_DIR}/generated/private_sfx")
        # A pack build keeps the fixed sounds here and each fighter's voices in its pack.
        set(_t3_sfx_voice_args "")
        set(_t3_sfx_voice_inputs "")
        if(NOT T3_FIGHTER_PACKS)
            set(_t3_sfx_voice_args
                --voice "0:0:${T3_LOCAL_SFX}/raw/072.bin:${T3_LOCAL_SFX}/raw/073.bin"
                --voice "1:${T3_SECOND_CHARACTER_ID}:${T3_LOCAL_ACTOR1_VAB}:${T3_LOCAL_ACTOR1_ARC}")
            set(_t3_sfx_voice_inputs "${T3_LOCAL_SFX}/raw/072.bin" "${T3_LOCAL_SFX}/raw/073.bin"
                "${T3_LOCAL_ACTOR1_VAB}" "${T3_LOCAL_ACTOR1_ARC}")
        endif()
        # The self-test build has no High WRAM for the CONTINUE?/GAME OVER sounds.
        if(T3_LADDER_SELFTEST)
            set(_t3_arcade_sfx_args "")
        else()
            set(_t3_arcade_sfx_args --with-arcade)
        endif()
        add_custom_command(OUTPUT "${_t3_sfx_gen}/SFX.BIN" "${_t3_sfx_gen}/t3_local_sfx.h"
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/extract_psx_sfx.py"
                --exe "${T3_LOCAL_SFX}/SLUS_004.02" --out "${_t3_sfx_gen}/tables" --generated "${_t3_sfx_gen}"
                ${_t3_arcade_sfx_args} ${_t3_sfx_voice_args}
            DEPENDS "${CMAKE_SOURCE_DIR}/scripts/extract_psx_sfx.py" "${T3_LOCAL_SFX}/SLUS_004.02"
                ${_t3_sfx_voice_inputs} VERBATIM)
        target_sources(tekken3_saturn PRIVATE src/saturn/sfx.c "${_t3_sfx_gen}/t3_local_sfx.h")
        target_include_directories(tekken3_saturn PRIVATE "${_t3_sfx_gen}")
        list(APPEND _t3_stage_disc_files "${_t3_sfx_gen}/SFX.BIN")
        target_compile_definitions(tekken3_saturn PRIVATE T3_SFX=1)
    endif()
    set(T3_LOCAL_HUD_EXE "" CACHE FILEPATH "Private USA SLUS_004.02 for original fight HUD sprites")
    set(T3_LOCAL_HUD_ACTOR0_ARC "${CMAKE_SOURCE_DIR}/assets/imported/tekken3-usa/raw/073.bin"
        CACHE FILEPATH "Private P1 costume texture ARC for the original name plate")
    set(T3_LOCAL_HUD_ACTOR1_ARC "${CMAKE_SOURCE_DIR}/assets/imported/law-import/raw/081.bin"
        CACHE FILEPATH "Private P2 costume texture ARC for the original name plate")
    option(T3_ORIGINAL_HUD "Draw private original fight HUD bar, timer and mark sprites" OFF)
    if(T3_ORIGINAL_HUD)
        target_compile_definitions(tekken3_saturn PRIVATE T3_ACTOR1_NAME_WIDTH=${T3_ACTOR1_NAME_WIDTH})
        option(T3_ORIGINAL_HUD_BARS "Draw original health bar sprites (off isolates their cost)" ON)
        if(NOT T3_LOCAL_HUD_EXE OR NOT EXISTS "${T3_LOCAL_HUD_EXE}")
            message(FATAL_ERROR "T3_ORIGINAL_HUD requires T3_LOCAL_HUD_EXE")
        endif()
        foreach(_t3_hud_arc T3_LOCAL_HUD_ACTOR0_ARC T3_LOCAL_HUD_ACTOR1_ARC)
            if(NOT EXISTS "${${_t3_hud_arc}}")
                message(FATAL_ERROR "T3_ORIGINAL_HUD requires ${_t3_hud_arc}")
            endif()
        endforeach()
        set(_t3_hud_gen "${CMAKE_BINARY_DIR}/generated/private_hud")
        add_custom_command(OUTPUT "${_t3_hud_gen}/HUD.BIN"
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/extract_psx_hud.py"
                --exe "${T3_LOCAL_HUD_EXE}" --out "${_t3_hud_gen}"
                --actor0-arc "${T3_LOCAL_HUD_ACTOR0_ARC}"
                --actor1-arc "${T3_LOCAL_HUD_ACTOR1_ARC}"
                --actor1-name-width "${T3_ACTOR1_NAME_WIDTH}"
            DEPENDS "${CMAKE_SOURCE_DIR}/scripts/extract_psx_hud.py"
                "${CMAKE_SOURCE_DIR}/scripts/psx_character_textures.py"
                "${CMAKE_SOURCE_DIR}/third_party/Tekken3Remake/tools/research/system_textures.py"
                "${T3_LOCAL_HUD_EXE}"
                "${T3_LOCAL_HUD_ACTOR0_ARC}" "${T3_LOCAL_HUD_ACTOR1_ARC}"
            VERBATIM)
        target_sources(tekken3_saturn PRIVATE src/saturn/original_hud.c
            "${_t3_hud_gen}/HUD.BIN")
        list(APPEND _t3_stage_disc_files "${_t3_hud_gen}/HUD.BIN")
        add_custom_command(OUTPUT "${_t3_hud_gen}/TEAMHUD.BIN"
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/extract_team_hud.py"
                --exe "${T3_LOCAL_HUD_EXE}" --hud "${_t3_hud_gen}/HUD.BIN" --out "${_t3_hud_gen}/TEAMHUD.BIN"
            DEPENDS "${CMAKE_SOURCE_DIR}/scripts/extract_team_hud.py"
                "${CMAKE_SOURCE_DIR}/scripts/extract_psx_hud.py"
                "${CMAKE_SOURCE_DIR}/third_party/Tekken3Remake/tools/research/system_textures.py"
                "${T3_LOCAL_HUD_EXE}" "${_t3_hud_gen}/HUD.BIN" VERBATIM)
        list(APPEND _t3_stage_disc_files "${_t3_hud_gen}/TEAMHUD.BIN")
        # Practice's key display pictures (PKEYS.BIN): arrows and button icons from the title screen's pad textures.
        if(T3_LOCAL_TITLE_OVERLAY AND EXISTS "${T3_LOCAL_TITLE_OVERLAY}" AND T3_LOCAL_CHARACTER_ARC AND EXISTS "${T3_LOCAL_CHARACTER_ARC}")
            add_custom_command(OUTPUT "${_t3_hud_gen}/PKEYS.BIN"
                COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/build_practice_icons.py"
                    --exe "${T3_LOCAL_HUD_EXE}" --title "${T3_LOCAL_TITLE_OVERLAY}" --arc "${T3_LOCAL_CHARACTER_ARC}" --out "${_t3_hud_gen}/PKEYS.BIN"
                DEPENDS "${CMAKE_SOURCE_DIR}/scripts/build_practice_icons.py" "${CMAKE_SOURCE_DIR}/scripts/extract_psx_hud.py"
                    "${CMAKE_SOURCE_DIR}/third_party/Tekken3Remake/tools/research/system_textures.py"
                    "${CMAKE_SOURCE_DIR}/third_party/Tekken3Remake/tools/research/overlay_images.py"
                    "${T3_LOCAL_HUD_EXE}" "${T3_LOCAL_TITLE_OVERLAY}" "${T3_LOCAL_CHARACTER_ARC}"
                VERBATIM)
            target_sources(tekken3_saturn PRIVATE src/saturn/practice_icons.c "${_t3_hud_gen}/PKEYS.BIN")
            list(APPEND _t3_stage_disc_files "${_t3_hud_gen}/PKEYS.BIN")
            target_compile_definitions(tekken3_saturn PRIVATE T3_PRACTICE_ICONS=1)
            # Practice's text in the original font (PFONT.BIN): the HUD, prompts and menu pages.
            add_custom_command(OUTPUT "${_t3_hud_gen}/PFONT.BIN"
                COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/build_practice_font.py"
                    --exe "${T3_LOCAL_HUD_EXE}" --out "${_t3_hud_gen}/PFONT.BIN"
                DEPENDS "${CMAKE_SOURCE_DIR}/scripts/build_practice_font.py" "${CMAKE_SOURCE_DIR}/scripts/extract_psx_hud.py"
                    "${CMAKE_SOURCE_DIR}/third_party/Tekken3Remake/tools/research/system_textures.py" "${T3_LOCAL_HUD_EXE}"
                VERBATIM)
            target_sources(tekken3_saturn PRIVATE src/saturn/practice_font.c src/saturn/practice_hud.c "${_t3_hud_gen}/PFONT.BIN")
            list(APPEND _t3_stage_disc_files "${_t3_hud_gen}/PFONT.BIN")
            target_compile_definitions(tekken3_saturn PRIVATE T3_PRACTICE_FONT=1)
        endif()
        target_compile_definitions(tekken3_saturn PRIVATE T3_ORIGINAL_HUD=1)
        if(T3_ORIGINAL_HUD_BARS)
            target_compile_definitions(tekken3_saturn PRIVATE T3_ORIGINAL_HUD_BARS=1)
        endif()
    endif()
    option(T3_VDP2_FLOOR "Draw the private stages with NBG0 and RBG0" ${_t3_stage_default})
    if(T3_ARCADE_STAGES AND NOT T3_VDP2_FLOOR)
        message(FATAL_ERROR "T3_ARCADE_STAGES requires T3_VDP2_FLOOR")
    endif()
    if(T3_VDP2_FLOOR)
        if(NOT T3_LOCAL_STAGES)
            message(FATAL_ERROR "T3_VDP2_FLOOR requires T3_LOCAL_STAGES")
        endif()
        if(NOT T3_LOCAL_KMD OR NOT T3_ENABLE_PSX_OWNED_MATCH OR NOT T3_FRAME_ON_SUBMIT)
            message(FATAL_ERROR "Private stages require the original owned encounter and frame-on-submit presentation")
        endif()
        set(_t3_stage_gen "${CMAKE_BINARY_DIR}/generated/private_stage")
        set(_t3_arcade_gen "${CMAKE_BINARY_DIR}/generated/private_stage_arcade")
        set(_t3_arcade_rom_deps "")
        if(T3_ARCADE_STAGES)
            set(T3_CART_WARNING_IMAGE "${CMAKE_SOURCE_DIR}/assets/imported/arcade-cart/gon.jpeg"
                CACHE FILEPATH "Private 4 MiB cart warning artwork")
            if(EXISTS "${T3_CART_WARNING_IMAGE}")
                set(_t3_warning "${_t3_arcade_gen}/GONCART.BIN")
                add_custom_command(OUTPUT "${_t3_warning}"
                    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/pack_cart_warning.py"
                        "${T3_CART_WARNING_IMAGE}" "${_t3_warning}"
                    DEPENDS "${CMAKE_SOURCE_DIR}/scripts/pack_cart_warning.py" "${T3_CART_WARNING_IMAGE}" VERBATIM)
                list(APPEND _t3_stage_disc_files "${_t3_warning}")
            endif()
            if(NOT T3_ARCADE_ROMS)
                message(FATAL_ERROR "T3_ARCADE_STAGES requires T3_ARCADE_ROMS")
            endif()
            if(IS_DIRECTORY "${T3_ARCADE_ROMS}")
                file(GLOB _t3_arcade_rom_deps "${T3_ARCADE_ROMS}/*")
            else()
                set(_t3_arcade_rom_deps "${T3_ARCADE_ROMS}")
            endif()
        endif()
        # Stages on the disc. Each bake takes about two minutes, so each is its own build step.
        # A roster build takes every stage a fighter can choose (scripts/fighter_roster.py);
        # the fixed-pair test builds have no selection and use the first.
        set(_t3_stages_default "0")
        if(T3_FIGHTER_PACKS)
            file(STRINGS "${CMAKE_SOURCE_DIR}/scripts/fighter_roster.py" _t3_stages_line REGEX "^STAGE_NUMBERS = ")
            string(REGEX MATCHALL "[0-9]+" _t3_stages_default "${_t3_stages_line}")
        endif()
        set(T3_STAGES "${_t3_stages_default}" CACHE STRING "Stage numbers baked onto the disc")
        set(_t3_stage_files "")
        set(_t3_cart_files "")
        set(_t3_cart_stages "")
        foreach(_t3_stage IN LISTS T3_STAGES)
            math(EXPR _t3_stage_arc "36+${_t3_stage}")
            math(EXPR _t3_stage_tmd "56+${_t3_stage}")
            string(LENGTH "${_t3_stage}" _t3_stage_digits)
            set(_t3_stage_name "${_t3_stage}")
            if(_t3_stage_digits EQUAL 1)
                set(_t3_stage_name "0${_t3_stage}")
            endif()
            set(_t3_stage_out_dir "${_t3_stage_gen}")
            set(_t3_stage_deps
                "${T3_LOCAL_STAGES}/raw/0${_t3_stage_arc}.bin" "${T3_LOCAL_STAGES}/raw/0${_t3_stage_tmd}.bin"
                "${T3_LOCAL_STAGES}/SLUS_004.02")
            if(T3_ARCADE_STAGES AND _t3_stage LESS 13)
                if(NOT _t3_stage EQUAL 7)
                    list(APPEND _t3_cart_stages "${_t3_stage}")
                    list(APPEND _t3_cart_files "${_t3_arcade_gen}/STG${_t3_stage_name}.BIN")
                endif()
                # Arcade-derived VDP2 stages 0-12; stages 13, 14 and the ball court stay PS1/current.
                set(_t3_stage_out_dir "${_t3_arcade_gen}")
                set(_t3_stage_deps "${T3_LOCAL_STAGES}/SLUS_004.02")
                if(EXISTS "${T3_LOCAL_STAGES}/raw/0${_t3_stage_arc}.bin")
                    list(APPEND _t3_stage_deps "${T3_LOCAL_STAGES}/raw/0${_t3_stage_arc}.bin")
                endif()
                add_custom_command(OUTPUT "${_t3_stage_out_dir}/STG${_t3_stage_name}.BIN"
                    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/build_arcade_stage_packs.py"
                        --roms "${T3_ARCADE_ROMS}" --output "${_t3_stage_out_dir}"
                        --stages "${_t3_stage}" --source "${T3_LOCAL_STAGES}" --jobs 1
                    DEPENDS "${CMAKE_SOURCE_DIR}/scripts/build_arcade_stage_packs.py"
                        "${CMAKE_SOURCE_DIR}/scripts/arcade_raycast.py"
                        "${CMAKE_SOURCE_DIR}/third_party/Tekken3Remake/tools/remake_import/arcade.py"
                        "${CMAKE_SOURCE_DIR}/scripts/stage_cells.py"
                        "${CMAKE_SOURCE_DIR}/scripts/build_stage_packs.py"
                        "${CMAKE_SOURCE_DIR}/scripts/psx_character_textures.py"
                        "${CMAKE_SOURCE_DIR}/src/game/stage_format.h"
                        ${_t3_stage_deps} ${_t3_arcade_rom_deps} VERBATIM)
            else()
                add_custom_command(OUTPUT "${_t3_stage_out_dir}/STG${_t3_stage_name}.BIN"
                    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/build_stage_packs.py"
                        --source "${T3_LOCAL_STAGES}" --output "${_t3_stage_out_dir}"
                        --stages "${_t3_stage}" --jobs 1
                    DEPENDS "${CMAKE_SOURCE_DIR}/scripts/build_stage_packs.py"
                        "${CMAKE_SOURCE_DIR}/scripts/stage_cells.py"
                        "${CMAKE_SOURCE_DIR}/scripts/panorama_raycast.py"
                        "${CMAKE_SOURCE_DIR}/scripts/psx_character_textures.py"
                        "${CMAKE_SOURCE_DIR}/src/game/stage_format.h"
                        ${_t3_stage_deps} VERBATIM)
            endif()
            if(NOT T3_ARCADE_STAGES OR _t3_stage GREATER_EQUAL 13)
                list(APPEND _t3_stage_files "${_t3_stage_out_dir}/STG${_t3_stage_name}.BIN")
            endif()
        endforeach()
        target_sources(tekken3_saturn PRIVATE src/saturn/stage_vdp2.c)
        if(T3_ARCADE_STAGES)
            if(NOT _t3_cart_stages)
                message(FATAL_ERROR "T3_ARCADE_CART requires at least one reachable arcade stage")
            endif()
            list(JOIN _t3_cart_stages "," _t3_cart_list)
            set(_t3_cart_file "${_t3_arcade_gen}/CART.BIN")
            add_custom_command(OUTPUT "${_t3_cart_file}"
                COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/build_arcade_cart.py"
                    --input "${_t3_arcade_gen}" --output "${_t3_cart_file}" --stages "${_t3_cart_list}"
                DEPENDS "${CMAKE_SOURCE_DIR}/scripts/build_arcade_cart.py" ${_t3_cart_files} VERBATIM)
            list(APPEND _t3_stage_disc_files "${_t3_cart_file}")
            target_sources(tekken3_saturn PRIVATE src/saturn/arcade_cart.c)
            target_compile_definitions(tekken3_saturn PRIVATE T3_ARCADE_CART=1)
            set_source_files_properties(src/saturn/arcade_cart.c PROPERTIES COMPILE_OPTIONS "-Os")
            # Leave room for the CD ring reader and the full Master stack in High WRAM.
            set_source_files_properties(src/game/practice_data.c src/game/practice_menu.c
                src/game/practice_commands.c src/game/practice_guide.c src/game/practice_keys.c
                src/game/practice_replay.c src/game/practice_dummy.c src/game/practice_signal.c
                src/game/pause_menu.c src/game/game_options.c src/game/name_entry.c
                src/game/run_records.c src/game/unlocks.c PROPERTIES COMPILE_OPTIONS "-Os")
        endif()
        option(T3_PARTICLE_FIGHTER_OT "Experimental: preserve original fighter face OT metadata" OFF)
        if(T3_PARTICLE_FIGHTER_OT)
            if(NOT T3_LOCAL_KMD)
                message(FATAL_ERROR "T3_PARTICLE_FIGHTER_OT requires original KMD")
            endif()
            target_compile_definitions(tekken3_saturn PRIVATE T3_PARTICLE_FIGHTER_OT=1)
        endif()
        option(T3_PARTICLE_IMAGE_SNAPSHOT "Experimental: capture effect sprites with each fighter image" OFF)
        if(T3_PARTICLE_IMAGE_SNAPSHOT)
            if(NOT T3_ENABLE_PSX_OWNED_MATCH OR NOT T3_PSX_CAMERA OR NOT T3_SLAVE_SIMULATION)
                message(FATAL_ERROR "T3_PARTICLE_IMAGE_SNAPSHOT requires owned match, PSX camera and Slave simulation")
            endif()
            target_compile_definitions(tekken3_saturn PRIVATE T3_PARTICLE_IMAGE_SNAPSHOT=1)
        endif()
        option(T3_PARTICLE_PREPARE "Diagnostic: prepare captured particle quads on SH-2" OFF)
        if(T3_PARTICLE_PREPARE)
            if(NOT T3_PARTICLE_IMAGE_SNAPSHOT OR NOT T3_ORIGINAL_HUD OR NOT T3_LOCAL_HUD_EXE)
                message(FATAL_ERROR "T3_PARTICLE_PREPARE requires particle snapshot and original HUD")
            endif()
            set(_t3_particle_gen "${CMAKE_BINARY_DIR}/generated/private_particles")
            add_custom_command(OUTPUT "${_t3_particle_gen}/EFFECTS.BIN"
                COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/extract_psx_particle_assets.py"
                    --exe "${T3_LOCAL_HUD_EXE}" --out "${_t3_particle_gen}"
                DEPENDS "${CMAKE_SOURCE_DIR}/scripts/extract_psx_particle_assets.py"
                    "${CMAKE_SOURCE_DIR}/scripts/extract_psx_hud.py"
                    "${CMAKE_SOURCE_DIR}/scripts/extract_psx_ai_tables.py"
                    "${CMAKE_SOURCE_DIR}/third_party/Tekken3Remake/tools/research/system_textures.py"
                    "${CMAKE_SOURCE_DIR}/third_party/Tekken3Remake/tools/remake_import/layouts/usa.json"
                    "${T3_LOCAL_HUD_EXE}" VERBATIM)
            target_sources(tekken3_saturn PRIVATE src/saturn/particle_prepare.c "${_t3_particle_gen}/EFFECTS.BIN")
            list(APPEND _t3_stage_disc_files "${_t3_particle_gen}/EFFECTS.BIN")
            target_compile_definitions(tekken3_saturn PRIVATE T3_PARTICLE_PREPARE=1)
        endif()
        option(T3_PARTICLE_TEXTURE_PROBE "Diagnostic: static original spark on the additive layer" OFF)
        if(T3_PARTICLE_TEXTURE_PROBE)
            if(NOT T3_PARTICLE_PREPARE OR NOT T3_STAGE_ADD_PROBE)
                message(FATAL_ERROR "T3_PARTICLE_TEXTURE_PROBE requires particle preparation and additive probe")
            endif()
            target_compile_definitions(tekken3_saturn PRIVATE T3_PARTICLE_TEXTURE_PROBE=1)
        endif()
        option(T3_PARTICLE_SWAP_PROBE "Diagnostic: publish a live particle palette with each VDP1 swap" OFF)
        if(T3_PARTICLE_SWAP_PROBE)
            if(NOT T3_PARTICLE_TEXTURE_PROBE)
                message(FATAL_ERROR "T3_PARTICLE_SWAP_PROBE requires T3_PARTICLE_TEXTURE_PROBE")
            endif()
            target_compile_definitions(tekken3_saturn PRIVATE T3_PARTICLE_SWAP_PROBE=1)
        endif()
        option(T3_PARTICLE_POSITION_PROBE "Diagnostic: position and scale one live particle" OFF)
        if(T3_PARTICLE_POSITION_PROBE)
            if(NOT T3_PARTICLE_SWAP_PROBE)
                message(FATAL_ERROR "T3_PARTICLE_POSITION_PROBE requires T3_PARTICLE_SWAP_PROBE")
            endif()
            target_compile_definitions(tekken3_saturn PRIVATE T3_PARTICLE_POSITION_PROBE=1)
        endif()
        option(T3_PARTICLE_MULTI_PROBE "Diagnostic: combine all visible additive particles" OFF)
        if(T3_PARTICLE_MULTI_PROBE)
            if(NOT T3_PARTICLE_POSITION_PROBE)
                message(FATAL_ERROR "T3_PARTICLE_MULTI_PROBE requires T3_PARTICLE_POSITION_PROBE")
            endif()
            target_compile_definitions(tekken3_saturn PRIVATE T3_PARTICLE_MULTI_PROBE=1)
        endif()
        option(T3_STAGE_ADD_PROBE "Diagnostic: fixed RGB additive VDP2 rectangle" OFF)
        if(T3_STAGE_ADD_PROBE)
            target_compile_definitions(tekken3_saturn PRIVATE T3_STAGE_ADD_PROBE=1)
        endif()
        target_include_directories(tekken3_saturn PRIVATE "${_t3_stage_gen}" "${_t3_arcade_gen}")
        list(APPEND _t3_stage_disc_files ${_t3_stage_files})
        target_compile_definitions(tekken3_saturn PRIVATE T3_VDP2_FLOOR=1)
        option(T3_STAGE_BENCH_EVERY_FRAME "Profiling only: remap the stage layers every frame" OFF)
        if(T3_STAGE_BENCH_EVERY_FRAME)
            target_compile_definitions(tekken3_saturn PRIVATE T3_STAGE_BENCH_EVERY_FRAME=1)
        endif()
    endif()
    set(_t3_fused_default OFF)
    if(T3_VDP2_FLOOR AND T3_LOCAL_CHARACTER_ARC AND T3_PARALLEL_GEOMETRY AND
       T3_PARALLEL_SKINNING AND T3_DIRECT_FACE_SPANS AND
       NOT T3_COMPILED_RENDERER AND NOT T3_NATIVE_COMMANDS AND NOT T3_VERIFY_PARALLEL_GEOMETRY)
        set(_t3_fused_default ON)
    endif()
    option(T3_FUSED_ACTOR_PREPARATION "Prepare each owned actor from skin through faces in one parallel range" ${_t3_fused_default})
    if(T3_FUSED_ACTOR_PREPARATION)
        if(NOT T3_PARALLEL_GEOMETRY OR NOT T3_PARALLEL_SKINNING OR
           NOT T3_DIRECT_FACE_SPANS OR NOT T3_ENABLE_PSX_OWNED_MATCH OR
           T3_NATIVE_COMMANDS OR T3_VERIFY_PARALLEL_GEOMETRY)
            message(FATAL_ERROR "Fused actors require owned match, parallel skin/geometry and direct spans without native commands or geometry verification")
        endif()
        target_compile_definitions(tekken3_saturn PRIVATE T3_FUSED_ACTOR_PREPARATION=1)
    endif()
    set(_t3_skin_screen_default OFF)
    if(T3_FUSED_ACTOR_PREPARATION AND NOT T3_COMPILED_RENDERER)
        set(_t3_skin_screen_default ON)
    endif()
    option(T3_SKIN_TO_SCREEN "Skin fused actors straight to screen through camera-concatenated joints" ${_t3_skin_screen_default})
    if(T3_SKIN_TO_SCREEN)
        if(NOT T3_FUSED_ACTOR_PREPARATION)
            message(FATAL_ERROR "T3_SKIN_TO_SCREEN requires T3_FUSED_ACTOR_PREPARATION=ON")
        endif()
        target_compile_definitions(tekken3_saturn PRIVATE T3_SKIN_TO_SCREEN=1)
    endif()
    # Evaluate a fighter's single-frame base skeleton once instead of every image
    # (Ball filters it out below).
    target_compile_definitions(tekken3_saturn PRIVATE T3_STATIC_BASE_CACHE=1)

    set(_t3_branch_default OFF)
    option(T3_SLAVE_SIMULATION "Experimental serial simulation overlapped with painter flush" OFF)
    if(T3_SLAVE_SIMULATION)
        # Input tapes only read or record inputs; the Slave loop replays them (CPU capture: move_probe.c).
        # T3_SIM_PROFILE times the Slave's own ticks on its FRT (sim_profile.c).
        if(NOT T3_FUSED_ACTOR_PREPARATION OR T3_PERF_SAMPLES OR T3_POSE_TRACE)
            message(FATAL_ERROR "Slave simulation requires fused actors without intrusive simulation instrumentation")
        endif()
        enable_language(ASM)
        target_sources(tekken3_saturn PRIVATE src/saturn/simulation_stack.S)
        target_compile_definitions(tekken3_saturn PRIVATE T3_SLAVE_SIMULATION=1)
        # The Master computes the second fighter's local pose while it waits for the Slave's tick
        # (src/saturn/pose_helper.c); the simulation's result is the same with it off.
        option(T3_POSE_HELPER "Master computes one fighter's local pose during the Slave tick" ON)
        if(T3_POSE_HELPER)
            target_sources(tekken3_saturn PRIVATE src/saturn/pose_helper.c)
            target_compile_definitions(tekken3_saturn PRIVATE T3_POSE_HELPER=1)
            # Test only: the Slave recomputes every pose the Master did and counts differences
            # (g_t3_pose_verify); T3_DEFERRED_TICKS=0 makes the Master wait for, and help with, every tick.
            option(T3_POSE_HELPER_VERIFY "Test: check each helped pose against the Slave's own" OFF)
            if(T3_POSE_HELPER_VERIFY)
                target_compile_definitions(tekken3_fight PRIVATE T3_POSE_HELPER_VERIFY=1)
            endif()
        endif()
        # Hardware bench disc: the attract fight is measured from tick 600 to 4200 (one game minute, the same
        # fight on every variant) and a results page then stays on screen. The value is the page's label.
        set(T3_BENCH "" CACHE STRING "Test disc: label of the self-reporting bench (empty: off)")
        if(NOT T3_BENCH STREQUAL "")
            target_compile_definitions(tekken3_saturn PRIVATE "T3_BENCH=\"${T3_BENCH}\"")
        endif()
        # The bench's probes (bench_probe.c): PC samplers and memory costs on extra result pages. They cost about
        # 20% of the speed on the console (2026-12-10), so a disc that compares speeds leaves them out.
        option(T3_BENCH_PROBE "Bench disc: add the PC sampler and memory cost pages" OFF)
        if(T3_BENCH_PROBE AND NOT T3_BENCH STREQUAL "")
            target_compile_definitions(tekken3_saturn PRIVATE T3_BENCH_PROBE=1)
            target_sources(tekken3_saturn PRIVATE src/saturn/bench_probe.c)
            set_source_files_properties(src/saturn/bench_probe.c PROPERTIES COMPILE_OPTIONS "-Os")   # cold code, High WRAM is short
        endif()
        # The bench's kernel page (src/game/bench_kernels.h): two tick kernels timed natural, warm and cold
        # on the Slave, to tell cache misses from instruction cost (docs/PERF_PLAN_2026-12-11.md).
        option(T3_BENCH_KERNELS "Bench disc: add the cold/warm kernel timing page" OFF)
        if(T3_BENCH_KERNELS AND NOT T3_BENCH STREQUAL "")
            target_compile_definitions(tekken3_saturn PRIVATE T3_BENCH_KERNELS=1)
            target_compile_definitions(tekken3_fight PRIVATE T3_BENCH_KERNELS=1)
            target_sources(tekken3_saturn PRIVATE src/saturn/bench_kernels.c)
        endif()
        # The bench's instruction page (src/saturn/bench_insn.h): what each SH-2 instruction kind costs on
        # each CPU of the console (docs/PERF_PLAN_2026-12-11.md).
        option(T3_BENCH_INSN "Bench disc: add the instruction cost page" OFF)
        if(T3_BENCH_INSN AND NOT T3_BENCH STREQUAL "")
            target_compile_definitions(tekken3_saturn PRIVATE T3_BENCH_INSN=1)
            target_sources(tekken3_saturn PRIVATE src/saturn/bench_insn.c)
            set_source_files_properties(src/saturn/bench_insn.c PROPERTIES COMPILE_OPTIONS "-Os")
        endif()
        set(T3_DEFERRED_TICKS "" CACHE STRING "Test: ticks run during render (empty: 4)")
        if(NOT T3_DEFERRED_TICKS STREQUAL "")
            target_compile_definitions(tekken3_saturn PRIVATE T3_DEFERRED_TICKS=${T3_DEFERRED_TICKS})
        endif()
    endif()
    # The console frame timeline (docs/FRAME_TIMELINE_CONSOLE.md): DEBUG pages showing when the Master and the
    # Slave ran each stage of one image, and, with T3_SIM_PROFILE, the cost of each part of a tick. Never a release.
    # Console experiment (docs/FRAME_TIMELINE_CONSOLE.md): the console tick costs 2-4x its Ymir time in every
    # stage, which points at instruction-cache misses. The whole fight library at -Os tests that on hardware.
    option(T3_FIGHT_SIZE_OPT "Experiment: compile the fight simulation library with -Os" OFF)
    if(T3_FIGHT_SIZE_OPT)
        target_compile_options(tekken3_fight PRIVATE -Os)
    endif()
    option(T3_FRAME_TIMELINE "DEBUG pages: Master/Slave frame timeline (and tick parts with T3_SIM_PROFILE)" OFF)
    if(T3_FRAME_TIMELINE)
        if(NOT T3_SLAVE_SIMULATION)
            message(FATAL_ERROR "T3_FRAME_TIMELINE needs T3_SLAVE_SIMULATION=ON")
        endif()
        target_sources(tekken3_saturn PRIVATE src/saturn/frame_timeline.c)
        target_compile_definitions(tekken3_saturn PRIVATE T3_FRAME_TIMELINE=1)
        # The Master's and the Slave's busiest code (LibSaturn saturn/pc_sample.h), two more pages.
        option(T3_PC_SAMPLE "DEBUG pages: where each CPU spends its time, sampled (with T3_FRAME_TIMELINE)" OFF)
        if(T3_PC_SAMPLE)
            target_compile_definitions(tekken3_saturn PRIVATE T3_PC_SAMPLE=1)
        endif()
        if(T3_SIM_PROFILE)
            # The full profile does not fit beside the fight: the tick-parts page uses the inclusive-only one.
            target_compile_definitions(tekken3_saturn PRIVATE T3_SIM_PROFILE_LITE=1)
        endif()
    endif()
    # The Slave skins actor 1 and then runs the deferred ticks; the Master,
    # which waited for actor 1 anyway, submits its faces.
    option(T3_MASTER_WORKER_FACES "The Master submits the worker actor's faces; the worker only skins it before its ticks" ${T3_SLAVE_SIMULATION})
    if(T3_MASTER_WORKER_FACES)
        if(NOT T3_FUSED_ACTOR_PREPARATION)
            message(FATAL_ERROR "T3_MASTER_WORKER_FACES requires T3_FUSED_ACTOR_PREPARATION=ON")
        endif()
        target_compile_definitions(tekken3_saturn PRIVATE T3_MASTER_WORKER_FACES=1)
    endif()
    # The Master projects this share of actor 1 while the Slave projects the
    # rest, so the Slave reaches its deferred ticks sooner (docs/THIRTY_IMAGE_GATE.md,
    # "Shared screen projection"). Hand variants rewrite actor 1's skin on the Slave.
    if(T3_SKIN_TO_SCREEN AND T3_MASTER_WORKER_FACES AND NOT T3_FIGHTER_HAND_VARIANTS)
        set(_t3_master_skin_default 50)
    else()
        set(_t3_master_skin_default 0)
    endif()
    set(T3_MASTER_SKIN_PERCENT "${_t3_master_skin_default}" CACHE STRING "Percent of actor 1's vertices the Master skins (0 to 90)")
    if(NOT T3_MASTER_SKIN_PERCENT MATCHES "^[0-9]+$" OR T3_MASTER_SKIN_PERCENT GREATER 90)
        message(FATAL_ERROR "T3_MASTER_SKIN_PERCENT must be between 0 and 90")
    endif()
    if(T3_MASTER_SKIN_PERCENT GREATER 0 AND T3_FIGHTER_HAND_VARIANTS)
        message(FATAL_ERROR "T3_FIGHTER_HAND_VARIANTS needs T3_MASTER_SKIN_PERCENT=0")
    endif()
    target_compile_definitions(tekken3_saturn PRIVATE T3_MASTER_SKIN_PERCENT=${T3_MASTER_SKIN_PERCENT}u)
    # Images that defer three or more ticks to the Slave give the Master this
    # share instead (empty: always T3_MASTER_SKIN_PERCENT). 100 is the default
    # with a Master share: whole fight 27.05 -> 27.50 marked, worst segment
    # 25.24 -> 25.90, no vertex differs (T3_MASTER_SKIN_CHECK). See
    # POST_VRAM_EXECUTION_TRACKER.md, N3.
    if(T3_SLAVE_SIMULATION AND T3_MASTER_SKIN_PERCENT GREATER 0)
        set(_t3_master_skin_slow_default 100)
    else()
        set(_t3_master_skin_slow_default "")
    endif()
    set(T3_MASTER_SKIN_PERCENT_SLOW "${_t3_master_skin_slow_default}" CACHE STRING "Master's share of actor 1 on images with 3+ deferred ticks (empty, or 0 to 100)")
    if(NOT T3_MASTER_SKIN_PERCENT_SLOW STREQUAL "")
        if(NOT T3_MASTER_SKIN_PERCENT_SLOW MATCHES "^[0-9]+$" OR T3_MASTER_SKIN_PERCENT_SLOW GREATER 100)
            message(FATAL_ERROR "T3_MASTER_SKIN_PERCENT_SLOW must be empty or between 0 and 100")
        endif()
        if(NOT T3_SLAVE_SIMULATION OR T3_MASTER_SKIN_PERCENT EQUAL 0)
            message(FATAL_ERROR "T3_MASTER_SKIN_PERCENT_SLOW needs Slave simulation and a Master share")
        endif()
        target_compile_definitions(tekken3_saturn PRIVATE T3_MASTER_SKIN_PERCENT_SLOW=${T3_MASTER_SKIN_PERCENT_SLOW}u)
    endif()
    # With a full Master share, an image whose actor 1 must be built whole (the
    # original projection) is the Master's alone, not the Slave's: the Slave's
    # ticks bound the image (docs/FRAME_TIMELINE_CONSOLE.md).
    option(T3_MASTER_WHOLE_ACTOR "The Master prepares a whole-mesh actor 1 when its share is 100%" ON)
    if(T3_MASTER_WHOLE_ACTOR AND T3_SKIN_TO_SCREEN)
        target_compile_definitions(tekken3_saturn PRIVATE T3_MASTER_WHOLE_ACTOR=1)
    endif()
    # A Low WRAM line fill costs about 8 times a High one on the console, and Low traffic stalls the other CPU
    # (docs/REAL_HARDWARE.md, "Results on the SAROO"). The fight's busiest small Low buffers (clip joints, VDP2
    # tables, paint order, fused-actor context; 15,120 B) trade places with High data the fight barely touches
    # (branch filter words, mixed-OT face slots; 14,804 B). Counts: scripts/ymir_bus_report.py.
    option(T3_HIGH_WORK_BUFFERS "Keep the fight's busiest small work buffers in High WRAM" ON)
    if(T3_HIGH_WORK_BUFFERS)
        target_compile_definitions(tekken3_saturn PRIVATE T3_HIGH_WORK_BUFFERS=1)
    endif()
    option(T3_MASTER_SKIN_CHECK "Diagnostic: re-project actor 1 on the Master after a split image and count differing vertices" OFF)
    if(T3_MASTER_SKIN_CHECK)
        if(NOT T3_SKIN_TO_SCREEN OR T3_MASTER_SKIN_PERCENT EQUAL 0)
            message(FATAL_ERROR "T3_MASTER_SKIN_CHECK needs screen skinning and a Master share")
        endif()
        target_compile_definitions(tekken3_saturn PRIVATE T3_MASTER_SKIN_CHECK=1)
    endif()
    if(T3_FUSED_ACTOR_PREPARATION AND T3_VDP2_FLOOR AND
       T3_LOCAL_CHARACTER_ARC AND T3_LOCAL_DIVMOT)
        set(_t3_branch_default ON)
    endif()
    option(T3_BRANCH_INPUT_FILTER "Skip branch rows whose current-input condition is provably impossible" ${_t3_branch_default})
    if(T3_BRANCH_INPUT_FILTER)
        if(NOT T3_LOCAL_DIVMOT)
            message(FATAL_ERROR "Branch input filtering requires a private DIVMOT bank")
        endif()
        target_compile_definitions(tekken3_fight PRIVATE T3_BRANCH_INPUT_FILTER=1)
        target_compile_definitions(tekken3_saturn PRIVATE T3_BRANCH_INPUT_FILTER=1)
    endif()
    option(T3_STAGE_HUD "Show completed frame stage timings in the diagnostic HUD" OFF)
    if(T3_STAGE_HUD)
        if(NOT T3_PERF_SAMPLES)
            message(FATAL_ERROR "T3_STAGE_HUD requires T3_PERF_SAMPLES=ON")
        endif()
        target_compile_definitions(tekken3_saturn PRIVATE T3_STAGE_HUD=1)
    endif()
    option(T3_NATIVE_WAIT_PROBE "Show native VDP1 submission wait timing in the diagnostic HUD" OFF)
    if(T3_NATIVE_WAIT_PROBE)
        target_compile_definitions(tekken3_saturn PRIVATE T3_NATIVE_WAIT_PROBE=1)
        option(T3_NATIVE_WAIT_PROBE_SILENT "Collect native wait counters without drawing the diagnostic HUD" OFF)
        if(T3_NATIVE_WAIT_PROBE_SILENT)
            target_compile_definitions(tekken3_saturn PRIVATE T3_NATIVE_WAIT_PROBE_SILENT=1)
        endif()
    endif()
    option(T3_SLAVE_FRT_PROBE "Keep Slave tick, preparation and stage FRT totals in Low WRAM for a Mednafen save state" OFF)
    if(T3_SLAVE_FRT_PROBE)
        target_compile_definitions(tekken3_saturn PRIVATE T3_SLAVE_FRT_PROBE=1)
    endif()
    option(T3_AI_RING "Keep the slowest AiUpdate calls and a slow histogram for a Mednafen save state" OFF)
    if(T3_AI_RING)
        target_compile_definitions(tekken3_saturn PRIVATE T3_AI_RING=1)
    endif()
    option(T3_AI_TRACE "Keep the bus reads of the worst AiUpdate for a Mednafen save state" OFF)
    if(T3_AI_TRACE)
        target_compile_definitions(tekken3_saturn PRIVATE T3_AI_TRACE=1)
    endif()
    option(T3_STAGE_OWNER_PROBE "Keep per-deferred-tick stage claimant and duration counters for a Mednafen save state" OFF)
    if(T3_STAGE_OWNER_PROBE)
        target_compile_definitions(tekken3_saturn PRIVATE T3_STAGE_OWNER_PROBE=1)
    endif()
    option(T3_STAGE_SPLIT_PROBE "Keep per-component stage preparation FRT totals for a Mednafen save state" OFF)
    if(T3_STAGE_SPLIT_PROBE)
        target_compile_definitions(tekken3_saturn PRIVATE T3_STAGE_SPLIT_PROBE=1)
        # stage_backdrop.c (the panorama fit/interpolation split) lives in the
        # fight library, so the probe must reach that target too.
        target_compile_definitions(tekken3_fight PRIVATE T3_STAGE_SPLIT_PROBE=1)
    endif()
    # W4.2 prototype: the Master only builds the stage when at least this many
    # ticks were deferred to the Slave. 0 or 1 keeps the current first-come rule.
    set(T3_STAGE_MASTER_MIN_DEFERRED "0" CACHE STRING "Leave the stage to the Slave below this deferred-tick count")
    if(NOT T3_STAGE_MASTER_MIN_DEFERRED MATCHES "^[0-6]$")
        message(FATAL_ERROR "T3_STAGE_MASTER_MIN_DEFERRED must be 0..6")
    endif()
    target_compile_definitions(tekken3_saturn PRIVATE T3_STAGE_MASTER_MIN_DEFERRED=${T3_STAGE_MASTER_MIN_DEFERRED})
    # At or below this many deferred ticks the Slave leaves the stage to the
    # Master (0 disables). 6 is every image: the Slave is the bottleneck now and
    # the Master waits ~34 ms per image (trip 6: 16.9 against 16.0 images/s).
    # W4.2 rejected the policy in November, when the Master was the bottleneck.
    set(T3_STAGE_SLAVE_SKIP_DEFERRED "6" CACHE STRING "The Slave leaves the stage below or at this deferred-tick count")
    if(NOT T3_STAGE_SLAVE_SKIP_DEFERRED MATCHES "^[0-6]$")
        message(FATAL_ERROR "T3_STAGE_SLAVE_SKIP_DEFERRED must be 0..6")
    endif()
    target_compile_definitions(tekken3_saturn PRIVATE T3_STAGE_SLAVE_SKIP_DEFERRED=${T3_STAGE_SLAVE_SKIP_DEFERRED})
    option(T3_NATIVE_PHASE_PROBE "Show per-actor fused preparation timings in the diagnostic HUD" OFF)
    if(T3_NATIVE_PHASE_PROBE)
        if(NOT T3_FUSED_ACTOR_PREPARATION)
            message(FATAL_ERROR "T3_NATIVE_PHASE_PROBE requires T3_FUSED_ACTOR_PREPARATION=ON")
        endif()
        if(T3_NATIVE_WAIT_PROBE OR T3_STAGE_HUD)
            message(FATAL_ERROR "T3_NATIVE_PHASE_PROBE needs its own diagnostic HUD column")
        endif()
        target_compile_definitions(tekken3_saturn PRIVATE T3_NATIVE_PHASE_PROBE=1)
        option(T3_NATIVE_PHASE_PROBE_SILENT "Collect per-actor phase sums without drawing the diagnostic HUD" OFF)
        if(T3_NATIVE_PHASE_PROBE_SILENT)
            target_compile_definitions(tekken3_saturn PRIVATE T3_NATIVE_PHASE_PROBE_SILENT=1)
        endif()
    endif()
    option(T3_MEMORY_PROBE "Time loads, stores, MAC and divides at boot (g_t3_memory_probe)" OFF)
    if(T3_MEMORY_PROBE)
        target_sources(tekken3_saturn PRIVATE src/saturn/memory_probe.c)
        target_compile_definitions(tekken3_saturn PRIVATE T3_MEMORY_PROBE=1)
    endif()
    option(T3_HIGH_SORT_KEYS "Experiment with scene painter keys and order in High WRAM" OFF)
    if(T3_HIGH_SORT_KEYS)
        target_compile_definitions(tekken3_saturn PRIVATE T3_HIGH_SORT_KEYS=1)
    endif()
    if(T3_CPU_DIAGNOSTICS)
        target_compile_definitions(tekken3_saturn PRIVATE T3_CPU_DIAGNOSTICS=1)
    endif()
    if(T3_FRAME_ON_SUBMIT)
        target_compile_definitions(tekken3_saturn PRIVATE T3_FRAME_ON_SUBMIT=1)
    endif()
    set(_t3_pose_cache_default "0")
    if(T3_ENABLE_PSX_OWNED_MATCH)
        set(_t3_pose_cache_default "256")
    endif()
    set(T3_LOCAL_POSE_CACHE_ENTRIES "${_t3_pose_cache_default}" CACHE STRING "Bounded sample and local FK/IK cache; 0 disables")
    if(NOT T3_LOCAL_POSE_CACHE_ENTRIES MATCHES "^(0|2|4|8|32|64|96|128|256)$")
        message(FATAL_ERROR "T3_LOCAL_POSE_CACHE_ENTRIES must be 0, 2, 4, 8, 32, 64, 96, 128 or 256")
    endif()
    if(T3_LOCAL_POSE_CACHE_ENTRIES GREATER 0 AND NOT T3_ENABLE_PSX_OWNED_MATCH)
        message(FATAL_ERROR "Local FK/IK reuse requires T3_ENABLE_PSX_OWNED_MATCH")
    endif()
    target_compile_definitions(tekken3_saturn PRIVATE
        T3_LOCAL_POSE_CACHE_ENTRIES=${T3_LOCAL_POSE_CACHE_ENTRIES})
    option(T3_ENABLE_PSX_COMBAT "Experimental bounded original damage and reactions" OFF)
    option(T3_CAPTURE_INPUT_TAPE "Record private tick-indexed simulation inputs in Low WRAM" OFF)
    set(T3_LOCAL_INPUT_TAPE "" CACHE FILEPATH "Private captured simulation inputs for a demonstration CD")
    set(T3_LOCAL_REFERENCE_REPLAY "" CACHE PATH "Private passing host/original export for an instrumented Saturn oracle")
    option(T3_REFERENCE_TRACE_HIGH "Store private reference digests in High WRAM" OFF)
    option(T3_REFERENCE_DEBUG_VALUES "Capture first reference tick's raw values in Low WRAM" OFF)
    set(T3_REFERENCE_DEBUG_TICK "0" CACHE STRING "Zero-based reference tick for raw diagnostic values")
    if(T3_LOCAL_REFERENCE_REPLAY)
        # Per-tick observation is ~13 KiB. Keep SHA fast in size-optimized
        # diagnostics so hashing does not exhaust the worker's FRC deadline.
        set_source_files_properties(src/game/sha256.c PROPERTIES COMPILE_OPTIONS "-O3")
    endif()
    if(T3_LOCAL_REFERENCE_REPLAY)
        if(NOT T3_ENABLE_PSX_COMBAT OR T3_CAPTURE_INPUT_TAPE OR T3_LOCAL_INPUT_TAPE OR T3_RENDER_BENCH_TICK GREATER 0)
            message(FATAL_ERROR "Reference replay requires live original combat and its own external input fixture")
        endif()
        set(_t3_reference "${CMAKE_BINARY_DIR}/generated/private_reference/t3_reference_fixture.h")
        set(_t3_reference_views "")
        if(EXISTS "${T3_LOCAL_REFERENCE_REPLAY}/views.bin")
            set(_t3_reference_views "${T3_LOCAL_REFERENCE_REPLAY}/views.bin")
        endif()
        add_custom_command(OUTPUT "${_t3_reference}"
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/build_reference_replay.py"
                "${T3_LOCAL_REFERENCE_REPLAY}" "${_t3_reference}"
            DEPENDS "${CMAKE_SOURCE_DIR}/scripts/build_reference_replay.py"
                "${T3_LOCAL_REFERENCE_REPLAY}/manifest.json"
                "${T3_LOCAL_REFERENCE_REPLAY}/inputs.tsv" "${T3_LOCAL_REFERENCE_REPLAY}/seed.ranges"
                "${T3_LOCAL_REFERENCE_REPLAY}/seed-addresses.json" "${T3_LOCAL_REFERENCE_REPLAY}/expected.sha256"
                ${_t3_reference_views}
                "${CMAKE_SOURCE_DIR}/tools/psx_match_reference.inc"
                "${CMAKE_SOURCE_DIR}/tools/psx_ground_eval_fields.h"
                "${CMAKE_SOURCE_DIR}/tools/psx_round_flow_eval_fields.h"
                "${CMAKE_SOURCE_DIR}/tools/psx_owned_reference.inc"
            VERBATIM)
        target_sources(tekken3_saturn PRIVATE "${_t3_reference}")
        target_include_directories(tekken3_saturn PRIVATE "${CMAKE_BINARY_DIR}/generated/private_reference" "${CMAKE_SOURCE_DIR}/tools")
        target_compile_definitions(tekken3_saturn PRIVATE T3_REFERENCE_REPLAY=1)
        if(T3_REFERENCE_TRACE_HIGH)
            target_compile_definitions(tekken3_saturn PRIVATE T3_REFERENCE_TRACE_HIGH=1)
        endif()
        if(T3_REFERENCE_DEBUG_VALUES)
            target_compile_definitions(tekken3_saturn PRIVATE T3_REFERENCE_DEBUG_VALUES=1
                T3_REFERENCE_DEBUG_TICK=${T3_REFERENCE_DEBUG_TICK})
        endif()
    endif()
    if(T3_CAPTURE_INPUT_TAPE OR T3_LOCAL_INPUT_TAPE)
        if(NOT T3_ENABLE_PSX_COMBAT)
            message(FATAL_ERROR "Input fixture requires original combat mode")
        endif()
        target_sources(tekken3_saturn PRIVATE src/saturn/input_tape.c)
        if(T3_CAPTURE_INPUT_TAPE)
            target_compile_definitions(tekken3_saturn PRIVATE T3_CAPTURE_INPUT_TAPE=1)
        endif()
        if(T3_LOCAL_INPUT_TAPE)
            set(_t3_tape "${CMAKE_BINARY_DIR}/generated/private_input/t3_private_input_tape.h")
            add_custom_command(OUTPUT "${_t3_tape}"
                COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/scripts/build_input_tape.py"
                    "${T3_LOCAL_INPUT_TAPE}" "${_t3_tape}"
                DEPENDS "${T3_LOCAL_INPUT_TAPE}" "${CMAKE_CURRENT_SOURCE_DIR}/scripts/build_input_tape.py")
            target_sources(tekken3_saturn PRIVATE "${_t3_tape}")
            target_include_directories(tekken3_saturn PRIVATE "${CMAKE_BINARY_DIR}/generated/private_input")
            target_compile_definitions(tekken3_saturn PRIVATE T3_REPLAY_INPUT_TAPE=1)
        endif()
    endif()

    if(T3_ENABLE_PSX_COMBAT)
        if(NOT T3_ENABLE_PSX_OWNED_MATCH OR NOT T3_LOCAL_PSX_REACTIONS)
            message(FATAL_ERROR "Original combat requires owned state and private reaction records")
        endif()
        target_compile_definitions(tekken3_saturn PRIVATE T3_ENABLE_PSX_COMBAT=1)
    endif()
    option(T3_PSX_CAMERA "Original fight camera from private tables (T3_LOCAL_CAMERA_BANK)" ON)
    option(T3_ORIGINAL_FIGHTER_PROJECTION "Experimental: submit original projected fighter vertices" ON)
    option(T3_OVERLAY_RESERVATION_SELFTEST "Diagnostic: fill the world command quota before entering HUD overlay" OFF)
    if(T3_OVERLAY_RESERVATION_SELFTEST)
        target_compile_definitions(tekken3_saturn PRIVATE T3_OVERLAY_RESERVATION_SELFTEST=1)
    endif()
    option(T3_VDP1_COVERAGE_PROBE "Diagnostic: capture known textured VDP1 quadrilaterals" OFF)
    option(T3_VDP1_COVERAGE_RECTS "Diagnostic: coverage probe with axis-aligned sizes" OFF)
    option(T3_VDP1_COVERAGE_MAPPING "Diagnostic: capture encoded UV samples at reduced sizes" OFF)
    option(T3_VDP1_COVERAGE_QUADS "Diagnostic: capture encoded UV samples on distorted quads" OFF)
    option(T3_VDP1_COVERAGE_BINARY "Diagnostic: draw transparent pattern in quad probe" OFF)
    option(T3_VDP1_COVERAGE_SMALL "Diagnostic: capture small rotated triangle samples" OFF)
    option(T3_VDP1_COVERAGE_SMALL_NEW "Diagnostic: capture additional rotated triangles" OFF)
    if(T3_VDP1_COVERAGE_SMALL_NEW)
        if(NOT T3_VDP1_COVERAGE_SMALL)
            message(FATAL_ERROR "T3_VDP1_COVERAGE_SMALL_NEW requires small triangle probe")
        endif()
        target_compile_definitions(tekken3_saturn PRIVATE T3_VDP1_COVERAGE_SMALL_NEW=1)
    endif()
    option(T3_VDP1_COVERAGE_PLANES "Diagnostic: capture transparent texture planes on one distorted quad" OFF)
    option(T3_VDP1_COVERAGE_PLANES_TRIANGLE "Diagnostic: use a rotated triangle for transparent texture planes" OFF)
    if(T3_VDP1_COVERAGE_PLANES_TRIANGLE)
        if(NOT T3_VDP1_COVERAGE_PLANES)
            message(FATAL_ERROR "T3_VDP1_COVERAGE_PLANES_TRIANGLE requires texture planes probe")
        endif()
        target_compile_definitions(tekken3_saturn PRIVATE T3_VDP1_COVERAGE_PLANES_TRIANGLE=1)
    endif()
    if(T3_VDP1_COVERAGE_PLANES)
        if(NOT T3_VDP1_COVERAGE_PROBE OR T3_VDP1_COVERAGE_QUADS OR T3_VDP1_COVERAGE_MAPPING OR T3_VDP1_COVERAGE_RECTS OR T3_VDP1_COVERAGE_TRIS)
            message(FATAL_ERROR "T3_VDP1_COVERAGE_PLANES requires an otherwise unselected coverage probe")
        endif()
        target_compile_definitions(tekken3_saturn PRIVATE T3_VDP1_COVERAGE_PLANES=1)
    endif()
    if(T3_VDP1_COVERAGE_SMALL)
        if(NOT T3_VDP1_COVERAGE_QUADS OR T3_VDP1_COVERAGE_BINARY)
            message(FATAL_ERROR "T3_VDP1_COVERAGE_SMALL requires encoded-UV quad probe")
        endif()
        target_compile_definitions(tekken3_saturn PRIVATE T3_VDP1_COVERAGE_SMALL=1)
    endif()
    if(T3_VDP1_COVERAGE_BINARY)
        if(NOT T3_VDP1_COVERAGE_QUADS)
            message(FATAL_ERROR "T3_VDP1_COVERAGE_BINARY requires quad coverage probe")
        endif()
        target_compile_definitions(tekken3_saturn PRIVATE T3_VDP1_COVERAGE_BINARY=1)
    endif()
    option(T3_VDP1_COVERAGE_TRIS "Diagnostic: capture encoded UV samples on triangles" OFF)
    if(T3_VDP1_COVERAGE_TRIS)
        if(NOT T3_VDP1_COVERAGE_PROBE OR T3_VDP1_COVERAGE_MAPPING OR T3_VDP1_COVERAGE_RECTS OR T3_VDP1_COVERAGE_QUADS)
            message(FATAL_ERROR "T3_VDP1_COVERAGE_TRIS requires an otherwise unselected coverage probe")
        endif()
        target_compile_definitions(tekken3_saturn PRIVATE T3_VDP1_COVERAGE_TRIS=1)
    endif()
    if(T3_VDP1_COVERAGE_QUADS)
        if(NOT T3_VDP1_COVERAGE_PROBE OR T3_VDP1_COVERAGE_MAPPING OR T3_VDP1_COVERAGE_RECTS)
            message(FATAL_ERROR "T3_VDP1_COVERAGE_QUADS requires the coverage probe without other layouts")
        endif()
        target_compile_definitions(tekken3_saturn PRIVATE T3_VDP1_COVERAGE_QUADS=1)
    endif()
    if(T3_VDP1_COVERAGE_MAPPING)
        if(NOT T3_VDP1_COVERAGE_PROBE OR T3_VDP1_COVERAGE_RECTS)
            message(FATAL_ERROR "T3_VDP1_COVERAGE_MAPPING requires the coverage probe without rectangle mode")
        endif()
        target_compile_definitions(tekken3_saturn PRIVATE T3_VDP1_COVERAGE_MAPPING=1)
    endif()
    if(T3_VDP1_COVERAGE_RECTS)
        if(NOT T3_VDP1_COVERAGE_PROBE)
            message(FATAL_ERROR "T3_VDP1_COVERAGE_RECTS requires T3_VDP1_COVERAGE_PROBE")
        endif()
        target_compile_definitions(tekken3_saturn PRIVATE T3_VDP1_COVERAGE_RECTS=1)
    endif()
    if(T3_VDP1_COVERAGE_PROBE)
        target_sources(tekken3_saturn PRIVATE src/saturn/coverage_probe.c)
        target_compile_definitions(tekken3_saturn PRIVATE T3_VDP1_COVERAGE_PROBE=1)
    endif()
    option(T3_SOUND_RAND_LOG "Diagnostic: log frame counter and source line of each fighter-sound random draw" OFF)
    if(T3_SOUND_RAND_LOG)
        target_compile_definitions(tekken3_fight PRIVATE T3_SOUND_RAND_LOG=1)
    endif()
    option(T3_FLIPBOOK_PROBE "Diagnostic: mirror the flipbook ring's last spawn and records (g_t3_flip_diag)" OFF)
    if(T3_FLIPBOOK_PROBE)
        target_compile_definitions(tekken3_saturn PRIVATE T3_FLIPBOOK_PROBE=1)
    endif()
    option(T3_POWER_PROBE "Diagnostic: record both fighters' power timers per tick 3495..3549 (g_t3_power_probe)" OFF)
    if(T3_POWER_PROBE)
        target_compile_definitions(tekken3_saturn PRIVATE T3_POWER_PROBE=1)
    endif()
    option(T3_PARTICLE_CLUT_HIST "Diagnostic: histogram of the visible sprites' palette ids (g_t3_clut_hist)" OFF)
    if(T3_PARTICLE_CLUT_HIST)
        target_compile_definitions(tekken3_saturn PRIVATE T3_PARTICLE_CLUT_HIST=1)
    endif()
    option(T3_PARTICLE_BOX_FILTER "Experiment: area-average a spark's texels when it is drawn smaller than its pattern" OFF)
    if(T3_PARTICLE_BOX_FILTER)
        target_compile_definitions(tekken3_fight PRIVATE T3_PARTICLE_BOX_FILTER=1)
    endif()
    option(T3_RAND_PROBE "Diagnostic: record the shared random state per tick 3490..3545 (g_t3_rand_probe)" OFF)
    if(T3_RAND_PROBE)
        target_compile_definitions(tekken3_saturn PRIVATE T3_RAND_PROBE=1)
    endif()
    set(T3_RAND_OVERRIDE_TICK "" CACHE STRING "Diagnostic: tick at which the shared random state is replaced (PS1 comparison)")
    set(T3_RAND_OVERRIDE_VALUE "0" CACHE STRING "Diagnostic: the replacement random state")
    if(NOT T3_RAND_OVERRIDE_TICK STREQUAL "")
        target_compile_definitions(tekken3_saturn PRIVATE T3_RAND_OVERRIDE_TICK=${T3_RAND_OVERRIDE_TICK}u T3_RAND_OVERRIDE_VALUE=${T3_RAND_OVERRIDE_VALUE}u)
    endif()
    set(T3_PARTICLE_CLUT_FLIP "0" CACHE STRING "Diagnostic: added to the frame counter that picks a spark's palette buffer (colour comparison with the PS1)")
    target_compile_definitions(tekken3_saturn PRIVATE T3_PARTICLE_CLUT_FLIP=${T3_PARTICLE_CLUT_FLIP}u)
    set(T3_FRAME_COUNTER_BIAS "0" CACHE STRING "Added to the original frame counter the owned match is given (0 for the reference replays; a PS1 comparison sets the session's parity)")
    target_compile_definitions(tekken3_saturn PRIVATE T3_FRAME_COUNTER_BIAS=${T3_FRAME_COUNTER_BIAS}u)
    set(T3_START_SEED "1" CACHE STRING "srand seed of the owned match's first frame (1 reproduces the reference replays; a PS1 comparison sets the original session's value)")
    target_compile_definitions(tekken3_saturn PRIVATE T3_START_SEED=${T3_START_SEED}u)
    set(T3_VIEWPORT_SIGN "2" CACHE STRING "Experiment: SDK camera's vertical centre shift in screen rows")
    set(T3_VIEWPORT_DX "6" CACHE STRING "Experiment: SDK camera's horizontal centre shift in screen pixels")
    target_compile_definitions(tekken3_saturn PRIVATE T3_VIEWPORT_SIGN=${T3_VIEWPORT_SIGN} T3_VIEWPORT_DX=${T3_VIEWPORT_DX})
    option(T3_PARTICLE_DROP_SELFTEST "Diagnostic: take the unsupported-face cell drop on every 40th cell visit" OFF)
    if(T3_PARTICLE_DROP_SELFTEST)
        target_compile_definitions(tekken3_saturn PRIVATE T3_PARTICLE_DROP_SELFTEST=1)
    endif()
    option(T3_FLIPBOOK_BURST "Enable VDP2 sprite colour-calc add for the hit flipbook burst" OFF)
    if(T3_FLIPBOOK_BURST)
        if(NOT T3_PARTICLE_PREPARE)
            message(FATAL_ERROR "T3_FLIPBOOK_BURST requires T3_PARTICLE_PREPARE")
        endif()
        add_custom_command(OUTPUT "${_t3_particle_gen}/FLIPBOOK.BIN"
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/extract_psx_flipbook.py"
                --exe "${T3_LOCAL_HUD_EXE}" --out "${_t3_particle_gen}"
            DEPENDS "${CMAKE_SOURCE_DIR}/scripts/extract_psx_flipbook.py"
                "${CMAKE_SOURCE_DIR}/scripts/extract_psx_hud.py"
                "${CMAKE_SOURCE_DIR}/third_party/Tekken3Remake/tools/research/system_textures.py"
                "${T3_LOCAL_HUD_EXE}" VERBATIM)
        # The pool's fire, smoke, cloud and gas flipbooks (effect page 1), drawn through the same path
        add_custom_command(OUTPUT "${_t3_particle_gen}/FIRE.BIN"
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/extract_psx_fire_flipbook.py"
                --exe "${T3_LOCAL_HUD_EXE}" --out "${_t3_particle_gen}"
            DEPENDS "${CMAKE_SOURCE_DIR}/scripts/extract_psx_fire_flipbook.py"
                "${CMAKE_SOURCE_DIR}/scripts/extract_psx_hud.py"
                "${CMAKE_SOURCE_DIR}/third_party/Tekken3Remake/tools/research/system_textures.py"
                "${T3_LOCAL_HUD_EXE}" VERBATIM)
        list(APPEND _t3_stage_disc_files "${_t3_particle_gen}/FIRE.BIN")
        target_sources(tekken3_saturn PRIVATE "${_t3_particle_gen}/FIRE.BIN")
        if(NOT T3_LOCAL_HUD_ACTOR0_ARC OR NOT T3_LOCAL_HUD_ACTOR1_ARC)
            message(FATAL_ERROR "T3_FLIPBOOK_BURST requires T3_LOCAL_HUD_ACTOR0_ARC and T3_LOCAL_HUD_ACTOR1_ARC")
        endif()
        if(NOT T3_FIGHTER_PACKS)
            foreach(_t3_fb_slot 0 1)
                add_custom_command(OUTPUT "${_t3_particle_gen}/FLIPC${_t3_fb_slot}.BIN"
                    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/extract_psx_char_flipbook.py"
                        --arc "${T3_LOCAL_HUD_ACTOR${_t3_fb_slot}_ARC}" --out "${_t3_particle_gen}/FLIPC${_t3_fb_slot}.BIN"
                    DEPENDS "${CMAKE_SOURCE_DIR}/scripts/extract_psx_char_flipbook.py"
                        "${T3_LOCAL_HUD_ACTOR${_t3_fb_slot}_ARC}" VERBATIM)
                target_sources(tekken3_saturn PRIVATE "${_t3_particle_gen}/FLIPC${_t3_fb_slot}.BIN")
                list(APPEND _t3_stage_disc_files "${_t3_particle_gen}/FLIPC${_t3_fb_slot}.BIN")
            endforeach()
        endif()
        target_sources(tekken3_saturn PRIVATE src/saturn/flipbook_burst.c "${_t3_particle_gen}/FLIPBOOK.BIN")
        list(APPEND _t3_stage_disc_files "${_t3_particle_gen}/FLIPBOOK.BIN")
        target_compile_definitions(tekken3_saturn PRIVATE T3_FLIPBOOK_BURST=1)
    endif()
    option(T3_PARTICLE_COMPOSE_CHECK "Diagnostic: compose each effect image with and without the face filter and compare" OFF)
    if(T3_PARTICLE_COMPOSE_CHECK)
        target_compile_definitions(tekken3_saturn PRIVATE T3_PARTICLE_COMPOSE_CHECK=1)
    endif()
    option(T3_PARTICLE_CELL_CHECK "Diagnostic: verify the cell-indexed face walk against the full list scan" OFF)
    if(T3_PARTICLE_CELL_CHECK)
        target_compile_definitions(tekken3_saturn PRIVATE T3_PARTICLE_CELL_CHECK=1)
    endif()
    option(T3_PARTICLE_SPRAY_SELFTEST "Diagnostic: spawn the original spray at the defender every 90 ticks" OFF)
    if(T3_PARTICLE_SPRAY_SELFTEST)
        target_compile_definitions(tekken3_saturn PRIVATE T3_PARTICLE_SPRAY_SELFTEST=1)
    endif()
    option(T3_PARTICLE_GATED_PROJECTION "Experimental: use the original fighter projection only in images with live effects" OFF)
    if(T3_PARTICLE_GATED_PROJECTION)
        if(NOT T3_ORIGINAL_FIGHTER_PROJECTION OR NOT T3_PARTICLE_IMAGE_SNAPSHOT)
            message(FATAL_ERROR "T3_PARTICLE_GATED_PROJECTION requires original projection and the particle image snapshot")
        endif()
        target_compile_definitions(tekken3_saturn PRIVATE T3_PARTICLE_GATED_PROJECTION=1)
    endif()
    option(T3_ORIGINAL_FIGHTER_OT "Experimental: use original fighter face visibility and OT buckets" ON)
    option(T3_FACE_COVERAGE_CENSUS "Diagnostic: count supported fighter screen-face shapes" OFF)
    if(T3_FACE_COVERAGE_CENSUS)
        if(NOT T3_ORIGINAL_FIGHTER_OT)
            message(FATAL_ERROR "T3_FACE_COVERAGE_CENSUS requires original fighter OT")
        endif()
        target_compile_definitions(tekken3_saturn PRIVATE T3_FACE_COVERAGE_CENSUS=1)
    endif()
    # The compacted entry list and the outcode reject are the default with the
    # ordered mask (W3, POST_VRAM_EXECUTION_TRACKER.md): both keep the same faces
    # and pixels, checked by the *_CHECK diagnostics below.
    option(T3_MIXED_OT_LIVE_ENTRIES "Sort only the live fighter faces in the mixed OT" ${T3_PARTICLE_ORDERED_MASK_PROBE})
    if(T3_MIXED_OT_LIVE_ENTRIES)
        if(NOT T3_PARTICLE_ORDERED_MASK_PROBE)
            message(FATAL_ERROR "T3_MIXED_OT_LIVE_ENTRIES requires the ordered particle mask probe")
        endif()
        target_compile_definitions(tekken3_saturn PRIVATE T3_MIXED_OT_LIVE_ENTRIES=1)
    endif()
    option(T3_MIXED_OT_OUTCODES "Reject mixed-OT faces by per-vertex outcodes before the coverage test" ${T3_PARTICLE_ORDERED_MASK_PROBE})
    if(T3_MIXED_OT_OUTCODES)
        if(NOT T3_PARTICLE_ORDERED_MASK_PROBE)
            message(FATAL_ERROR "T3_MIXED_OT_OUTCODES requires the ordered particle mask probe")
        endif()
        target_compile_definitions(tekken3_saturn PRIVATE T3_MIXED_OT_OUTCODES=1)
    endif()
    option(T3_MIXED_OT_OUTCODES_CHECK "Diagnostic: run the full coverage test on the faces the outcodes reject and count disagreements" OFF)
    if(T3_MIXED_OT_OUTCODES_CHECK)
        if(NOT T3_MIXED_OT_OUTCODES)
            message(FATAL_ERROR "T3_MIXED_OT_OUTCODES_CHECK requires T3_MIXED_OT_OUTCODES")
        endif()
        target_compile_definitions(tekken3_saturn PRIVATE T3_MIXED_OT_OUTCODES_CHECK=1)
    endif()
    option(T3_MIXED_OT_LIVE_ENTRIES_CHECK "Diagnostic: compose each effect image with the full and the compacted entry list and compare the published cells" OFF)
    if(T3_MIXED_OT_LIVE_ENTRIES_CHECK)
        if(NOT T3_MIXED_OT_LIVE_ENTRIES)
            message(FATAL_ERROR "T3_MIXED_OT_LIVE_ENTRIES_CHECK requires T3_MIXED_OT_LIVE_ENTRIES")
        endif()
        if(T3_PARTICLE_COMPOSE_CHECK)
            message(FATAL_ERROR "T3_MIXED_OT_LIVE_ENTRIES_CHECK and T3_PARTICLE_COMPOSE_CHECK are exclusive")
        endif()
        target_compile_definitions(tekken3_saturn PRIVATE T3_MIXED_OT_LIVE_ENTRIES_CHECK=1)
    endif()
    option(T3_MIXED_OT_DIAGNOSTIC "Diagnostic: prepare combined fighter/particle ordering" OFF)
    option(T3_PARTICLE_TICK_AUDIT "Diagnostic: retain first visible particle image ticks" OFF)
    if(T3_PARTICLE_TICK_AUDIT)
        if(NOT T3_PARTICLE_PREPARE)
            message(FATAL_ERROR "T3_PARTICLE_TICK_AUDIT requires particle preparation")
        endif()
        target_compile_definitions(tekken3_saturn PRIVATE T3_PARTICLE_TICK_AUDIT=1)
    endif()
    if(T3_MIXED_OT_DIAGNOSTIC)
        if(NOT T3_ORIGINAL_FIGHTER_OT OR NOT T3_PARTICLE_PREPARE)
            message(FATAL_ERROR "T3_MIXED_OT_DIAGNOSTIC requires original fighter OT and particle preparation")
        endif()
        target_compile_definitions(tekken3_saturn PRIVATE T3_MIXED_OT_DIAGNOSTIC=1)
    endif()
    option(T3_EFFECT_RING "Keep the per-image costs of the worst 32 hit-particle images for a save state" OFF)
    if(T3_EFFECT_RING)
        if(NOT T3_MIXED_OT_DIAGNOSTIC OR NOT T3_PARTICLE_PREPARE)
            message(FATAL_ERROR "T3_EFFECT_RING requires the mixed OT and the particle prepare path")
        endif()
        target_compile_definitions(tekken3_saturn PRIVATE T3_EFFECT_RING=1)
    endif()
    option(T3_PARTICLE_ORDERED_MASK_PROBE "Diagnostic: compose particles and supported fighter masks in mixed OT order" OFF)
    set(T3_PARTICLE_CELLS "80" CACHE STRING "Cells per particle surface (each costs 260 bytes of Low WRAM)")
    if(NOT T3_PARTICLE_CELLS MATCHES "^[1-9][0-9]*$" OR T3_PARTICLE_CELLS GREATER 80)
        message(FATAL_ERROR "T3_PARTICLE_CELLS must be 1..80")
    endif()
    if(T3_PARTICLE_ORDERED_MASK_PROBE)
        if(NOT T3_PARTICLE_MULTI_PROBE OR NOT T3_MIXED_OT_DIAGNOSTIC)
            message(FATAL_ERROR "T3_PARTICLE_ORDERED_MASK_PROBE requires multi-particle probe and mixed OT")
        endif()
        target_compile_definitions(tekken3_saturn PRIVATE T3_PARTICLE_ORDERED_MASK_PROBE=1)
        target_compile_definitions(tekken3_fight PRIVATE T3_PARTICLE_ORDERED_MASK_PROBE=1 T3_PARTICLE_CELLS=${T3_PARTICLE_CELLS})
        target_compile_definitions(tekken3_saturn PRIVATE T3_PARTICLE_CELLS=${T3_PARTICLE_CELLS})
    endif()
    option(T3_PARTICLE_GENERAL_MASK_PROBE "Diagnostic: allow bounded arbitrary-direction face masks" OFF)
    if(T3_PARTICLE_GENERAL_MASK_PROBE)
        if(NOT T3_PARTICLE_ORDERED_MASK_PROBE)
            message(FATAL_ERROR "T3_PARTICLE_GENERAL_MASK_PROBE requires ordered particle mask probe")
        endif()
        target_compile_definitions(tekken3_saturn PRIVATE T3_PARTICLE_GENERAL_MASK_PROBE=1)
    endif()
    option(T3_PARTICLE_MASK_TIMING "Diagnostic: measure general face masks using the SH-2 timer" OFF)
    option(T3_GENERAL_MASK_NO_LINE_CLIP "Diagnostic: disable general mask line rejection" OFF)
    option(T3_STAGE_NO_VIEWPORT_SHIFT "Diagnostic: disable original fighter horizontal stage shift" OFF)
    option(T3_STAGE_ORIGINAL_VERTICAL_PROBE "Experimental: map stage to the original visible vertical viewport" OFF)
    option(T3_STAGE_FORCE_SLAVE_PROBE "Diagnostic: force stage preparation onto the Slave" OFF)
    option(T3_STAGE_STACK_PROBE "Diagnostic: sample Slave stack pointers in stage preparation" OFF)
    if(T3_STAGE_STACK_PROBE)
        if(NOT T3_STAGE_FORCE_SLAVE_PROBE)
            message(FATAL_ERROR "T3_STAGE_STACK_PROBE requires the forced Slave stage probe")
        endif()
        target_compile_definitions(tekken3_saturn PRIVATE T3_STAGE_STACK_PROBE=1)
        target_compile_definitions(tekken3_fight PRIVATE T3_STAGE_STACK_PROBE=1)
    endif()
    if(T3_STAGE_FORCE_SLAVE_PROBE)
        if(NOT T3_SLAVE_SIMULATION OR NOT T3_VDP2_FLOOR)
            message(FATAL_ERROR "T3_STAGE_FORCE_SLAVE_PROBE requires Slave simulation and VDP2 stage")
        endif()
        target_compile_definitions(tekken3_saturn PRIVATE T3_STAGE_FORCE_SLAVE_PROBE=1)
    endif()
    if(T3_STAGE_ORIGINAL_VERTICAL_PROBE)
        if(NOT T3_ORIGINAL_FIGHTER_PROJECTION OR NOT T3_VDP2_FLOOR)
            message(FATAL_ERROR "T3_STAGE_ORIGINAL_VERTICAL_PROBE requires original fighter projection and VDP2 stage")
        endif()
        target_compile_definitions(tekken3_saturn PRIVATE T3_STAGE_ORIGINAL_VERTICAL_PROBE=1)
    endif()
    if(T3_STAGE_NO_VIEWPORT_SHIFT)
        target_compile_definitions(tekken3_saturn PRIVATE T3_STAGE_NO_VIEWPORT_SHIFT=1)
    endif()
    if(T3_PARTICLE_MASK_TIMING)
        if(NOT T3_PARTICLE_GENERAL_MASK_PROBE)
            message(FATAL_ERROR "T3_PARTICLE_MASK_TIMING requires general masks")
        endif()
        target_compile_definitions(tekken3_saturn PRIVATE T3_PARTICLE_MASK_TIMING=1)
    endif()
    if(T3_GENERAL_MASK_NO_LINE_CLIP)
        if(NOT T3_PARTICLE_GENERAL_MASK_PROBE)
            message(FATAL_ERROR "T3_GENERAL_MASK_NO_LINE_CLIP requires general masks")
        endif()
        target_compile_definitions(tekken3_fight PRIVATE T3_GENERAL_MASK_NO_LINE_CLIP=1)
    endif()
    option(T3_ORDERED_MASK_SELFTEST "Diagnostic: publish synthetic particle/face/particle overlap" OFF)
    option(T3_PARTICLE_80_SELFTEST "Diagnostic: publish 80 occupied particle cells" OFF)
    option(T3_PARTICLE_PUBLISH_AUDIT "Diagnostic: sample VBlank around particle publication" OFF)
    if(T3_PARTICLE_PUBLISH_AUDIT)
        if(NOT T3_PARTICLE_ORDERED_MASK_PROBE)
            message(FATAL_ERROR "T3_PARTICLE_PUBLISH_AUDIT requires ordered particle mask probe")
        endif()
        target_compile_definitions(tekken3_saturn PRIVATE T3_PARTICLE_PUBLISH_AUDIT=1)
    endif()
    if(T3_PARTICLE_80_SELFTEST)
        if(NOT T3_ORDERED_MASK_SELFTEST)
            message(FATAL_ERROR "T3_PARTICLE_80_SELFTEST requires T3_ORDERED_MASK_SELFTEST")
        endif()
        target_compile_definitions(tekken3_saturn PRIVATE T3_PARTICLE_80_SELFTEST=1)
    endif()
    option(T3_ORDERED_MASK_QUAD_SELFTEST "Diagnostic: use a slanted reference face in ordered mask self-test" OFF)
    option(T3_ORDERED_MASK_TRI_SELFTEST "Diagnostic: use a rotated triangle in ordered mask self-test" OFF)
    if(T3_ORDERED_MASK_TRI_SELFTEST)
        if(NOT T3_ORDERED_MASK_SELFTEST OR NOT T3_PARTICLE_GENERAL_MASK_PROBE OR T3_ORDERED_MASK_QUAD_SELFTEST)
            message(FATAL_ERROR "T3_ORDERED_MASK_TRI_SELFTEST requires general mask and self-test without quad self-test")
        endif()
        target_compile_definitions(tekken3_saturn PRIVATE T3_ORDERED_MASK_TRI_SELFTEST=1)
    endif()
    if(T3_ORDERED_MASK_QUAD_SELFTEST)
        if(NOT T3_ORDERED_MASK_SELFTEST)
            message(FATAL_ERROR "T3_ORDERED_MASK_QUAD_SELFTEST requires T3_ORDERED_MASK_SELFTEST")
        endif()
        target_compile_definitions(tekken3_saturn PRIVATE T3_ORDERED_MASK_QUAD_SELFTEST=1)
    endif()
    if(T3_ORDERED_MASK_SELFTEST)
        if(NOT T3_PARTICLE_ORDERED_MASK_PROBE)
            message(FATAL_ERROR "T3_ORDERED_MASK_SELFTEST requires ordered particle mask probe")
        endif()
        target_compile_definitions(tekken3_saturn PRIVATE T3_ORDERED_MASK_SELFTEST=1)
    endif()
    option(T3_FACE_PARTICLE_CENSUS "Diagnostic: count only faces near visible particles" OFF)
    if(T3_FACE_PARTICLE_CENSUS)
        if(NOT T3_FACE_COVERAGE_CENSUS OR NOT T3_MIXED_OT_DIAGNOSTIC)
            message(FATAL_ERROR "T3_FACE_PARTICLE_CENSUS requires coverage census and mixed OT")
        endif()
        target_compile_definitions(tekken3_saturn PRIVATE T3_FACE_PARTICLE_CENSUS=1)
    endif()
    if(T3_ORIGINAL_FIGHTER_OT)
        if(NOT T3_ORIGINAL_FIGHTER_PROJECTION OR NOT T3_PROJECTED_FACE_QUEUE OR NOT T3_VDP2_FLOOR)
            message(FATAL_ERROR "T3_ORIGINAL_FIGHTER_OT requires original fighter projection, projected queue and VDP2 floor")
        endif()
        target_compile_definitions(tekken3_saturn PRIVATE T3_ORIGINAL_FIGHTER_OT=1)
    endif()
    option(T3_VERIFY_ORIGINAL_PROJECT_DOT "Diagnostic: check SH-2 halfword MAC against longword MAC" OFF)
    if(T3_VERIFY_ORIGINAL_PROJECT_DOT)
        if(NOT T3_ORIGINAL_FIGHTER_PROJECTION)
            message(FATAL_ERROR "T3_VERIFY_ORIGINAL_PROJECT_DOT requires original fighter projection")
        endif()
        target_compile_definitions(tekken3_fight PRIVATE T3_VERIFY_ORIGINAL_PROJECT_DOT=1)
    endif()
    if(T3_ORIGINAL_FIGHTER_PROJECTION)
        if(NOT T3_PARTICLE_FIGHTER_OT OR NOT T3_ENABLE_PSX_OWNED_MATCH OR NOT T3_PSX_CAMERA OR
           NOT T3_FUSED_ACTOR_PREPARATION OR NOT T3_SKIN_TO_SCREEN OR NOT T3_MASTER_WORKER_FACES)
            message(FATAL_ERROR "T3_ORIGINAL_FIGHTER_PROJECTION requires original KMD metadata, owned match, PSX camera, fused skin-to-screen and Master worker face submission")
        endif()
        target_compile_definitions(tekken3_saturn PRIVATE T3_ORIGINAL_FIGHTER_PROJECTION=1)
    endif()
    if(T3_PSX_CAMERA)
        if(NOT T3_ENABLE_PSX_COMBAT)
            message(FATAL_ERROR "The original fight camera requires original combat (its round flow)")
        endif()
        t3_add_private_camera(tekken3_saturn)
        target_compile_definitions(tekken3_saturn PRIVATE T3_PSX_CAMERA=1)
        if(T3_COLD_CAMERA_STREAMS)
            target_compile_definitions(tekken3_saturn PRIVATE T3_COLD_CAMERA_STREAMS=1)
        endif()
    endif()
    if(T3_ENABLE_PSX_OWNED_MATCH)
        if(NOT T3_LOCAL_PSX_GROUND_TABLES OR NOT T3_LOCAL_PSX_BODY_TABLES OR NOT T3_ENABLE_PSX_SKIN_PREVIEW OR NOT T3_LOCAL_COMMON_DIVMOT)
            message(FATAL_ERROR "Owned original match requires private ground/body tables, shared bank and original skin path")
        endif()
        set(T3_ENABLE_PSX_MOVE_LIFECYCLE ON)
        target_compile_definitions(tekken3_saturn PRIVATE T3_ENABLE_PSX_OWNED_MATCH=1)
    endif()
    if(T3_ENABLE_PSX_MOVE_LIFECYCLE)
        if(NOT T3_LOCAL_DIVMOT)
            message(FATAL_ERROR "Original move lifecycle requires private DIVMOT")
        endif()
        target_compile_definitions(tekken3_saturn PRIVATE T3_ENABLE_PSX_MOVE_LIFECYCLE=1)
    endif()

    if(T3_LOCAL_DIVMOT)
        get_filename_component(T3_LOCAL_DIVMOT "${T3_LOCAL_DIVMOT}" ABSOLUTE)
        if(NOT EXISTS "${T3_LOCAL_DIVMOT}")
            message(FATAL_ERROR "Local DIVMOT bank does not exist: ${T3_LOCAL_DIVMOT}")
        endif()
        set(_t3_private_banks "${T3_LOCAL_DIVMOT}")
        set(_t3_private_common_args "")
        if(T3_LOCAL_COMMON_DIVMOT)
            get_filename_component(T3_LOCAL_COMMON_DIVMOT
                "${T3_LOCAL_COMMON_DIVMOT}" ABSOLUTE)
            if(NOT EXISTS "${T3_LOCAL_COMMON_DIVMOT}")
                message(FATAL_ERROR "Local common bank not found")
            endif()
            list(APPEND _t3_private_banks "${T3_LOCAL_COMMON_DIVMOT}")
            list(APPEND _t3_private_common_args --common "${T3_LOCAL_COMMON_DIVMOT}")
        endif()
        set(_t3_sequence_args "")
        set(_t3_common_branch_args "")
        if(T3_LOCAL_PSX_REACTIONS)
            get_filename_component(T3_LOCAL_PSX_REACTIONS "${T3_LOCAL_PSX_REACTIONS}" ABSOLUTE)
            if(NOT EXISTS "${T3_LOCAL_PSX_REACTIONS}")
                message(FATAL_ERROR "Private reaction records not found")
            endif()
            list(APPEND _t3_private_banks "${T3_LOCAL_PSX_REACTIONS}")
            list(APPEND _t3_common_branch_args --combat-reactions "${T3_LOCAL_PSX_REACTIONS}")
        endif()
        if(T3_LOCAL_PSX_BODY_TABLES)
            get_filename_component(T3_LOCAL_PSX_BODY_TABLES "${T3_LOCAL_PSX_BODY_TABLES}" ABSOLUTE)
            if(NOT EXISTS "${T3_LOCAL_PSX_BODY_TABLES}")
                message(FATAL_ERROR "Private original body tables not found")
            endif()
            list(APPEND _t3_private_banks "${T3_LOCAL_PSX_BODY_TABLES}")
            list(APPEND _t3_common_branch_args --body-tables "${T3_LOCAL_PSX_BODY_TABLES}")
        endif()
        if(T3_LOCAL_PSX_RSQRT_TABLE)
            get_filename_component(T3_LOCAL_PSX_RSQRT_TABLE "${T3_LOCAL_PSX_RSQRT_TABLE}" ABSOLUTE)
            if(NOT EXISTS "${T3_LOCAL_PSX_RSQRT_TABLE}")
                message(FATAL_ERROR "Private original blend coefficient window missing")
            endif()
            list(APPEND _t3_private_banks "${T3_LOCAL_PSX_RSQRT_TABLE}")
            list(APPEND _t3_common_branch_args --rsqrt-table "${T3_LOCAL_PSX_RSQRT_TABLE}")
        endif()
        if(T3_LOCAL_PSX_AI_TABLES)
            get_filename_component(T3_LOCAL_PSX_AI_TABLES "${T3_LOCAL_PSX_AI_TABLES}" ABSOLUTE)
            if(NOT EXISTS "${T3_LOCAL_PSX_AI_TABLES}")
                message(FATAL_ERROR "Private CPU opponent tables not found")
            endif()
            list(APPEND _t3_private_banks "${T3_LOCAL_PSX_AI_TABLES}")
            list(APPEND _t3_common_branch_args --ai-tables "${T3_LOCAL_PSX_AI_TABLES}")
        endif()
        if(T3_LOCAL_PSX_GROUND_TABLES)
            get_filename_component(T3_LOCAL_PSX_GROUND_TABLES "${T3_LOCAL_PSX_GROUND_TABLES}" ABSOLUTE)
            if(NOT EXISTS "${T3_LOCAL_PSX_GROUND_TABLES}")
                message(FATAL_ERROR "Private original ground tables not found")
            endif()
            list(APPEND _t3_private_banks "${T3_LOCAL_PSX_GROUND_TABLES}")
            list(APPEND _t3_common_branch_args --ground-tables "${T3_LOCAL_PSX_GROUND_TABLES}")
        endif()
        if(T3_LOCAL_PSX_COMMON_BRANCHES)
            get_filename_component(T3_LOCAL_PSX_COMMON_BRANCHES "${T3_LOCAL_PSX_COMMON_BRANCHES}" ABSOLUTE)
            if(NOT EXISTS "${T3_LOCAL_PSX_COMMON_BRANCHES}")
                message(FATAL_ERROR "Private EXE common branch table not found")
            endif()
            list(APPEND _t3_private_banks "${T3_LOCAL_PSX_COMMON_BRANCHES}")
            list(APPEND _t3_common_branch_args --common-branches "${T3_LOCAL_PSX_COMMON_BRANCHES}")
        endif()
        if(T3_LOCAL_PSX_SEQUENCES)
            get_filename_component(T3_LOCAL_PSX_SEQUENCES
                "${T3_LOCAL_PSX_SEQUENCES}" ABSOLUTE)
            if(NOT EXISTS "${T3_LOCAL_PSX_SEQUENCES}")
                message(FATAL_ERROR "Local original command sequence manifest not found")
            endif()
            list(APPEND _t3_private_banks "${T3_LOCAL_PSX_SEQUENCES}")
            list(APPEND _t3_sequence_args
                --sequences "${T3_LOCAL_PSX_SEQUENCES}")
        endif()
        set(_t3_spline_args "")
        if(T3_LOCAL_PSX_SPLINE_TABLES)
            get_filename_component(T3_LOCAL_PSX_SPLINE_TABLES
                "${T3_LOCAL_PSX_SPLINE_TABLES}" ABSOLUTE)
            if(NOT EXISTS "${T3_LOCAL_PSX_SPLINE_TABLES}")
                message(FATAL_ERROR "Private PS1 spline lookup blob not found")
            endif()
            list(APPEND _t3_private_banks "${T3_LOCAL_PSX_SPLINE_TABLES}")
            list(APPEND _t3_spline_args
                --spline-tables "${T3_LOCAL_PSX_SPLINE_TABLES}")
        endif()
        set(_t3_trig_args "")
        if(T3_LOCAL_PSX_TRIG_TABLE)
            get_filename_component(T3_LOCAL_PSX_TRIG_TABLE
                "${T3_LOCAL_PSX_TRIG_TABLE}" ABSOLUTE)
            if(NOT EXISTS "${T3_LOCAL_PSX_TRIG_TABLE}")
                message(FATAL_ERROR "Private PS1 sine table window not found")
            endif()
            list(APPEND _t3_private_banks "${T3_LOCAL_PSX_TRIG_TABLE}")
            list(APPEND _t3_trig_args --trig-table "${T3_LOCAL_PSX_TRIG_TABLE}")
        endif()
        set(_t3_ik_args "")
        if(T3_LOCAL_PSX_IK_TABLES)
            get_filename_component(T3_LOCAL_PSX_IK_TABLES
                "${T3_LOCAL_PSX_IK_TABLES}" ABSOLUTE)
            if(NOT EXISTS "${T3_LOCAL_PSX_IK_TABLES}")
                message(FATAL_ERROR "Private PS1 IK constants not found")
            endif()
            list(APPEND _t3_private_banks "${T3_LOCAL_PSX_IK_TABLES}")
            list(APPEND _t3_ik_args --ik-tables "${T3_LOCAL_PSX_IK_TABLES}")
        endif()
        set(_t3_logic_gen "${CMAKE_BINARY_DIR}/generated/private_logic")
        option(T3_COLD_LOW_WRAM "Load DIVMOT banks into Low WRAM from MOTION.BIN and keep hot state in High WRAM" OFF)
        set(_t3_cold_args "")
        set(_t3_cold_outputs "")
        if(T3_COLD_LOW_WRAM)
            if(NOT T3_LOCAL_COMMON_DIVMOT)
                message(FATAL_ERROR "T3_COLD_LOW_WRAM requires the private common DIVMOT bank")
            endif()
            set(_t3_cold_args --cold-file)
            set(_t3_cold_outputs "${_t3_logic_gen}/MOTION.BIN")
            list(APPEND _t3_stage_disc_files "${_t3_logic_gen}/MOTION.BIN")
            target_compile_definitions(tekken3_saturn PRIVATE T3_COLD_LOW_WRAM=1)
            option(T3_VERIFY_COLD "Re-hash 4 KB of the loaded cold banks per tick; a mismatch panics" OFF)
            if(T3_VERIFY_COLD)
                target_compile_definitions(tekken3_saturn PRIVATE T3_VERIFY_COLD=1)
            endif()
            # Claim LibSaturn's runtime state (VDP1 command staging) for High
            # WRAM ahead of the SDK script's .wram_l rule; main() zeroes it.
            target_link_options(tekken3_saturn PRIVATE
                "-Wl,-T,${CMAKE_SOURCE_DIR}/src/saturn/hot_wram.ld")
            set_property(TARGET tekken3_saturn APPEND PROPERTY LINK_DEPENDS
                "${CMAKE_SOURCE_DIR}/src/saturn/hot_wram.ld")
        endif()
        # The opponent's character bank. Host evaluators compile it from
        # t3_local_second.c; a cold Saturn build loads it from MOTION.BIN
        # and gives it to P2.
        set(T3_LOCAL_SECOND_DIVMOT "" CACHE FILEPATH "Private second character DIVMOT bank (P2)")
        if(T3_LOCAL_PSX_REACTIONS)
            get_filename_component(_t3_reaction_dir "${T3_LOCAL_PSX_REACTIONS}" DIRECTORY)
            if(EXISTS "${_t3_reaction_dir}/psx_effects.bin")
                list(APPEND _t3_private_banks "${_t3_reaction_dir}/psx_effects.bin")
                list(APPEND _t3_cold_args --effect-tables "${_t3_reaction_dir}/psx_effects.bin")
            endif()
            if(EXISTS "${_t3_reaction_dir}/psx_sounds.bin")
                list(APPEND _t3_private_banks "${_t3_reaction_dir}/psx_sounds.bin")
                list(APPEND _t3_cold_args --sound-tables "${_t3_reaction_dir}/psx_sounds.bin")
            endif()
            if(EXISTS "${_t3_reaction_dir}/psx_reversal_lists.bin")
                list(APPEND _t3_private_banks "${_t3_reaction_dir}/psx_reversal_lists.bin")
            endif()
        endif()
        set(T3_SECOND_CHARACTER_ID "1" CACHE STRING "Original character id of the second bank (1: Law)")
        if(T3_FIGHTER_PACKS)
            # The merged reaction and sound tables cover every roster bank; the
            # banks themselves stay in the packs.
            if(T3_LOCAL_SECOND_DIVMOT)
                message(FATAL_ERROR "T3_FIGHTER_PACKS replaces T3_LOCAL_SECOND_DIVMOT")
            endif()
            list(APPEND _t3_cold_args --roster-banks "${_t3_pack_gen}/banks")
            list(APPEND _t3_private_banks "${_t3_pack_gen}/t3_roster.h")
        endif()
        if(T3_LOCAL_SECOND_DIVMOT)
            list(APPEND _t3_cold_args --second-bank "${T3_LOCAL_SECOND_DIVMOT}")
            list(APPEND _t3_private_banks "${T3_LOCAL_SECOND_DIVMOT}")
            if(T3_COLD_LOW_WRAM)
                target_compile_definitions(tekken3_saturn PRIVATE T3_SECOND_CHARACTER=1
                    T3_SECOND_CHARACTER_ID=${T3_SECOND_CHARACTER_ID})
            endif()
        endif()
        add_custom_command(
            OUTPUT "${_t3_logic_gen}/t3_local_divmot.c"
                "${_t3_logic_gen}/t3_local_divmot.h"
                "${_t3_logic_gen}/t3_local_second.c"
                ${_t3_cold_outputs}
            COMMAND "${Python3_EXECUTABLE}"
                "${CMAKE_SOURCE_DIR}/scripts/build_local_divmot_assets.py"
                --bank "${T3_LOCAL_DIVMOT}"
                ${_t3_private_common_args}
                ${_t3_sequence_args}
                ${_t3_common_branch_args}
                ${_t3_spline_args}
                ${_t3_trig_args}
                ${_t3_ik_args}
                ${_t3_cold_args}
                --output "${_t3_logic_gen}"
            DEPENDS "${CMAKE_SOURCE_DIR}/scripts/build_local_divmot_assets.py"
                "${CMAKE_SOURCE_DIR}/scripts/divmot_to_logic.py"
                "${CMAKE_SOURCE_DIR}/scripts/extract_psx_sound_tables.py"
                "${CMAKE_SOURCE_DIR}/scripts/extract_psx_ai_tables.py"
                "${CMAKE_SOURCE_DIR}/scripts/extract_psx_sequences.py"
                ${_t3_private_banks}
            VERBATIM COMMENT "Embed PRIVATE original DIVMOT move logic (never distribute)"
        )
        target_sources(tekken3_saturn PRIVATE
            "${_t3_logic_gen}/t3_local_divmot.c")
        target_include_directories(tekken3_saturn PRIVATE "${_t3_logic_gen}")
        target_compile_definitions(tekken3_saturn PRIVATE T3_LOCAL_DIVMOT_ENABLED=1)
    endif()
    if(T3_COLD_CAMERA_STREAMS)
        list(APPEND _t3_stage_disc_files "${_t3_camera_disc_file}")
    endif()
    if(T3_FIGHTER_PACKS)
        # The largest game code that runs once a tick: High WRAM holds both packs' stores.
        set_source_files_properties(src/game/psx_ai.c src/game/psx_camera.c src/game/psx_effect_fire.c
            src/game/psx_effect_pool.c src/game/psx_fighter_sounds.c src/game/psx_ground.c
            src/game/psx_hit_transaction.c src/game/psx_ik.c src/game/select_grid.c src/game/run_rules.c
            src/game/arcade_ladder.c src/game/stage_backdrop.c src/saturn/fighter_pack.c src/saturn/main.c
            PROPERTIES COMPILE_OPTIONS "-Os")
        target_sources(tekken3_saturn PRIVATE src/saturn/fighter_pack.c src/saturn/roster_names.c
            "${_t3_pack_gen}/t3_roster.h")
        target_include_directories(tekken3_saturn PRIVATE "${_t3_pack_gen}")
        target_compile_definitions(tekken3_saturn PRIVATE T3_FIGHTER_PACKS=1 T3_SECOND_CHARACTER=1)
        if(T3_FIGHTER_HAND_VARIANTS OR T3_FIGHTER_JAW_VARIANTS)
            target_sources(tekken3_saturn PRIVATE src/saturn/fighter_hands.c)
            target_compile_definitions(tekken3_saturn PRIVATE T3_FIGHTER_HAND_VARIANTS=1)
            target_compile_definitions(tekken3_fight PUBLIC T3_PSX_HAND_CHANNELS=1)
            if(NOT T3_FIGHTER_HAND_VARIANTS)
                target_compile_definitions(tekken3_saturn PRIVATE T3_FIGHTER_JAW_ONLY=1)
                target_compile_definitions(tekken3_fight PUBLIC T3_PSX_JAW_ONLY=1)
            endif()
        endif()
        # The original TK3psSDW shadow meshes in place of the two-quad shadow (docs/FIGHTER_FIDELITY.md).
        option(T3_FIGHTER_MESH_SHADOWS "Draw the original fighter shadow meshes" OFF)
        if(T3_FIGHTER_MESH_SHADOWS)
            # Low WRAM has no room for the larger painter arrays.
            if(NOT T3_ORIGINAL_FIGHTER_OT OR NOT T3_HIGH_SORT_KEYS)
                message(FATAL_ERROR "T3_FIGHTER_MESH_SHADOWS requires T3_ORIGINAL_FIGHTER_OT and T3_HIGH_SORT_KEYS")
            endif()
            target_sources(tekken3_saturn PRIVATE src/saturn/fighter_shadow.c)
            target_compile_definitions(tekken3_saturn PRIVATE T3_FIGHTER_MESH_SHADOWS=1)
        endif()
        option(T3_FIGHTER_GOURAUD_PROBE "Timing probe: draw every fighter face with one neutral Gouraud table" OFF)
        if(T3_FIGHTER_GOURAUD_PROBE)
            target_compile_definitions(tekken3_saturn PRIVATE T3_FIGHTER_GOURAUD_PROBE=1)
        endif()
        if(T3_FIGHTER_LIGHTING)
            if(T3_FIGHTER_TEXTURE_CAP EQUAL 0)
                message(FATAL_ERROR "T3_FIGHTER_LIGHTING requires T3_FIGHTER_TEXTURE_CAP > 0")
            endif()
            target_sources(tekken3_saturn PRIVATE src/saturn/fighter_light.c src/saturn/fighter_light_sh2.s)
            target_compile_definitions(tekken3_saturn PRIVATE T3_FIGHTER_LIGHTING=1)
        endif()
        if(T3_ATTACHMENT_DYNAMICS)
            target_compile_definitions(tekken3_saturn PRIVATE T3_ATTACHMENT_DYNAMICS=1)
        endif()
        set(T3_LOCAL_PRACTICE_COMMANDS "" CACHE FILEPATH "Private command lists as C (scripts/extract_command_lists.py)")
        if(T3_LOCAL_PRACTICE_COMMANDS)
            get_filename_component(T3_LOCAL_PRACTICE_COMMANDS "${T3_LOCAL_PRACTICE_COMMANDS}" ABSOLUTE)
            if(NOT EXISTS "${T3_LOCAL_PRACTICE_COMMANDS}")
                message(FATAL_ERROR "Private command lists not found")
            endif()
            # The measurement pages need the fight program's room: its practice menu goes without
            # the lists there, and Tekken Ball keeps them (CMDLIST.BIN on the disc).
            if(NOT T3_FRAME_TIMELINE)
                target_sources(tekken3_saturn PRIVATE "${T3_LOCAL_PRACTICE_COMMANDS}")
            endif()
        endif()
        set(T3_LOCAL_PRACTICE_COMBOS "" CACHE FILEPATH "Private practice combo tables as C (scripts/extract_practice_combos.py)")
        if(T3_LOCAL_PRACTICE_COMBOS)
            get_filename_component(T3_LOCAL_PRACTICE_COMBOS "${T3_LOCAL_PRACTICE_COMBOS}" ABSOLUTE)
            if(NOT EXISTS "${T3_LOCAL_PRACTICE_COMBOS}")
                message(FATAL_ERROR "Private practice combo tables not found")
            endif()
            target_sources(tekken3_saturn PRIVATE "${T3_LOCAL_PRACTICE_COMBOS}")
        endif()
        if(T3_BOOT_FIGHTERS)
            list(GET T3_BOOT_FIGHTERS 0 _t3_boot_fighter_0)
            list(GET T3_BOOT_FIGHTERS 1 _t3_boot_fighter_1)
            # On main.c alone, so changing the pair rebuilds one file.
            set_property(SOURCE src/saturn/main.c APPEND PROPERTY COMPILE_DEFINITIONS
                T3_BOOT_FIGHTER_0=${_t3_boot_fighter_0} T3_BOOT_FIGHTER_1=${_t3_boot_fighter_1})
            option(T3_BOOT_PRACTICE "Test builds: the boot pairing starts in practice mode" OFF)
            if(T3_BOOT_PRACTICE)
                set_property(SOURCE src/saturn/main.c APPEND PROPERTY COMPILE_DEFINITIONS T3_BOOT_PRACTICE=1)
            endif()
        endif()
        option(T3_PRACTICE_SELFTEST "Test builds: a scripted pad 1 drives practice's menu and a few punches" OFF)
        if(T3_PRACTICE_SELFTEST)
            set_property(SOURCE src/saturn/main.c APPEND PROPERTY COMPILE_DEFINITIONS T3_PRACTICE_SELFTEST=1)
        endif()
        option(T3_WALK_SELFTEST "Test builds: pad 1 walks forward for good (do the fighters stay in the arena?)" OFF)
        if(T3_WALK_SELFTEST)
            set_property(SOURCE src/saturn/main.c APPEND PROPERTY COMPILE_DEFINITIONS T3_WALK_SELFTEST=1)
        endif()
        option(T3_MENU_SELFTEST "Test builds: a scripted pad 1 drives the menu to PRACTICE" OFF)
        if(T3_MENU_SELFTEST)
            set_property(SOURCE src/saturn/menu_main.c APPEND PROPERTY COMPILE_DEFINITIONS T3_MENU_SELFTEST=1)
        endif()
        list(APPEND _t3_stage_disc_files ${_t3_pack_files})
        # The title and select are a second program, MENU.BIN: 704x448 with baked VDP2 backdrops.
        set(T3_LOCAL_SELECT_OVERLAY "" CACHE FILEPATH "Private USA select.ovl record (BNS id 9)")
        if(NOT T3_LOCAL_HUD_EXE OR NOT T3_LOCAL_TITLE_OVERLAY OR NOT T3_LOCAL_SELECT_OVERLAY)
            message(FATAL_ERROR "T3_FIGHTER_PACKS needs T3_LOCAL_HUD_EXE, T3_LOCAL_TITLE_OVERLAY and T3_LOCAL_SELECT_OVERLAY for the menus")
        endif()
        set(_t3_menu_gen "${CMAKE_BINARY_DIR}/generated/private_menu")
        set(_t3_menu_files "${_t3_menu_gen}/TITLEBG.BIN" "${_t3_menu_gen}/SELBG.BIN" "${_t3_menu_gen}/TILEBG.BIN" "${_t3_menu_gen}/NAMES.BIN" "${_t3_menu_gen}/TEXT.BIN"
            "${_t3_menu_gen}/menu_layout.h" "${_t3_menu_gen}/menu_text.h" "${_t3_menu_gen}/LOAD.BIN"
            "${_t3_menu_gen}/FACES.BIN")
        list(APPEND _t3_menu_files "${_t3_menu_gen}/PORTS.BIN")
        add_custom_command(OUTPUT ${_t3_menu_files}
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/pack_menu_art.py"
                --exe "${T3_LOCAL_HUD_EXE}" --title "${T3_LOCAL_TITLE_OVERLAY}"
                --select "${T3_LOCAL_SELECT_OVERLAY}" --out "${_t3_menu_gen}"
            DEPENDS "${CMAKE_SOURCE_DIR}/scripts/pack_menu_art.py"
                "${CMAKE_SOURCE_DIR}/third_party/Tekken3Remake/tools/research/overlay_images.py"
                "${CMAKE_SOURCE_DIR}/third_party/Tekken3Remake/tools/research/system_textures.py"
                "${T3_LOCAL_HUD_EXE}" "${T3_LOCAL_TITLE_OVERLAY}" "${T3_LOCAL_SELECT_OVERLAY}" VERBATIM)
        add_custom_command(OUTPUT "${_t3_menu_gen}/TEAMFACE.BIN"
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/pack_team_faces.py"
                "${_t3_menu_gen}/FACES.BIN" "${_t3_menu_gen}/TEAMFACE.BIN"
            DEPENDS "${_t3_menu_gen}/FACES.BIN" "${CMAKE_SOURCE_DIR}/scripts/pack_team_faces.py" VERBATIM)
        list(APPEND _t3_menu_files "${_t3_menu_gen}/TEAMFACE.BIN")
        # The ranking's page headers, from ranking.ovl (USA record 11), next to the title overlay when it is extracted.
        get_filename_component(_t3_overlay_dir "${T3_LOCAL_TITLE_OVERLAY}" DIRECTORY)
        set(T3_LOCAL_RANKING_OVERLAY "${_t3_overlay_dir}/011.bin" CACHE FILEPATH "Private USA ranking.ovl record (headers)")
        set(_t3_ranking_art OFF)
        if(T3_LOCAL_RANKING_OVERLAY AND EXISTS "${T3_LOCAL_RANKING_OVERLAY}")
            add_custom_command(OUTPUT "${_t3_menu_gen}/RANKHEAD.BIN"
                COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/pack_ranking_art.py"
                    --ranking "${T3_LOCAL_RANKING_OVERLAY}" --out "${_t3_menu_gen}"
                DEPENDS "${CMAKE_SOURCE_DIR}/scripts/pack_ranking_art.py" "${CMAKE_SOURCE_DIR}/scripts/pack_menu_art.py"
                    "${T3_LOCAL_RANKING_OVERLAY}" VERBATIM)
            list(APPEND _t3_menu_files "${_t3_menu_gen}/RANKHEAD.BIN")
            set(_t3_ranking_art ON)
        endif()
        add_custom_command(OUTPUT "${_t3_menu_gen}/MENUSFX.BIN"
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/extract_menu_sfx.py"
                --exe "${T3_LOCAL_HUD_EXE}" --out "${_t3_menu_gen}/MENUSFX.BIN"
            DEPENDS "${CMAKE_SOURCE_DIR}/scripts/extract_menu_sfx.py" "${CMAKE_SOURCE_DIR}/scripts/extract_psx_sfx.py"
                "${T3_LOCAL_HUD_EXE}" VERBATIM)
        option(T3_HIRES_SPIKE "Also build the Phase 0 hi-res menu spike (tests/spike_hires_menu.c)" OFF)
        if(T3_HIRES_SPIKE)
            add_executable(tekken3_spike_hires tests/spike_hires_menu.c)
            target_compile_options(tekken3_spike_hires PRIVATE -Wall -Wextra -Os)
            target_link_libraries(tekken3_spike_hires PRIVATE LibSaturn::Saturn)
            libsaturn_configure_executable(tekken3_spike_hires)
            libsaturn_add_binary(tekken3_spike_hires MAX_BYTES 983040)
        endif()
        # The boot intro is its own program, so MENU.BIN does not grow; main.c starts it on a cold boot. It plays
        # LibSaturn's own movie (installed with the SDK) and, when configured, the original's opening movie.
        set(_t3_intro_disc_target "")
        set(_t3_intro_movies "")
        find_file(T3_LIBSATURN_INTRO_MOVIE libsaturn_intro.mov NO_DEFAULT_PATH
            HINTS "${LibSaturn_DIR}/../../../share/libsaturn/assets/movies" "${LIBSATURN_SOURCE_DIR}/assets/movies")
        if(T3_LIBSATURN_INTRO_MOVIE)
            add_custom_command(OUTPUT "${CMAKE_BINARY_DIR}/menu/LSINTRO.MOV"
                COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_BINARY_DIR}/menu"
                COMMAND "${CMAKE_COMMAND}" -E copy "${T3_LIBSATURN_INTRO_MOVIE}" "${CMAKE_BINARY_DIR}/menu/LSINTRO.MOV"
                DEPENDS "${T3_LIBSATURN_INTRO_MOVIE}" VERBATIM)
            list(APPEND _t3_intro_movies "${CMAKE_BINARY_DIR}/menu/LSINTRO.MOV")
        endif()
        # The original's opening (scripts/pack_intro_video.py build) is private game data.
        set(T3_LOCAL_INTRO_MOVIE "" CACHE FILEPATH "Packed intro movie INTRO.MOV")
        if(T3_LOCAL_INTRO_MOVIE AND EXISTS "${T3_LOCAL_INTRO_MOVIE}")
            list(APPEND _t3_intro_movies "${T3_LOCAL_INTRO_MOVIE}")
        endif()
        # The arcade endings (scripts/pack_ending_movies.py), private game data: END00-END18.MOV.
        set(T3_LOCAL_ENDING_MOVIES "" CACHE PATH "Directory of packed ending movies ENDnn.MOV")
        if(T3_LOCAL_ENDING_MOVIES)
            file(GLOB _t3_ending_movies "${T3_LOCAL_ENDING_MOVIES}/END[0-9][0-9].MOV")
            list(APPEND _t3_intro_movies ${_t3_ending_movies})
        endif()
        if(_t3_intro_movies)
            add_executable(tekken3_intro src/saturn/intro_main.c src/saturn/disc.c)
            if(T3_ARCADE_STAGES)
                target_sources(tekken3_intro PRIVATE src/saturn/arcade_cart.c)
                target_compile_definitions(tekken3_intro PRIVATE T3_ARCADE_CART=1)
            endif()
            target_include_directories(tekken3_intro PRIVATE src/saturn src/game)
            target_compile_options(tekken3_intro PRIVATE -Wall -Wextra -O2)
            option(T3_MOVIE_DIAGNOSTICS "Display movie packet integrity/transport report on Saturn after each clip (START advances)" OFF)
            if(T3_MOVIE_DIAGNOSTICS)
                target_compile_definitions(tekken3_intro PRIVATE T3_MOVIE_DIAGNOSTICS=1)
            endif()
            # The hardware diagnostic disc for a player (docs/HW_DIAGNOSTIC_DISC.md): system page, CD read test
            # against DIAGSUM.BIN, every movie's report, on VDP2 pages. Never a release.
            option(T3_HW_DIAGNOSTICS "Hardware diagnostic disc: system and CD read-test pages before the movies" OFF)
            if(T3_HW_DIAGNOSTICS)
                target_sources(tekken3_intro PRIVATE src/saturn/hw_diag.c)
                target_compile_definitions(tekken3_intro PRIVATE T3_HW_DIAGNOSTICS=1)
            endif()
            # The diagnostic disc's sound test (streaming with and without SCU DMA); needs T3_HW_DIAGNOSTICS.
            option(T3_HW_SOUND_TEST "Hardware diagnostic disc: run the sound test instead of the other pages" OFF)
            if(T3_HW_SOUND_TEST)
                if(NOT T3_HW_DIAGNOSTICS)
                    message(FATAL_ERROR "T3_HW_SOUND_TEST needs T3_HW_DIAGNOSTICS=ON")
                endif()
                target_compile_definitions(tekken3_intro PRIVATE T3_HW_SOUND_TEST=1)
            endif()
            option(T3_TRACE "TEMPORARY: on-screen trace of what follows a skipped intro movie" OFF)
            if(T3_TRACE)
                target_sources(tekken3_intro PRIVATE src/saturn/trace.c)
                target_compile_definitions(tekken3_intro PRIVATE T3_TRACE=1)
            endif()
            option(T3_TEST_SKIP_INTRO "Measurement builds: the cold boot skips the opening movies (never for a disc handed to a player)" OFF)
            if(T3_TEST_SKIP_INTRO)
                target_compile_definitions(tekken3_intro PRIVATE T3_TEST_SKIP_INTRO=1)
            endif()
            target_link_libraries(tekken3_intro PRIVATE LibSaturn::Saturn)
            libsaturn_configure_executable(tekken3_intro)
            libsaturn_add_binary(tekken3_intro MAX_BYTES 983040)
            add_custom_command(OUTPUT "${CMAKE_BINARY_DIR}/menu/INTRO.BIN"
                COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_BINARY_DIR}/menu"
                COMMAND "${CMAKE_COMMAND}" -E copy "$<TARGET_FILE_DIR:tekken3_intro>/tekken3_intro.app.bin"
                    "${CMAKE_BINARY_DIR}/menu/INTRO.BIN"
                DEPENDS tekken3_intro VERBATIM)
            list(APPEND _t3_stage_disc_files "${CMAKE_BINARY_DIR}/menu/INTRO.BIN" ${_t3_intro_movies})
            target_compile_definitions(tekken3_saturn PRIVATE T3_INTRO=1)
            set(_t3_intro_disc_target tekken3_intro)
        endif()
        # Decode and upload timing of the original's movie, on screen (tests/spike_intro_decode.c).
        option(T3_INTRO_SPIKE "Build the intro decode timing spike" OFF)
        if(T3_INTRO_SPIKE AND T3_LOCAL_INTRO_MOVIE)
            add_executable(tekken3_spike_intro tests/spike_intro_decode.c src/saturn/disc.c)
            target_include_directories(tekken3_spike_intro PRIVATE src/saturn)
            target_compile_options(tekken3_spike_intro PRIVATE -Wall -Wextra -O2)
            target_link_libraries(tekken3_spike_intro PRIVATE LibSaturn::Saturn)
            libsaturn_configure_executable(tekken3_spike_intro)
            libsaturn_add_binary(tekken3_spike_intro MAX_BYTES 983040)
            libsaturn_add_disc(tekken3_spike_intro NAME tekken3_spike_intro
                IP_TEMPLATE_KIND native ROOT_FILES "${T3_LOCAL_INTRO_MOVIE}" ALL)
        endif()
        # Tekken Force stage-layer probe (docs/TEKKEN_FORCE_PLAN.md, phase 4): the baked level panorama on a VDP2
        # layer. The levels are the private output of scripts/build_force_levels.py.
        set(T3_LOCAL_FORCE_LEVELS "" CACHE PATH "Private LEV1-4.BIN (scripts/build_force_levels.py) for the Force stage probe")
        set(T3_LOCAL_PSX_FORCED_REACTION "" CACHE FILEPATH "Private 44-byte mode-8 forced-hit reaction record")
        if(T3_LOCAL_FORCE_LEVELS AND EXISTS "${T3_LOCAL_FORCE_LEVELS}/LEV1.BIN" AND EXISTS "${T3_LOCAL_FORCE_LEVELS}/TRIG.BIN" AND EXISTS "${T3_LOCAL_FORCE_LEVELS}/TABLES.BIN")
            add_executable(tekken3_force_probe src/saturn/force_stage_probe.c src/saturn/disc.c src/game/psx_force_camera.c src/game/psx_force_level.c src/game/psx_force_handoff.c)
            target_include_directories(tekken3_force_probe PRIVATE src/saturn src/game)
            target_compile_options(tekken3_force_probe PRIVATE -Wall -Wextra -O2)
            target_link_libraries(tekken3_force_probe PRIVATE LibSaturn::Saturn)
            libsaturn_configure_executable(tekken3_force_probe)
            libsaturn_add_binary(tekken3_force_probe MAX_BYTES 983040)
            libsaturn_add_disc(tekken3_force_probe NAME tekken3_force_probe
                IP_TEMPLATE_KIND native ROOT_FILES "${T3_LOCAL_FORCE_LEVELS}/LEV1.BIN" "${T3_LOCAL_FORCE_LEVELS}/TRIG.BIN" "${T3_LOCAL_FORCE_LEVELS}/TABLES.BIN" ALL)
        endif()

        # Tekken Force main program (Step 4): the real FORCE.BIN with 3 fighters, 3 draw actors,
        # Force stage layer, camera, level runner, and combat. Replaces the probe.
        # Requires: player packs; enemy LUT4 packs are generated from the private raw records,
        # LEV1-4.BIN, TRIG.BIN, TABLES.BIN, BOSS.BIN, KEYS.BIN, and private HUD/camera/AI data.
        if(T3_LOCAL_FORCE_LEVELS AND EXISTS "${T3_LOCAL_FORCE_LEVELS}/LEV1.BIN" AND EXISTS "${T3_LOCAL_FORCE_LEVELS}/TRIG.BIN" AND EXISTS "${T3_LOCAL_FORCE_LEVELS}/TABLES.BIN")
            if(NOT T3_FIGHTER_PACKS)
                message(FATAL_ERROR "tekken3_force requires T3_FIGHTER_PACKS (player + enemy packs)")
            endif()
            if(NOT T3_COLD_LOW_WRAM)
                message(FATAL_ERROR "tekken3_force requires T3_COLD_LOW_WRAM for the three-fighter working set")
            endif()
            if(NOT T3_ENABLE_PSX_OWNED_MATCH OR NOT T3_ENABLE_PSX_COMBAT)
                message(FATAL_ERROR "tekken3_force requires the owned PSX match and combat implementation")
            endif()
            if(NOT T3_LOCAL_PSX_FORCED_REACTION OR NOT EXISTS "${T3_LOCAL_PSX_FORCED_REACTION}")
                message(FATAL_ERROR "tekken3_force requires T3_LOCAL_PSX_FORCED_REACTION (44-byte mode-8 reaction data)")
            endif()
            set(_t3_boss_gen "${CMAKE_BINARY_DIR}/generated/force-boss")
            set(_t3_enemy_gen "${CMAKE_BINARY_DIR}/generated/force-enemies")
            set(_t3_enemy_files)
            foreach(_enemy RANGE 21 24)
                list(APPEND _t3_enemy_files "${_t3_enemy_gen}/F${_enemy}.BIN")
            endforeach()
            set(_t3_enemy_records)
            foreach(_record 259 261 262 263 265 266 267 269 270 271 273 274)
                if(NOT EXISTS "${T3_LOCAL_SFX}/raw/${_record}.bin")
                    message(FATAL_ERROR "Force enemy variants require private USA BNS record ${_record} in T3_LOCAL_SFX/raw (scripts/psx_disc_import.py --extract)")
                endif()
                list(APPEND _t3_enemy_records "${T3_LOCAL_SFX}/raw/${_record}.bin")
            endforeach()
            add_custom_command(OUTPUT ${_t3_enemy_files} "${_t3_enemy_gen}/force.json"
                COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/build_fighter_packs.py"
                    --force-enemies --texture-cap 8 --raw "${T3_LOCAL_SFX}/raw"
                    --exe "${T3_LOCAL_SFX}/SLUS_004.02" --libsaturn-source "${LIBSATURN_SOURCE_DIR}"
                    --out "${_t3_enemy_gen}"
                DEPENDS "${CMAKE_SOURCE_DIR}/scripts/build_fighter_packs.py"
                    "${CMAKE_SOURCE_DIR}/scripts/fighter_roster.py"
                    "${CMAKE_SOURCE_DIR}/scripts/psx_character_textures.py"
                    "${T3_LOCAL_SFX}/SLUS_004.02"
                    ${_t3_enemy_records}
                VERBATIM COMMENT "Build PRIVATE LUT4 Force enemy variants")
            set(_t3_item_gen "${CMAKE_BINARY_DIR}/generated/force-items")
            set(_t3_item_files)
            foreach(_level RANGE 1 4)
                list(APPEND _t3_item_files "${_t3_item_gen}/ITEM${_level}.BIN")
            endforeach()
            add_custom_command(OUTPUT ${_t3_item_files}
                COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/build_force_items.py"
                    --raw "${T3_LOCAL_SFX}/raw" --out "${_t3_item_gen}"
                DEPENDS "${CMAKE_SOURCE_DIR}/scripts/build_force_items.py"
                    "${CMAKE_SOURCE_DIR}/scripts/build_force_levels.py"
                    "${CMAKE_SOURCE_DIR}/scripts/psx_character_textures.py"
                    "${T3_LOCAL_SFX}/raw/051.bin" "${T3_LOCAL_SFX}/raw/052.bin"
                    "${T3_LOCAL_SFX}/raw/053.bin" "${T3_LOCAL_SFX}/raw/054.bin"
                VERBATIM COMMENT "Build PRIVATE original Force pickup sprites")
            add_custom_command(OUTPUT "${_t3_boss_gen}/BOSSPAK.BIN" "${_t3_boss_gen}/t3_force_boss_limits.h" "${_t3_boss_gen}/t3_team_costume_limits.h"
                COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/build_force_boss_packs.py"
                    --raw "${T3_LOCAL_SFX}/raw" --exe "${T3_LOCAL_SFX}/SLUS_004.02"
                    --roster "${_t3_pack_gen}" --boss-table "${T3_LOCAL_FORCE_LEVELS}/BOSS.BIN"
                    --libsaturn-source "${LIBSATURN_SOURCE_DIR}" --texture-cap "${T3_FIGHTER_TEXTURE_CAP}"
                    --out "${_t3_boss_gen}"
                DEPENDS "${CMAKE_SOURCE_DIR}/scripts/build_force_boss_packs.py"
                    "${CMAKE_SOURCE_DIR}/scripts/build_fighter_packs.py" ${_t3_pack_files}
                    "${_t3_pack_gen}/t3_roster.h" "${T3_LOCAL_FORCE_LEVELS}/BOSS.BIN"
                VERBATIM COMMENT "Build PRIVATE original Force boss costumes")
            # Team Battle can reuse the same private alternate-costume packs.
            target_sources(tekken3_saturn PRIVATE "${_t3_boss_gen}/t3_team_costume_limits.h")
            target_include_directories(tekken3_saturn PRIVATE "${_t3_boss_gen}")
            target_compile_definitions(tekken3_saturn PRIVATE T3_TEAM_ALT_COSTUMES=1)
            option(T3_FORCE_DEBUG_HUD "Show Force input and renderer diagnostics" OFF)
            option(T3_FORCE_INPUT_PROBE "Diagnostic only: replay walking and attacks in Force" OFF)
            # The replay's start, fields after the level's loading: the probe's counts move by an image with the start
            # alone, so an A/B samples a few starts (docs/TEKKEN_FORCE_PLAN.md, Force sound on).
            set(T3_FORCE_PROBE_START_FIELDS 0 CACHE STRING "Diagnostic only: fields the input probe waits before the level")
            set(T3_FORCE_PROBE_TEXT_PAD 0 CACHE STRING "Diagnostic only: bytes of code ahead of the game library (layout A/B)")
            set(T3_FORCE_PROBE_FREEZE_TICK 0 CACHE STRING "Diagnostic only: the input probe stops the simulation at this tick and keeps drawing (0: never)")
            option(T3_FORCE_NO_FLOOR "Skip the floor (frame-rate A/B control)" OFF)
            option(T3_FORCE_NO_FLOOR_FADE "Skip the level 1-2 floor's distance fade (frame-rate A/B control)" OFF)
            set(T3_FORCE_POSE_CACHE_ENTRIES "32" CACHE STRING "Most Force arena pose cache entries; halved until the arena holds them (16, 32, 64, 128 or 256)")
            if(NOT T3_FORCE_POSE_CACHE_ENTRIES MATCHES "^(16|32|64|128|256)$")
                message(FATAL_ERROR "T3_FORCE_POSE_CACHE_ENTRIES must be 16, 32, 64, 128 or 256")
            endif()
            option(T3_FORCE_BOSS_PROBE "Diagnostic only: start Force at its area-change boss boundary" OFF)
            option(T3_FORCE_CLEAR_PROBE "Diagnostic only: enter the fourth stage tally to test progress and saving" OFF)
            option(T3_FORCE_RESCUE_PROBE "Diagnostic only: exercise Doctor B KO, result and unlock saving" OFF)
            option(T3_FORCE_ITEM_PROBE "Diagnostic only: place a visible item then exercise pickup and popup" OFF)
            option(T3_FORCE_VARIANT_PROBE "Diagnostic only: swap both resident enemy variants through original spawn/load states" OFF)
            set(T3_FORCE_VARIANT_PROBE_LEVEL "0" CACHE STRING "Regular level 0..3 for the enemy variant probe")
            if(NOT T3_FORCE_VARIANT_PROBE_LEVEL MATCHES "^[0-3]$")
                message(FATAL_ERROR "T3_FORCE_VARIANT_PROBE_LEVEL must be 0..3")
            endif()
            set(T3_FORCE_BOSS_PROBE_CHARACTER "0" CACHE STRING "Player id for the diagnostic Force boss boundary")
            if(NOT T3_FORCE_BOSS_PROBE_CHARACTER MATCHES "^([0-9]|1[0-9]|20)$")
                message(FATAL_ERROR "T3_FORCE_BOSS_PROBE_CHARACTER must be 0..20")
            endif()
            # FHUD.BIN: the original pieces of the Force fight HUD (force_hud.c) and the enemies' names.
            if(NOT T3_LOCAL_HUD_EXE OR NOT EXISTS "${T3_LOCAL_HUD_EXE}")
                message(FATAL_ERROR "tekken3_force requires T3_LOCAL_HUD_EXE for FHUD.BIN")
            endif()
            set(_t3_force_hud "${CMAKE_BINARY_DIR}/generated/private_force_hud/FHUD.BIN")
            add_custom_command(OUTPUT "${_t3_force_hud}"
                COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/extract_force_hud.py"
                    --exe "${T3_LOCAL_HUD_EXE}" --raw "${T3_LOCAL_SFX}/raw" --out "${_t3_force_hud}"
                DEPENDS "${CMAKE_SOURCE_DIR}/scripts/extract_force_hud.py"
                    "${CMAKE_SOURCE_DIR}/scripts/extract_psx_hud.py"
                    "${CMAKE_SOURCE_DIR}/scripts/fighter_roster.py"
                    "${CMAKE_SOURCE_DIR}/scripts/psx_character_textures.py"
                    "${CMAKE_SOURCE_DIR}/third_party/Tekken3Remake/tools/research/system_textures.py"
                    "${T3_LOCAL_HUD_EXE}"
                VERBATIM)
            add_executable(tekken3_force src/saturn/force_save.c src/saturn/force_main.c src/saturn/force_hud.c src/saturn/disc.c src/saturn/characters.c src/saturn/move_probe.c src/saturn/psx_skin_bridge.c src/saturn/perf.c src/saturn/sim_profile.c src/saturn/combat_events.c src/saturn/cold_data.c src/saturn/fighter_pack.c src/saturn/roster_names.c src/saturn/stage_vdp2.c
                "${_t3_force_hud}"
                "${_t3_gen}/t3_generated_character.c"
                "${_t3_logic_gen}/t3_local_divmot.c"
                "${_t3_pack_gen}/t3_roster.h" "${_t3_boss_gen}/t3_force_boss_limits.h" ${_t3_pack_files})
            target_include_directories(tekken3_force PRIVATE "${_t3_boss_gen}" "${_t3_pack_gen}" "${_t3_gen}" "${_t3_logic_gen}"
                "${LIBSATURN_SOURCE_DIR}/include" src/saturn src/game)
            target_compile_definitions(tekken3_force PRIVATE T3_PSX_FIGHTERS=3 T3_DRAW_ACTORS=3 T3_ACTOR_COUNT=3
                T3_FORCE_PROGRAM=1 T3_FIGHTER_PACKS=1 T3_SECOND_CHARACTER=1 T3_LOCAL_DIVMOT_ENABLED=1
                T3_COLD_LOW_WRAM=1 T3_HIGH_TEXTURE_DESCRIPTORS=1 T3_FORCE_PACK_COUNT=25
                T3_FORCE_DEBUG_HUD=$<BOOL:${T3_FORCE_DEBUG_HUD}>
                T3_FORCE_INPUT_PROBE=$<BOOL:${T3_FORCE_INPUT_PROBE}>
                T3_FORCE_PROBE_START_FIELDS=${T3_FORCE_PROBE_START_FIELDS}
                T3_FORCE_PROBE_FREEZE_TICK=${T3_FORCE_PROBE_FREEZE_TICK}
                T3_FORCE_NO_FLOOR=$<BOOL:${T3_FORCE_NO_FLOOR}>
                T3_FORCE_NO_FLOOR_FADE=$<BOOL:${T3_FORCE_NO_FLOOR_FADE}>
                T3_FORCE_POSE_CACHE_ENTRIES=${T3_FORCE_POSE_CACHE_ENTRIES}
                T3_FORCE_BOSS_PROBE=$<BOOL:${T3_FORCE_BOSS_PROBE}>
                T3_FORCE_BOSS_PROBE_CHARACTER=${T3_FORCE_BOSS_PROBE_CHARACTER}
                T3_FORCE_CLEAR_PROBE=$<BOOL:${T3_FORCE_CLEAR_PROBE}>
                T3_FORCE_RESCUE_PROBE=$<BOOL:${T3_FORCE_RESCUE_PROBE}>
                T3_FORCE_ITEM_PROBE=$<BOOL:${T3_FORCE_ITEM_PROBE}>
                T3_FORCE_VARIANT_PROBE=$<BOOL:${T3_FORCE_VARIANT_PROBE}>
                T3_FORCE_VARIANT_PROBE_LEVEL=${T3_FORCE_VARIANT_PROBE_LEVEL})
            # The combat sounds, the fighters' voices and the level runner's own sounds (key bank 3) from one SFX.BIN.
            set(_t3_force_sfx_files "")
            # On by default: over four code layouts the probe replay makes as many images with sound as without
            # (Mednafen 723 / 721, Ymir 933 / 930), worst gap no larger (docs/TEKKEN_FORCE_PLAN.md, Force sound on).
            option(T3_FORCE_SFX "Play combat sounds, voices and the level runner's sounds in Tekken Force" ON)
            if(T3_FORCE_SFX AND T3_LOCAL_SFX)
                set(_t3_force_sfx_gen "${CMAKE_BINARY_DIR}/generated/force_sfx")
                add_custom_command(OUTPUT "${_t3_force_sfx_gen}/SFX.BIN" "${_t3_force_sfx_gen}/t3_local_sfx.h"
                    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/extract_psx_sfx.py" --with-force
                        --exe "${T3_LOCAL_SFX}/SLUS_004.02" --out "${_t3_force_sfx_gen}/tables" --generated "${_t3_force_sfx_gen}"
                    DEPENDS "${CMAKE_SOURCE_DIR}/scripts/extract_psx_sfx.py" "${T3_LOCAL_SFX}/SLUS_004.02" VERBATIM)
                # FSFX.BIN: the full disc also carries the versus SFX.BIN, which lacks the runner's sounds.
                add_custom_command(OUTPUT "${_t3_force_sfx_gen}/FSFX.BIN"
                    COMMAND "${CMAKE_COMMAND}" -E copy "${_t3_force_sfx_gen}/SFX.BIN" "${_t3_force_sfx_gen}/FSFX.BIN"
                    DEPENDS "${_t3_force_sfx_gen}/SFX.BIN" VERBATIM)
                target_sources(tekken3_force PRIVATE src/saturn/sfx.c "${_t3_force_sfx_gen}/t3_local_sfx.h")
                target_include_directories(tekken3_force PRIVATE "${_t3_force_sfx_gen}")
                target_compile_definitions(tekken3_force PRIVATE T3_SFX=1 T3_SFX_FILE="FSFX.BIN")
                set(_t3_force_sfx_files "${_t3_force_sfx_gen}/FSFX.BIN")
            endif()
            target_compile_options(tekken3_force PRIVATE -Wall -Wextra -O2)
            target_compile_definitions(tekken3_force PRIVATE T3_FORCE_SKIN_TO_SCREEN=1)
            target_link_libraries(tekken3_force PRIVATE tekken3_fight_force LibSaturn::Saturn)
            if(T3_FORCE_INPUT_PROBE)
                target_sources(tekken3_force PRIVATE src/saturn/probe_text_pad.c)
                set_source_files_properties(src/saturn/probe_text_pad.c PROPERTIES
                    COMPILE_DEFINITIONS "T3_FORCE_PROBE_TEXT_PAD=${T3_FORCE_PROBE_TEXT_PAD}")
                if(T3_FORCE_PROBE_TEXT_PAD)
                    target_link_options(tekken3_force PRIVATE "-Wl,--undefined=_g_t3_probe_text_pad")
                endif()
            endif()
            target_link_options(tekken3_force PRIVATE "-Wl,-T,${CMAKE_SOURCE_DIR}/src/saturn/hot_wram.ld")
            set_property(TARGET tekken3_force APPEND PROPERTY LINK_DEPENDS "${CMAKE_SOURCE_DIR}/src/saturn/hot_wram.ld")
            libsaturn_configure_executable(tekken3_force)
            libsaturn_add_binary(tekken3_force MAX_BYTES 983040)
            libsaturn_add_disc(tekken3_force NAME tekken3_force
                IP_TEMPLATE_KIND native
                ROOT_FILES
                    "${CMAKE_BINARY_DIR}/menu/FORCE.BIN" "${CMAKE_BINARY_DIR}/menu/MENU.BIN"
                    ${_t3_menu_files} "${_t3_menu_gen}/MENUSFX.BIN"
                    ${_t3_pack_files}
                    "${T3_LOCAL_FORCE_LEVELS}/LEV1.BIN" "${T3_LOCAL_FORCE_LEVELS}/LEV2.BIN" "${T3_LOCAL_FORCE_LEVELS}/LEV3.BIN" "${T3_LOCAL_FORCE_LEVELS}/LEV4.BIN"
                    "${T3_LOCAL_FORCE_LEVELS}/TRIG.BIN" "${T3_LOCAL_FORCE_LEVELS}/TABLES.BIN"
                    ${_t3_enemy_files}
                    "${T3_LOCAL_FORCE_LEVELS}/BOSS.BIN" "${T3_LOCAL_FORCE_LEVELS}/KEYS.BIN" "${_t3_force_hud}"
                    "${_t3_boss_gen}/BOSSPAK.BIN" ${_t3_item_files}
                    "${_t3_menu_gen}/LOAD.BIN" ${_t3_force_sfx_files}
                    "${T3_LOCAL_PSX_FORCED_REACTION}"
                    "${_t3_logic_gen}/MOTION.BIN"
                ALL)
        endif()

        add_executable(tekken3_menu src/saturn/menu_main.c src/saturn/disc.c src/saturn/roster_names.c
            src/saturn/team_met_save.c src/game/team_fill.c src/game/team_battle.c src/game/select_grid.c src/game/run_rules.c src/game/arcade_ladder.c src/game/unlocks.c src/saturn/unlock_save.c src/saturn/options_save.c src/saturn/keys_save.c src/saturn/backup_copy.c src/game/game_options.c src/game/key_config.c src/game/run_records.c src/game/name_entry.c src/saturn/run_save.c "${_t3_menu_gen}/menu_layout.h")
        if(_t3_ranking_art)
            target_compile_definitions(tekken3_menu PRIVATE T3_RANKING_ART=1)
        endif()
        target_include_directories(tekken3_menu PRIVATE "${_t3_menu_gen}" src/saturn src/game)
        if(T3_TRACE)
            target_sources(tekken3_menu PRIVATE src/saturn/trace.c)
            target_compile_definitions(tekken3_menu PRIVATE T3_TRACE=1)
        endif()
        option(T3_NO_SCU_DMA "TEMPORARY: every program copies by CPU instead of SCU DMA" OFF)
        if(T3_NO_SCU_DMA)
            foreach(_t tekken3_intro tekken3_menu tekken3_saturn tekken3_force)
                if(TARGET ${_t})
                    target_compile_definitions(${_t} PRIVATE T3_NO_SCU_DMA=1)
                endif()
            endforeach()
        endif()
        option(T3_PACE_CYCLE "TEMPORARY: the fight changes its cadence (free, 30, 20 images/s) every 8 s and the DEBUG report names it" OFF)
        if(T3_PACE_CYCLE)
            foreach(_t tekken3_saturn tekken3_ball)
                if(TARGET ${_t})
                    target_compile_definitions(${_t} PRIVATE T3_PACE_CYCLE=1)
                endif()
            endforeach()
        endif()
        option(T3_COLOR_CHECK "TEMPORARY: title back colour says whether colour RAM and VDP1 VRAM hold the menu text" OFF)
        if(T3_COLOR_CHECK)
            target_compile_definitions(tekken3_menu PRIVATE T3_COLOR_CHECK=1)
        endif()
        # Experimental Arcade music test (docs/ARCADE_MUSIC_ENGINE.md): the converter's output directory
        # (meta.bin, bank.bin, loads.bin, pages.bin; private, never in Git). L+R+START on the title opens it.
        set(T3_ARCADE_MUSIC_DIR "" CACHE PATH "Converted Arcade song for the menu's music test (private)")
        if(T3_ARCADE_MUSIC_DIR)
            foreach(_n meta bank loads pages)
                if(NOT EXISTS "${T3_ARCADE_MUSIC_DIR}/${_n}.bin")
                    message(FATAL_ERROR "T3_ARCADE_MUSIC_DIR needs ${_n}.bin from scripts/c352_scsp_convert.py")
                endif()
                string(TOUPPER ${_n} _N)
                add_custom_command(OUTPUT "${CMAKE_BINARY_DIR}/menu/ARC${_N}.BIN"
                    COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_BINARY_DIR}/menu"
                    COMMAND "${CMAKE_COMMAND}" -E copy "${T3_ARCADE_MUSIC_DIR}/${_n}.bin" "${CMAKE_BINARY_DIR}/menu/ARC${_N}.BIN"
                    DEPENDS "${T3_ARCADE_MUSIC_DIR}/${_n}.bin" VERBATIM)
                list(APPEND _t3_arcade_music_files "${CMAKE_BINARY_DIR}/menu/ARC${_N}.BIN")
            endforeach()
            target_sources(tekken3_menu PRIVATE src/saturn/arcade_music.c)
            target_compile_definitions(tekken3_menu PRIVATE T3_ARCADE_MUSIC_TEST=1)
        endif()
        if(T3_ADX_MUSIC_DIR)
            foreach(_f ima.bin ima_meta.h)
                if(NOT EXISTS "${T3_ADX_MUSIC_DIR}/${_f}")
                    message(FATAL_ERROR "T3_ADX_MUSIC_DIR needs ${_f} from scripts/encode_adx_stream.py")
                endif()
            endforeach()
            get_filename_component(_t3_adx_dir "${T3_ADX_MUSIC_DIR}" ABSOLUTE)
            add_custom_command(OUTPUT "${CMAKE_BINARY_DIR}/menu/ADXMUSIC.BIN"
                COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_BINARY_DIR}/menu"
                COMMAND "${CMAKE_COMMAND}" -E copy "${_t3_adx_dir}/ima.bin" "${CMAKE_BINARY_DIR}/menu/ADXMUSIC.BIN"
                DEPENDS "${_t3_adx_dir}/ima.bin" VERBATIM)
            list(APPEND _t3_arcade_music_files "${CMAKE_BINARY_DIR}/menu/ADXMUSIC.BIN")
            target_sources(tekken3_menu PRIVATE src/saturn/adx_music.c)
            target_include_directories(tekken3_menu PRIVATE "${_t3_adx_dir}")
            target_compile_definitions(tekken3_menu PRIVATE T3_ADX_MUSIC_TEST=1)
        endif()
        # The Team Battle result's background (the scrolling banner), from the same record.
        if(T3_LOCAL_VS_RECORDS AND EXISTS "${T3_LOCAL_VS_RECORDS}/302.bin")
            add_custom_command(OUTPUT "${_t3_menu_gen}/TEAMBG.BIN"
                COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/pack_team_result_art.py"
                    --result "${T3_LOCAL_VS_RECORDS}/302.bin" --out "${_t3_menu_gen}"
                DEPENDS "${CMAKE_SOURCE_DIR}/scripts/pack_team_result_art.py"
                    "${CMAKE_SOURCE_DIR}/scripts/pack_menu_art.py" "${T3_LOCAL_VS_RECORDS}/302.bin" VERBATIM)
            list(APPEND _t3_stage_disc_files "${_t3_menu_gen}/TEAMBG.BIN")
            target_compile_definitions(tekken3_menu PRIVATE T3_TEAM_RESULT_ART=1)
        endif()
        # Tekken Force: with the private levels built, the menu starts FORCE.BIN (the real program).
        if(TARGET tekken3_force)
            target_sources(tekken3_menu PRIVATE src/game/psx_force_handoff.c src/game/force_progress.c src/saturn/force_save.c)
            target_compile_definitions(tekken3_menu PRIVATE T3_FORCE_PROGRAM=1)
            # The original result screen's picture, from result.ovl (USA record 302), when it is extracted.
            if(T3_LOCAL_VS_RECORDS AND EXISTS "${T3_LOCAL_VS_RECORDS}/302.bin")
                add_custom_command(OUTPUT "${_t3_menu_gen}/FORCEBG.BIN"
                    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/pack_force_result_art.py"
                        --result "${T3_LOCAL_VS_RECORDS}/302.bin" --out "${_t3_menu_gen}"
                    DEPENDS "${CMAKE_SOURCE_DIR}/scripts/pack_force_result_art.py"
                        "${CMAKE_SOURCE_DIR}/scripts/pack_menu_art.py" "${T3_LOCAL_VS_RECORDS}/302.bin" VERBATIM)
                list(APPEND _t3_stage_disc_files "${_t3_menu_gen}/FORCEBG.BIN")
                target_compile_definitions(tekken3_menu PRIVATE T3_FORCE_RESULT_ART=1)
            endif()
            list(APPEND _t3_stage_disc_files "${_t3_boss_gen}/BOSSPAK.BIN"
                "${T3_LOCAL_FORCE_LEVELS}/BOSS.BIN" "${T3_LOCAL_FORCE_LEVELS}/KEYS.BIN")
            add_custom_command(OUTPUT "${CMAKE_BINARY_DIR}/menu/FORCE.BIN"
                COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_BINARY_DIR}/menu"
                COMMAND "${CMAKE_COMMAND}" -E copy "$<TARGET_FILE_DIR:tekken3_force>/tekken3_force.app.bin"
                    "${CMAKE_BINARY_DIR}/menu/FORCE.BIN"
                DEPENDS tekken3_force VERBATIM)
            list(APPEND _t3_stage_disc_files "${CMAKE_BINARY_DIR}/menu/FORCE.BIN"
                ${_t3_pack_files}
                "${T3_LOCAL_FORCE_LEVELS}/LEV1.BIN" "${T3_LOCAL_FORCE_LEVELS}/LEV2.BIN" "${T3_LOCAL_FORCE_LEVELS}/LEV3.BIN"
                "${T3_LOCAL_FORCE_LEVELS}/LEV4.BIN" "${T3_LOCAL_FORCE_LEVELS}/TRIG.BIN" "${T3_LOCAL_FORCE_LEVELS}/TABLES.BIN"
                ${_t3_enemy_files}
                "${T3_LOCAL_FORCE_LEVELS}/BOSS.BIN" "${T3_LOCAL_FORCE_LEVELS}/KEYS.BIN" "${_t3_force_hud}"
                "${_t3_boss_gen}/BOSSPAK.BIN" ${_t3_item_files}
                "${_t3_menu_gen}/LOAD.BIN" "${T3_LOCAL_PSX_FORCED_REACTION}" ${_t3_force_sfx_files})
        elseif(TARGET tekken3_force_probe)
            target_sources(tekken3_menu PRIVATE src/game/psx_force_handoff.c src/game/force_progress.c src/saturn/force_save.c)
            target_compile_definitions(tekken3_menu PRIVATE T3_FORCE_PROGRAM=1)
            add_custom_command(OUTPUT "${CMAKE_BINARY_DIR}/menu/FORCE.BIN"
                COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_BINARY_DIR}/menu"
                COMMAND "${CMAKE_COMMAND}" -E copy "$<TARGET_FILE_DIR:tekken3_force_probe>/tekken3_force_probe.app.bin"
                    "${CMAKE_BINARY_DIR}/menu/FORCE.BIN"
                DEPENDS tekken3_force_probe VERBATIM)
            list(APPEND _t3_stage_disc_files "${CMAKE_BINARY_DIR}/menu/FORCE.BIN"
                "${T3_LOCAL_FORCE_LEVELS}/LEV1.BIN" "${T3_LOCAL_FORCE_LEVELS}/LEV2.BIN" "${T3_LOCAL_FORCE_LEVELS}/LEV3.BIN"
                "${T3_LOCAL_FORCE_LEVELS}/LEV4.BIN" "${T3_LOCAL_FORCE_LEVELS}/TRIG.BIN" "${T3_LOCAL_FORCE_LEVELS}/TABLES.BIN")
        endif()
        target_compile_options(tekken3_menu PRIVATE -Wall -Wextra -Os)
        target_link_libraries(tekken3_menu PRIVATE LibSaturn::Saturn)
        libsaturn_configure_executable(tekken3_menu)
        libsaturn_add_binary(tekken3_menu MAX_BYTES 983040)
        add_custom_command(OUTPUT "${CMAKE_BINARY_DIR}/menu/MENU.BIN"
            COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_BINARY_DIR}/menu"
            COMMAND "${CMAKE_COMMAND}" -E copy "$<TARGET_FILE_DIR:tekken3_menu>/tekken3_menu.app.bin"
                "${CMAKE_BINARY_DIR}/menu/MENU.BIN"
            DEPENDS tekken3_menu VERBATIM)
        list(APPEND _t3_stage_disc_files "${CMAKE_BINARY_DIR}/menu/MENU.BIN" ${_t3_menu_files}
            "${_t3_menu_gen}/MENUSFX.BIN" ${_t3_arcade_music_files})
        # The pre-fight VS screen; without its private records the fight keeps the plain loading screen.
        set(T3_LOCAL_VS_RECORDS "" CACHE PATH "Private USA BNS records 12-35 (makuma, face_b), as extracted by psx_disc_import.py")
        set(T3_LOCAL_ARCADE_OVERLAY "" CACHE FILEPATH "Private USA arcade.ovl record (BNS id 5)")
        # A boot-fighter test build skips the menu that shows it.
        if(T3_LOCAL_VS_RECORDS AND T3_LOCAL_ARCADE_OVERLAY AND NOT T3_BOOT_FIGHTERS)
            set(_t3_vs_gen "${CMAKE_BINARY_DIR}/generated/private_vs")
            set(_t3_vs_files "${_t3_vs_gen}/VSBG0.BIN" "${_t3_vs_gen}/VSBG1.BIN" "${_t3_vs_gen}/VSBG2.BIN" "${_t3_vs_gen}/VSBG3.BIN" "${_t3_vs_gen}/VSBG4.BIN"
                "${_t3_vs_gen}/VSPANEL.BIN" "${_t3_vs_gen}/VSTEXT.BIN")
            add_custom_command(OUTPUT ${_t3_vs_files} "${_t3_vs_gen}/vs_layout.h"
                COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/pack_vs_art.py"
                    --exe "${T3_LOCAL_HUD_EXE}" --arcade "${T3_LOCAL_ARCADE_OVERLAY}"
                    --records "${T3_LOCAL_VS_RECORDS}" --out "${_t3_vs_gen}"
                DEPENDS "${CMAKE_SOURCE_DIR}/scripts/pack_vs_art.py" "${CMAKE_SOURCE_DIR}/scripts/pack_menu_art.py"
                    "${T3_LOCAL_HUD_EXE}" "${T3_LOCAL_ARCADE_OVERLAY}" VERBATIM)
            target_sources(tekken3_saturn PRIVATE src/saturn/vs_screen.c "${_t3_vs_gen}/vs_layout.h")
            target_include_directories(tekken3_saturn PRIVATE "${_t3_vs_gen}")
            target_compile_definitions(tekken3_saturn PRIVATE T3_VS_SCREEN=1)
            # The menu composes and shows it; the fight only keeps it up.
            target_sources(tekken3_menu PRIVATE src/saturn/vs_screen.c src/saturn/vs_screen_compose.c "${_t3_vs_gen}/vs_layout.h")
            target_include_directories(tekken3_menu PRIVATE "${_t3_vs_gen}")
            target_compile_definitions(tekken3_menu PRIVATE T3_VS_SCREEN=1)
            # Mostly boot-time and per-event code, in a Work RAM High that has little room left.
            set_source_files_properties(src/saturn/vs_screen.c src/saturn/cold_data.c
                src/saturn/disc.c src/saturn/flipbook_burst.c src/saturn/combat_events.c src/saturn/sfx.c
                PROPERTIES COMPILE_OPTIONS "-Os")
            list(APPEND _t3_stage_disc_files ${_t3_vs_files})
        endif()
        set(_t3_disc_depends tekken3_menu ${_t3_intro_disc_target})
        set(_t3_select_wav_args "")
        set(_t3_select_wav_deps "")
        if(T3_STAGE_CDDA)
            # The original select music (XA stream 0x11) leads the CD-DA track: 60 s, then the stage theme.
            set(_t3_select_wav "${_t3_menu_gen}/select.wav")
            add_custom_command(OUTPUT "${_t3_select_wav}"
                COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/extract_select_music.py"
                    --exe "${T3_LOCAL_HUD_EXE}" --out "${_t3_select_wav}"
                DEPENDS "${CMAKE_SOURCE_DIR}/scripts/extract_select_music.py" "${T3_LOCAL_HUD_EXE}" VERBATIM)
            # The result screens' music (XA stream 0x12, the original's track 6) ends it: 80 s.
            set(_t3_result_wav "${_t3_menu_gen}/result.wav")
            add_custom_command(OUTPUT "${_t3_result_wav}"
                COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/extract_select_music.py"
                    --exe "${T3_LOCAL_HUD_EXE}" --stream 0x12 --seconds 80 --out "${_t3_result_wav}"
                DEPENDS "${CMAKE_SOURCE_DIR}/scripts/extract_select_music.py" "${T3_LOCAL_HUD_EXE}" VERBATIM)
            target_sources(tekken3_menu PRIVATE src/saturn/stage_cdda.c "${_t3_select_wav}" "${_t3_result_wav}")
            target_compile_definitions(tekken3_menu PRIVATE T3_STAGE_CDDA=1 T3_SELECT_CDDA_SECTORS=4500
                T3_RESULT_CDDA_SECTORS=6000)
            target_compile_definitions(tekken3_saturn PRIVATE T3_SELECT_CDDA_SECTORS=4500 T3_RESULT_CDDA_SECTORS=6000)
            set(_t3_select_wav_args --select-wav "${_t3_select_wav}" --result-wav "${_t3_result_wav}")
            set(_t3_select_wav_deps "${_t3_select_wav}" "${_t3_result_wav}")
        endif()
        target_sources(tekken3_saturn PRIVATE ${_t3_pack_files})
    endif()
    target_link_libraries(tekken3_saturn PRIVATE tekken3_fight LibSaturn::Saturn)
    target_compile_options(tekken3_saturn PRIVATE -Wall -Wextra -O2)
    # Which fighters the CPU plays in the attract fight. 2 gives emulators that
    # cannot press START a one-CPU fight to measure, with P1 neutral.
    set(T3_DEMO_CPU_MASK "3" CACHE STRING "CPU fighter mask of the attract fight")
    target_compile_definitions(tekken3_saturn PRIVATE T3_DEMO_CPU_MASK=${T3_DEMO_CPU_MASK}u)
    # Measurement builds: the attract fight always plays this pair ("p1,p2", fighter ids),
    # so an A/B of two builds draws the same fighters on the same stage.
    set(T3_DEMO_PAIR "" CACHE STRING "Test builds: fixed attract fight pair, empty for the rotation")
    if(T3_DEMO_PAIR)
        target_compile_definitions(tekken3_menu PRIVATE T3_DEMO_PAIR=${T3_DEMO_PAIR})
    endif()
    # Test builds: Gon's records run his fire breath, breath cloud, flame and gas descriptors in turn (psx_match_effects.c),
    # so the fire pool's objects are seen in a fight without the AI choosing those moves. Pair it with T3_DEMO_PAIR=17,0.
    option(T3_TEST_GON_FX "Test: Gon's breath, cloud, flame and gas descriptors run in turn in the fight" OFF)
    if(T3_TEST_GON_FX)
        target_compile_definitions(tekken3_fight PRIVATE T3_TEST_GON_FX=1)
    endif()
    # Test builds: a cold boot opens the Tekken Force result with sample values and these result flags
    # (7 keys, 8 saved Doctor B., 16 the boss list), so the screen is seen without playing four levels.
    set(T3_FORCE_RESULT_PROBE "" CACHE STRING "Test builds: Tekken Force result flags shown at a cold boot")
    if(T3_FORCE_RESULT_PROBE)
        target_compile_definitions(tekken3_menu PRIVATE T3_FORCE_RESULT_PROBE=${T3_FORCE_RESULT_PROBE})
    endif()
    # Test builds: the title opens a Survival result with this many wins, then the ranking (with the name entry for
    # a top-ten place; 0 wins shows the three pages).
    set(T3_RANKING_PROBE "" CACHE STRING "Test builds: Survival wins of a sample result shown at the title")
    if(NOT T3_RANKING_PROBE STREQUAL "")
        target_compile_definitions(tekken3_menu PRIVATE T3_RANKING_PROBE=${T3_RANKING_PROBE}u)
    endif()
    # Test builds: these arcade clears (a bit per character id) are added to the saved ones when the menu starts,
    # so the next clear reaches a late unlock step without playing every run (0xF7FF and a Kuma clear make 16: Tiger).
    set(T3_UNLOCK_PROBE_CLEARED "" CACHE STRING "Test builds: arcade clears added at start-up, as a hex mask")
    if(NOT T3_UNLOCK_PROBE_CLEARED STREQUAL "")
        target_compile_definitions(tekken3_menu PRIVATE T3_UNLOCK_PROBE_CLEARED=${T3_UNLOCK_PROBE_CLEARED}u)
    endif()
    option(T3_LADDER_SELFTEST "Test builds: every arcade ladder fight counts as won once round 1 has begun" OFF)
    set(T3_LADDER_SELFTEST_STAGE "0" CACHE STRING "Test builds: the ladder fight (0-9) a new run starts at")
    if(T3_FIGHTER_PACKS)
        # Ladder fight 10: the Ogre scene runs in this program (PHASE_OGRE) before the reload against True Ogre.
        # A bench disc with probes only plays the attract fight and leaves it out: the probes need the room.
        if(T3_BENCH STREQUAL "" OR NOT T3_BENCH_PROBE)
            target_compile_definitions(tekken3_saturn PRIVATE T3_OGRE_SCENE=1)
        endif()
        # Its code needs Work RAM High: the Master stack's deepest point was 10,940 bytes in arcade fights
        # (main.c T3_STACK_PAINT, 2026-11) and 10,944 in the attract fights (2026-12-05, Ymir, 16,600 fields),
        # so 12.5 KB of the SDK's 16 KB reserve keep a 1.8 KB margin.
        target_link_options(tekken3_saturn PRIVATE -Wl,--defsym=__stack_reserve=0x3200)
    endif()
    if(T3_SH2_KERNEL_VERIFY)
        target_compile_definitions(tekken3_saturn PRIVATE T3_KERNEL_VERIFY_FUZZ=1)
    endif()
    if(T3_LADDER_SELFTEST)
        target_compile_definitions(tekken3_saturn PRIVATE T3_LADDER_SELFTEST=1)
        target_compile_definitions(tekken3_menu PRIVATE T3_LADDER_SELFTEST_STAGE=${T3_LADDER_SELFTEST_STAGE})
        # The run's fighter and costume as character * 4 + costume (34 is Tiger, 45 Panda); empty for the pick.
        set(T3_LADDER_SELFTEST_KEY "" CACHE STRING "Test builds: the arcade run's costume key")
        if(NOT T3_LADDER_SELFTEST_KEY STREQUAL "")
            target_compile_definitions(tekken3_menu PRIVATE T3_LADDER_SELFTEST_KEY=${T3_LADDER_SELFTEST_KEY}u)
        endif()
    endif()
    # Whole fields wasted after each image, to stand in for a slower console.
    set(T3_SLOW_IMAGE_FIELDS "0" CACHE STRING "Fields wasted per image to imitate a slower console")
    if(T3_SLOW_IMAGE_FIELDS GREATER 0)
        target_compile_definitions(tekken3_saturn PRIVATE T3_SLOW_IMAGE_FIELDS=${T3_SLOW_IMAGE_FIELDS}u)
    endif()
    # Turns a CPU's cache off, to stand in for a loader that left it off:
    # bit 0 the Master before sat_init, bit 1 the Slave once it runs.
    set(T3_TEST_CACHE_OFF "0" CACHE STRING "CPUs whose cache a test build turns off")
    target_compile_definitions(tekken3_saturn PRIVATE T3_TEST_CACHE_OFF=${T3_TEST_CACHE_OFF}u)
    libsaturn_configure_executable(tekken3_saturn)
    libsaturn_add_binary(tekken3_saturn MAX_BYTES 983040)
    # Tekken Ball (docs/TEKKEN_BALL_PLAN.md): BALL.BIN is this fight program again, without Practice (its code and data, about
    # 42 KB, are what the court, the ball and the HUD need: the high Work RAM image has no slack), started by the menu with the
    # fight's boot argument (ARG_BALL). Needs the private ball data (scripts/extract_ball_data.py) and the court's pictures
    # (scripts/export_ball_stage_pictures.py).
    set(T3_LOCAL_BALL_DATA "" CACHE FILEPATH "Private Tekken Ball data C source (scripts/extract_ball_data.py)")
    set(T3_LOCAL_BALL_PICTURES "" CACHE PATH "Private stage 19 pictures (scripts/export_ball_stage_pictures.py: the stages/v folder)")
    if(T3_LOCAL_BALL_DATA AND T3_LOCAL_BALL_PICTURES AND T3_VDP2_FLOOR)
        # The ball's hooks in the shared match, camera, AI and hit code exist only under T3_PSX_BALL: BALL.BIN links this variant of the
        # library, so the fight program's code is the stock code (the hooks cost it 2.9% of its draws when they were compiled in).
        get_target_property(_t3_lib_sources tekken3_fight SOURCES)
        add_library(tekken3_fight_ball STATIC ${_t3_lib_sources})
        foreach(_t3_prop COMPILE_DEFINITIONS COMPILE_OPTIONS INCLUDE_DIRECTORIES)
            get_target_property(_t3_value tekken3_fight ${_t3_prop})
            if(_t3_value)
                set_property(TARGET tekken3_fight_ball PROPERTY ${_t3_prop} ${_t3_value})
            endif()
        endforeach()
        target_include_directories(tekken3_fight_ball PUBLIC "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/src/game>")
        target_compile_definitions(tekken3_fight_ball PUBLIC T3_PSX_BALL=1)
        # The fight library's PUBLIC definitions shape structs the program shares with it (T3_PSX_HAND_CHANNELS adds config fields):
        # BALL.BIN must see the same ones, or the program and the library disagree on t3_psx_match_config_t.
        get_target_property(_t3_fight_public tekken3_fight INTERFACE_COMPILE_DEFINITIONS)
        if(_t3_fight_public)
            target_compile_definitions(tekken3_fight_ball PUBLIC ${_t3_fight_public})
        endif()
        # Ball's Work RAM High has no room for the simulation profile's instrumentation.
        get_target_property(_t3_ball_lib_defs tekken3_fight_ball COMPILE_DEFINITIONS)
        if(_t3_ball_lib_defs)
            # Nor for the kernel checks: the main program's verify build runs them (Ball runs the same kernels).
            list(FILTER _t3_ball_lib_defs EXCLUDE REGEX "^T3_(SIM_PROFILE|POSE_HELPER_VERIFY|BENCH_KERNELS|SH2_KERNEL_VERIFY)")
            set_property(TARGET tekken3_fight_ball PROPERTY COMPILE_DEFINITIONS ${_t3_ball_lib_defs})
        endif()
        get_target_property(_t3_ball_sources tekken3_saturn SOURCES)
        # The court uses STG19.BIN and Ball has its own tight High WRAM budget.
        list(REMOVE_ITEM _t3_ball_sources src/saturn/arcade_cart.c)
        list(FILTER _t3_ball_sources EXCLUDE REGEX "practice_(icons|font|hud)\\.c$|practice-(commands|combos)\\.c$")
        # A replayed input fixture drives the versus program only; it would cost BALL.BIN High WRAM.
        list(FILTER _t3_ball_sources EXCLUDE REGEX "t3_private_input_tape\\.h$")
        # The frame timeline measures the versus fight only.
        list(FILTER _t3_ball_sources EXCLUDE REGEX "frame_timeline\\.c$|bench_kernels\\.c$")
        # The ball's own sounds (raw codes, key bank 3) join the versus sounds in BSFX.BIN (74 KB more of Sound RAM, Ball only:
        # the versus SFX.BIN stays as it is)
        set(_t3_ball_sfx_gen "")
        if(_t3_sfx_gen)
            set(_t3_ball_sfx_gen "${CMAKE_BINARY_DIR}/generated/ball_sfx")
            add_custom_command(OUTPUT "${_t3_ball_sfx_gen}/BSFX.BIN" "${_t3_ball_sfx_gen}/t3_local_sfx.h"
                COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/extract_psx_sfx.py" --with-ball
                    --exe "${T3_LOCAL_SFX}/SLUS_004.02" --out "${_t3_ball_sfx_gen}/tables" --generated "${_t3_ball_sfx_gen}"
                    ${_t3_sfx_voice_args}
                COMMAND "${CMAKE_COMMAND}" -E rename "${_t3_ball_sfx_gen}/SFX.BIN" "${_t3_ball_sfx_gen}/BSFX.BIN"
                DEPENDS "${CMAKE_SOURCE_DIR}/scripts/extract_psx_sfx.py" "${T3_LOCAL_SFX}/SLUS_004.02" ${_t3_sfx_voice_inputs} VERBATIM)
            list(TRANSFORM _t3_ball_sources REPLACE "^${_t3_sfx_gen}/t3_local_sfx\\.h$" "${_t3_ball_sfx_gen}/t3_local_sfx.h")
        endif()
        list(REMOVE_ITEM _t3_ball_sources src/saturn/pose_helper.c)
        # The boot fuzz runs in the main program; Ball keeps the per-call checks.
        list(REMOVE_ITEM _t3_ball_sources src/saturn/kernel_verify.c)
        add_executable(tekken3_ball ${_t3_ball_sources} src/saturn/ball_render.c src/saturn/ball_hud_art.c "${T3_LOCAL_BALL_DATA}")
        foreach(_t3_prop COMPILE_DEFINITIONS COMPILE_OPTIONS INCLUDE_DIRECTORIES LINK_LIBRARIES LINK_OPTIONS)
            get_target_property(_t3_value tekken3_saturn ${_t3_prop})
            if(_t3_value)
                set_property(TARGET tekken3_ball PROPERTY ${_t3_prop} ${_t3_value})
            endif()
        endforeach()
        get_target_property(_t3_ball_defs tekken3_ball COMPILE_DEFINITIONS)
        list(REMOVE_ITEM _t3_ball_defs T3_ARCADE_CART=1)
        list(REMOVE_ITEM _t3_ball_defs T3_REPLAY_INPUT_TAPE=1 T3_OGRE_SCENE=1)   # the Ogre scene is the arcade's
        list(REMOVE_ITEM _t3_ball_defs T3_KERNEL_VERIFY_FUZZ=1)
        list(REMOVE_ITEM _t3_ball_defs T3_FRAME_TIMELINE=1 T3_PC_SAMPLE=1)   # the timeline measures the versus fight only
        list(FILTER _t3_ball_defs EXCLUDE REGEX "^T3_SIM_PROFILE")
        # Ball's Work RAM High has no room for the base skeleton cache.
        list(FILTER _t3_ball_defs EXCLUDE REGEX "^T3_STATIC_BASE_CACHE")
        # Nor for the pose helper's Master data (src/saturn/pose_helper.c).
        list(REMOVE_ITEM _t3_ball_defs T3_POSE_HELPER=1)
        # Nor for the Master's whole-actor path (36 bytes over with it).
        list(REMOVE_ITEM _t3_ball_defs T3_MASTER_WHOLE_ACTOR=1 T3_HIGH_WORK_BUFFERS=1)
        list(FILTER _t3_ball_defs EXCLUDE REGEX "^T3_BENCH(_PROBE|_KERNELS|_INSN)?=")   # the bench measures the attract fight only
        set_property(TARGET tekken3_ball PROPERTY COMPILE_DEFINITIONS ${_t3_ball_defs})
        get_target_property(_t3_ball_link tekken3_ball LINK_OPTIONS)
        if(_t3_ball_link)
            list(FILTER _t3_ball_link EXCLUDE REGEX "__stack_reserve")
            # Its code needs 768 bytes of the SDK's 16 KB reserve (the store-saving pose and hit paths of
            # 2026-12-13 added 84 bytes); the fight runs with less (0x3400).
            list(APPEND _t3_ball_link -Wl,--defsym=__stack_reserve=0x3d00)
            set_property(TARGET tekken3_ball PROPERTY LINK_OPTIONS ${_t3_ball_link})
        endif()
        get_target_property(_t3_link_depends tekken3_saturn LINK_DEPENDS)
        if(_t3_link_depends)
            set_property(TARGET tekken3_ball PROPERTY LINK_DEPENDS ${_t3_link_depends})
        endif()
        if(_t3_ball_sfx_gen)
            get_target_property(_t3_ball_includes tekken3_ball INCLUDE_DIRECTORIES)
            list(TRANSFORM _t3_ball_includes REPLACE "^${_t3_sfx_gen}$" "${_t3_ball_sfx_gen}")
            set_property(TARGET tekken3_ball PROPERTY INCLUDE_DIRECTORIES ${_t3_ball_includes})
            target_compile_definitions(tekken3_ball PRIVATE T3_SFX_FILE="BSFX.BIN")
            list(APPEND _t3_stage_disc_files "${_t3_ball_sfx_gen}/BSFX.BIN")
        endif()
        get_target_property(_t3_ball_libs tekken3_ball LINK_LIBRARIES)
        list(TRANSFORM _t3_ball_libs REPLACE "^tekken3_fight$" "tekken3_fight_ball")
        set_property(TARGET tekken3_ball PROPERTY LINK_LIBRARIES ${_t3_ball_libs})
        target_compile_definitions(tekken3_ball PRIVATE T3_BALL_PROGRAM=1 T3_PSX_BALL=1)
        # A test build of BALL.BIN alone: start straight into this pair and ball type (run it on the probe with --bin).
        set(T3_BALL_BOOT_FIGHTERS "" CACHE STRING "Test: BALL.BIN starts straight into this pair of character ids and ball type, e.g. 0;17;0")
        if(T3_BALL_BOOT_FIGHTERS)
            list(GET T3_BALL_BOOT_FIGHTERS 0 _t3_bb0)
            list(GET T3_BALL_BOOT_FIGHTERS 1 _t3_bb1)
            list(GET T3_BALL_BOOT_FIGHTERS 2 _t3_bb2)
            target_compile_definitions(tekken3_ball PRIVATE T3_BOOT_FIGHTER_0=${_t3_bb0} T3_BOOT_FIGHTER_1=${_t3_bb1}
                T3_BOOT_BALL_TYPE=${_t3_bb2})
        endif()
        option(T3_BALL_TEST_POINT "Test: BALL.BIN shows a point's flash (kind 2) and a set ball's pulse (kind 4) every five seconds" OFF)
        if(T3_BALL_TEST_POINT)
            target_compile_definitions(tekken3_ball PRIVATE T3_BALL_TEST_POINT=1)
            if(TARGET tekken3_fight_ball)
                target_compile_definitions(tekken3_fight_ball PRIVATE T3_BALL_TEST_POINT=1)   # ball_game.c forces the point
            endif()
        endif()
        # Test builds: at tick 600 of the ball fight a ball charged by fighter 1 touches fighter 0, and fighter 0's reaction is
        # logged in g_t3_charged_log (ball_game.c): the Ymir side of the charged-hit comparison.
        option(T3_BALL_TEST_CHARGED "Test: a forced charged ball touch on fighter 0 at tick 600 of the ball fight, logged" OFF)
        set(T3_BALL_TEST_CHARGE 50 CACHE STRING "With T3_BALL_TEST_CHARGED: the forced ball's charge (100 or more is the lethal hit)")
        # The log's rows (44 bytes each) share Work RAM High with the ball's replay ring and the test's code: 20 do not fit.
        set(T3_BALL_TEST_CHARGED_FRAMES 8 CACHE STRING "With T3_BALL_TEST_CHARGED: ticks logged from the touch")
        if(T3_BALL_TEST_CHARGED AND TARGET tekken3_fight_ball)
            target_compile_definitions(tekken3_fight_ball PRIVATE T3_BALL_TEST_CHARGED=1 T3_BALL_TEST_CHARGE=${T3_BALL_TEST_CHARGE}
                T3_BALL_TEST_CHARGED_FRAMES=${T3_BALL_TEST_CHARGED_FRAMES}u)
        endif()
        # With T3_BALL_TEST_CHARGED: the touched fighter's powerTimer runs before the touch, so its guard is 0 (the unguarded charged hit).
        option(T3_BALL_TEST_UNGUARDED "Test: the charged touch of T3_BALL_TEST_CHARGED on an unguarded fighter 0 (powerTimer)" OFF)
        if(T3_BALL_TEST_CHARGED AND T3_BALL_TEST_UNGUARDED AND TARGET tekken3_fight_ball)
            target_compile_definitions(tekken3_fight_ball PRIVATE T3_BALL_TEST_UNGUARDED=1)
        endif()
        libsaturn_configure_executable(tekken3_ball)
        libsaturn_add_binary(tekken3_ball MAX_BYTES 983040)
        add_custom_command(OUTPUT "${CMAKE_BINARY_DIR}/menu/BALL.BIN"
            COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_BINARY_DIR}/menu"
            COMMAND "${CMAKE_COMMAND}" -E copy "$<TARGET_FILE_DIR:tekken3_ball>/tekken3_ball.app.bin"
                "${CMAKE_BINARY_DIR}/menu/BALL.BIN"
            DEPENDS tekken3_ball VERBATIM)
        set(_t3_ball_gen "${CMAKE_BINARY_DIR}/generated/private_ball")
        add_custom_command(OUTPUT "${_t3_ball_gen}/STG19.BIN"
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/build_ball_stage.py"
                --pictures "${T3_LOCAL_BALL_PICTURES}" --exe "${T3_LOCAL_HUD_EXE}" --out "${_t3_ball_gen}"
            DEPENDS "${CMAKE_SOURCE_DIR}/scripts/build_ball_stage.py" "${CMAKE_SOURCE_DIR}/scripts/build_stage_packs.py"
                "${CMAKE_SOURCE_DIR}/src/game/stage_format.h" "${T3_LOCAL_BALL_PICTURES}/tiles.png"
                "${T3_LOCAL_BALL_PICTURES}/floor.png" "${T3_LOCAL_HUD_EXE}" VERBATIM)
        # The HOW TO page (the pause menu's page 4): the retail picture, private
        add_custom_command(OUTPUT "${_t3_ball_gen}/HOWTO.BIN"
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/pack_ball_howto.py"
                --picture "${T3_LOCAL_BALL_PICTURES}/how_to.png" --out "${_t3_ball_gen}"
            DEPENDS "${CMAKE_SOURCE_DIR}/scripts/pack_ball_howto.py" "${T3_LOCAL_BALL_PICTURES}/how_to.png" VERBATIM)
        # The type page's spinning ball (the original's select screen turns it): rendered from the private ball data
        string(REGEX REPLACE "\\.c$" ".bin" _t3_ball_blob "${T3_LOCAL_BALL_DATA}")
        add_custom_command(OUTPUT "${_t3_ball_gen}/BALLSPIN.BIN" "${_t3_ball_gen}/BALLSML.BIN"
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/pack_ball_spin.py"
                --data "${_t3_ball_blob}" --out "${_t3_ball_gen}"
            DEPENDS "${CMAKE_SOURCE_DIR}/scripts/pack_ball_spin.py" "${_t3_ball_blob}" VERBATIM)
        # The HUD's mode line (TEKKEN BALL and the coin prompt in the original's font 0) and the power gauges' art, from the
        # USA executable
        add_custom_command(OUTPUT "${_t3_ball_gen}/BHUD.BIN"
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/extract_ball_hud.py"
                --exe "${T3_LOCAL_HUD_EXE}" --out "${_t3_ball_gen}/BHUD.BIN"
            DEPENDS "${CMAKE_SOURCE_DIR}/scripts/extract_ball_hud.py" "${CMAKE_SOURCE_DIR}/scripts/extract_psx_hud.py"
                "${T3_LOCAL_HUD_EXE}" VERBATIM)
        # The pause menu's COMMAND page reads the fighters' command lists (the practice blob, 9 KB) from the disc: the program has no room for them
        set(_t3_ball_commands "")
        if(T3_LOCAL_PRACTICE_COMMANDS)
            string(REGEX REPLACE "\\.c$" ".bin" _t3_command_blob "${T3_LOCAL_PRACTICE_COMMANDS}")
            if(EXISTS "${_t3_command_blob}")
                add_custom_command(OUTPUT "${_t3_ball_gen}/CMDLIST.BIN"
                    COMMAND "${CMAKE_COMMAND}" -E copy "${_t3_command_blob}" "${_t3_ball_gen}/CMDLIST.BIN"
                    DEPENDS "${_t3_command_blob}" VERBATIM)
                set(_t3_ball_commands "${_t3_ball_gen}/CMDLIST.BIN")
            endif()
        endif()
        set_source_files_properties(src/saturn/ball_render.c PROPERTIES COMPILE_OPTIONS "-Os")
        list(APPEND _t3_stage_disc_files "${CMAKE_BINARY_DIR}/menu/BALL.BIN" "${_t3_ball_gen}/STG19.BIN" "${_t3_ball_gen}/HOWTO.BIN"
            "${_t3_ball_gen}/BALLSPIN.BIN" "${_t3_ball_gen}/BALLSML.BIN" "${_t3_ball_gen}/BHUD.BIN" ${_t3_ball_commands})
        if(TARGET tekken3_menu)
            target_sources(tekken3_menu PRIVATE src/game/ball_flow.c src/game/ball_progress.c src/saturn/ball_save.c)
            target_compile_definitions(tekken3_menu PRIVATE T3_BALL_PROGRAM=1)   # the menu offers TEKKEN BALL
        endif()
        set(T3_BALL_TEST_DISC OFF CACHE BOOL "Also build a disc that boots BALL.BIN directly (with T3_BOOT_FIGHTERS: straight into a match)")
    endif()
    set(T3_BOOT_PAYLOADS "" CACHE FILEPATH "Optional LibSaturn native boot payload manifest")
    set(_t3_boot_payload_args "")
    if(T3_BOOT_PAYLOADS)
        if(NOT EXISTS "${T3_BOOT_PAYLOADS}")
            message(FATAL_ERROR "T3_BOOT_PAYLOADS manifest does not exist")
        endif()
        list(APPEND _t3_boot_payload_args BOOT_PAYLOADS "${T3_BOOT_PAYLOADS}")
    endif()
    if(T3_HW_DIAGNOSTICS AND TARGET tekken3_intro)
        # The files the CD read test reads, by their disc names, and the movies whose signatures it shows.
        set(_t3_diag_names LSINTRO.MOV STG08.BIN F00.BIN F05.BIN MOTION.BIN TITLEBG.BIN)
        set(_t3_diag_files "")
        foreach(_name IN LISTS _t3_diag_names)
            set(_found "")
            foreach(_file IN LISTS _t3_stage_disc_files)
                get_filename_component(_base "${_file}" NAME)
                string(TOUPPER "${_base}" _base)
                if(_base STREQUAL _name AND NOT _found)
                    set(_found "${_file}")
                endif()
            endforeach()
            if(NOT _found)
                message(FATAL_ERROR "T3_HW_DIAGNOSTICS: ${_name} is not on the disc")
            endif()
            list(APPEND _t3_diag_files "${_found}")
        endforeach()
        set(_t3_diag_movie_args "")
        foreach(_movie IN LISTS _t3_intro_movies)
            get_filename_component(_base "${_movie}" NAME)
            if(_base MATCHES "^(LS)?INTRO\\.MOV$")
                list(APPEND _t3_diag_movie_args --movie "${_movie}")
            endif()
        endforeach()
        add_custom_command(OUTPUT "${CMAKE_BINARY_DIR}/menu/DIAGSUM.BIN"
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/make_disc_checksums.py"
                --out "${CMAKE_BINARY_DIR}/menu/DIAGSUM.BIN" ${_t3_diag_movie_args} ${_t3_diag_files}
            DEPENDS "${CMAKE_SOURCE_DIR}/scripts/make_disc_checksums.py" ${_t3_diag_files} ${_t3_intro_movies}
            VERBATIM)
        list(APPEND _t3_stage_disc_files "${CMAKE_BINARY_DIR}/menu/DIAGSUM.BIN")
    endif()
    libsaturn_add_disc(tekken3_saturn NAME tekken3_saturn
        IP_TEMPLATE_KIND native ${_t3_boot_payload_args} ROOT_FILES ${_t3_stage_disc_files}
        DEPENDS ${_t3_disc_depends} ALL)
    if(TARGET tekken3_ball AND T3_BALL_TEST_DISC)
        libsaturn_add_disc(tekken3_ball NAME tekken3_ball
            IP_TEMPLATE_KIND native ROOT_FILES ${_t3_stage_disc_files}
            DEPENDS ${_t3_disc_depends} ALL)
    endif()
    if(T3_STAGE_CDDA)
        add_custom_command(
            OUTPUT "${CMAKE_BINARY_DIR}/disc/tekken3.cue" "${CMAKE_BINARY_DIR}/disc/tekken3.bin"
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/build_stage_cdda_disc.py"
                --build "${CMAKE_BINARY_DIR}" --wav "${T3_STAGE_CDDA_WAV}" ${_t3_select_wav_args}
                --libsaturn "${LIBSATURN_SOURCE_DIR}" --force
            DEPENDS tekken3_saturn_disc "${CMAKE_BINARY_DIR}/disc/tekken3_saturn.cue" "${T3_STAGE_CDDA_WAV}"
                ${_t3_select_wav_deps}
                "${CMAKE_SOURCE_DIR}/scripts/build_stage_cdda_disc.py"
                "${CMAKE_SOURCE_DIR}/scripts/build_cd_audio.py"
                "${CMAKE_SOURCE_DIR}/scripts/convert_cd_audio.py"
                "${LIBSATURN_SOURCE_DIR}/tools/iso_to_raw.py"
            VERBATIM COMMENT "Build private mixed-mode CD-audio disc")
        add_custom_target(tekken3_saturn_mixed_disc ALL
            DEPENDS "${CMAKE_BINARY_DIR}/disc/tekken3.cue" "${CMAKE_BINARY_DIR}/disc/tekken3.bin")
    endif()
else()
    find_path(T3_SATURN_MATH_INCLUDE_DIR saturn/int_math.h
        HINTS "${LIBSATURN_SOURCE_DIR}/include" "$ENV{LIBSATURN_PREFIX}/include"
              "${CMAKE_SOURCE_DIR}/../lib-saturn/include"
              "${CMAKE_SOURCE_DIR}/.external/libsaturn/include")
    if(NOT T3_SATURN_MATH_INCLUDE_DIR)
        message(FATAL_ERROR "Set T3_SATURN_MATH_INCLUDE_DIR to the LibSaturn include directory (standalone integer math; no target toolchain needed).")
    endif()
    # PUBLIC: psx_pose.h uses LibSaturn's GTE matrix (saturn/gte.h).
    target_include_directories(tekken3_fight PUBLIC "${T3_SATURN_MATH_INCLUDE_DIR}")
    target_compile_definitions(tekken3_fight PUBLIC T3_PSX_BALL=1)   # the host's tests exercise the ball's hooks
    target_include_directories(tekken3_fight_force PUBLIC "${T3_SATURN_MATH_INCLUDE_DIR}")
    # Explicit local-only replay against private generated assets. Public CI
    # leaves this empty and neither compiles nor downloads retail data.
    set(T3_PRIVATE_REPLAY_ASSET_DIR "" CACHE PATH "Configured private Saturn build used by the native match replay evaluator")
    if(T3_PRIVATE_REPLAY_ASSET_DIR)
        set(_replay_logic "${T3_PRIVATE_REPLAY_ASSET_DIR}/generated/private_logic")
        set(_replay_character "${T3_PRIVATE_REPLAY_ASSET_DIR}/generated/characters")
        if(NOT EXISTS "${_replay_logic}/t3_local_divmot.c" OR
           NOT EXISTS "${_replay_character}/t3_generated_character.c")
            message(FATAL_ERROR "Private replay requires previously generated original logic and character data")
        endif()
        set(_replay_second "")
        if(EXISTS "${_replay_logic}/t3_local_second.c")
            set(_replay_second "${_replay_logic}/t3_local_second.c")
        endif()
        add_executable(t3_match_replay_eval tools/psx_match_replay_eval.c
            "${_replay_logic}/t3_local_divmot.c" ${_replay_second} "${_replay_character}/t3_generated_character.c")
        target_include_directories(t3_match_replay_eval PRIVATE "${_replay_logic}" "${_replay_character}")
        target_link_libraries(t3_match_replay_eval PRIVATE tekken3_fight)
        target_compile_options(t3_match_replay_eval PRIVATE -Wall -Wextra -Werror)
    endif()
    include(CTest)
    if(BUILD_TESTING)
        add_executable(test_psx_vertex_exchange tests/test_psx_vertex_exchange.c)
        target_link_libraries(test_psx_vertex_exchange PRIVATE tekken3_fight)
        target_compile_options(test_psx_vertex_exchange PRIVATE -Wall -Wextra -Werror -UNDEBUG)
        add_test(NAME ps1_vertex_exchange_bounds COMMAND test_psx_vertex_exchange)
        add_executable(test_psx_flipbook tests/test_psx_flipbook.c)
        target_link_libraries(test_psx_flipbook PRIVATE tekken3_fight)
        target_compile_options(test_psx_flipbook PRIVATE -Wall -Wextra -Werror -UNDEBUG)
        add_test(NAME ps1_flipbook_state COMMAND test_psx_flipbook)
        add_executable(test_psx_particle_tile tests/test_psx_particle_tile.c)
        target_link_libraries(test_psx_particle_tile PRIVATE tekken3_fight)
        target_compile_options(test_psx_particle_tile PRIVATE -Wall -Wextra -Werror -UNDEBUG)
        add_test(NAME ps1_particle_diagnostic_tiles COMMAND test_psx_particle_tile)
        add_executable(test_psx_effect_fire tests/test_psx_effect_fire.c)
        target_link_libraries(test_psx_effect_fire PRIVATE tekken3_fight)
        target_compile_options(test_psx_effect_fire PRIVATE -Wall -Wextra -Werror -UNDEBUG)
        add_test(NAME psx_effect_fire COMMAND test_psx_effect_fire)
        add_executable(test_select_grid tests/test_select_grid.c)
        target_link_libraries(test_select_grid PRIVATE tekken3_fight)
        target_compile_options(test_select_grid PRIVATE -Wall -Wextra -Werror -UNDEBUG)
        add_test(NAME character_select_grid COMMAND test_select_grid)
        add_executable(test_run_rules tests/test_run_rules.c)
        target_link_libraries(test_run_rules PRIVATE tekken3_fight)
        target_compile_options(test_run_rules PRIVATE -Wall -Wextra -Werror -UNDEBUG)
        add_test(NAME survival_time_attack_rules COMMAND test_run_rules)
        add_executable(test_run_records tests/test_run_records.c)
        target_link_libraries(test_run_records PRIVATE tekken3_fight)
        target_compile_options(test_run_records PRIVATE -Wall -Wextra -Werror -UNDEBUG)
        add_test(NAME run_records_pack_and_rules COMMAND test_run_records)
        add_executable(test_name_entry tests/test_name_entry.c)
        target_link_libraries(test_name_entry PRIVATE tekken3_fight)
        target_compile_options(test_name_entry PRIVATE -Wall -Wextra -Werror -UNDEBUG)
        add_test(NAME ranking_name_entry COMMAND test_name_entry)
        add_executable(test_unlocks tests/test_unlocks.c)
        target_link_libraries(test_unlocks PRIVATE tekken3_fight)
        target_compile_options(test_unlocks PRIVATE -Wall -Wextra -Werror -UNDEBUG)
        add_test(NAME arcade_unlocks COMMAND test_unlocks)
        add_executable(test_arcade_ladder tests/test_arcade_ladder.c)
        target_link_libraries(test_arcade_ladder PRIVATE tekken3_fight)
        target_compile_options(test_arcade_ladder PRIVATE -Wall -Wextra -Werror -UNDEBUG)
        add_test(NAME arcade_ladder_rules COMMAND test_arcade_ladder)
        add_executable(test_psx_face_preflight tests/test_psx_face_preflight.c)
        target_link_libraries(test_psx_face_preflight PRIVATE tekken3_fight)
        target_compile_options(test_psx_face_preflight PRIVATE -Wall -Wextra -Werror -UNDEBUG)
        add_test(NAME saturn_face_preflight_equivalence COMMAND test_psx_face_preflight)
        add_executable(test_psx_particle_snapshot tests/test_psx_particle_snapshot.c)
        target_link_libraries(test_psx_particle_snapshot PRIVATE tekken3_fight)
        target_compile_options(test_psx_particle_snapshot PRIVATE -Wall -Wextra -Werror -UNDEBUG)
        add_test(NAME ps1_particle_snapshot COMMAND test_psx_particle_snapshot)
        add_executable(test_psx_particle_assets tests/test_psx_particle_assets.c)
        target_link_libraries(test_psx_particle_assets PRIVATE tekken3_fight)
        target_compile_options(test_psx_particle_assets PRIVATE -Wall -Wextra -Werror -UNDEBUG)
        add_test(NAME ps1_particle_asset_reader COMMAND test_psx_particle_assets
            "${CMAKE_SOURCE_DIR}/assets/imported/tekken3-usa/particles/EFFECTS.BIN")
        add_executable(test_world_pose_cache tests/test_world_pose_cache.c)
        target_link_libraries(test_world_pose_cache PRIVATE tekken3_fight)
        target_compile_options(test_world_pose_cache PRIVATE -UNDEBUG -Wall -Wextra -Werror)
        add_test(NAME world_pose_cache_exact_and_bounded COMMAND test_world_pose_cache)
        add_executable(test_branch_input_filter tests/test_branch_input_filter.c)
        target_link_libraries(test_branch_input_filter PRIVATE tekken3_fight)
        target_compile_options(test_branch_input_filter PRIVATE -UNDEBUG -Wall -Wextra -Werror)
        add_test(NAME branch_input_filter_order_and_fallback COMMAND test_branch_input_filter)
        add_executable(test_compiled_renderer tests/test_compiled_renderer.c
            src/saturn/compiled_renderer.c src/saturn/psx_skin_bridge.c)
        target_include_directories(test_compiled_renderer PRIVATE src/saturn src/game
            "${T3_SATURN_MATH_INCLUDE_DIR}")
        target_compile_options(test_compiled_renderer PRIVATE -Wall -Wextra -Werror)
        add_test(NAME compiled_renderer_exact_arithmetic COMMAND test_compiled_renderer)
        add_executable(test_psx_skin_bridge tests/test_psx_skin_bridge.c src/saturn/psx_skin_bridge.c)
        target_include_directories(test_psx_skin_bridge PRIVATE src/saturn src/game
            "${T3_SATURN_MATH_INCLUDE_DIR}")
        target_compile_options(test_psx_skin_bridge PRIVATE -Wall -Wextra -Werror)
        add_test(NAME psx_skin_bridge_attachment_matrices COMMAND test_psx_skin_bridge)
        add_executable(test_tick_clock tests/test_tick_clock.c)
        target_link_libraries(test_tick_clock PRIVATE tekken3_fight)
        add_test(NAME scheduling_time_accounting COMMAND test_tick_clock)
        add_executable(test_sha256 tests/test_sha256.c)
        target_link_libraries(test_sha256 PRIVATE tekken3_fight)
        add_test(NAME portable_observation_sha256 COMMAND test_sha256)
        add_executable(test_fight tests/test_fight.c)
        target_link_libraries(test_fight PRIVATE tekken3_fight)
        add_test(NAME deterministic_fight COMMAND test_fight)
        add_executable(test_divmot tests/test_divmot.c)
        target_link_libraries(test_divmot PRIVATE tekken3_fight)
        add_test(NAME divmot_commands_and_combat COMMAND test_divmot)
        add_executable(test_branch_rules tests/test_branch_rules.c)
        target_link_libraries(test_branch_rules PRIVATE tekken3_fight)
        target_compile_options(test_branch_rules PRIVATE -Wall -Wextra -Werror)
        add_test(NAME ps1_branch_rules_and_sequences COMMAND test_branch_rules)
        add_executable(test_attack_records tests/test_attack_records.c)
        target_link_libraries(test_attack_records PRIVATE tekken3_fight)
        target_compile_options(test_attack_records PRIVATE -Wall -Wextra -Werror)
        add_test(NAME ps1_baked_attack_segments COMMAND test_attack_records)
        add_executable(test_psx_collision tests/test_psx_collision.c)
        target_link_libraries(test_psx_collision PRIVATE tekken3_fight)
        target_compile_options(test_psx_collision PRIVATE -Wall -Wextra -Werror)
        add_test(NAME ps1_world_segments_and_hurt_zones COMMAND test_psx_collision)
        add_executable(test_psx_motion tests/test_psx_motion.c)
        target_link_libraries(test_psx_motion PRIVATE tekken3_fight)
        target_compile_options(test_psx_motion PRIVATE -Wall -Wextra -Werror)
        add_test(NAME ps1_motion_streams_and_spline_tables COMMAND test_psx_motion)
        add_executable(test_psx_pose tests/test_psx_pose.c)
        target_link_libraries(test_psx_pose PRIVATE tekken3_fight)
        target_compile_options(test_psx_pose PRIVATE -Wall -Wextra -Werror)
        add_test(NAME ps1_euler_fk_partial_joints COMMAND test_psx_pose)
        add_executable(test_psx_ik tests/test_psx_ik.c)
        target_link_libraries(test_psx_ik PRIVATE tekken3_fight)
        target_compile_options(test_psx_ik PRIVATE -Wall -Wextra -Werror)
        add_test(NAME ps1_four_limb_ik_completion COMMAND test_psx_ik)
        add_executable(test_psx_contact tests/test_psx_contact.c)
        target_link_libraries(test_psx_contact PRIVATE tekken3_fight)
        target_compile_options(test_psx_contact PRIVATE -Wall -Wextra -Werror)
        add_test(NAME ps1_animated_sweep_and_14_hurt_zones COMMAND test_psx_contact)
        add_executable(test_psx_root tests/test_psx_root.c)
        target_link_libraries(test_psx_root PRIVATE tekken3_fight)
        target_compile_options(test_psx_root PRIVATE -Wall -Wextra -Werror)
        add_test(NAME ps1_root_motion_facing_and_scale COMMAND test_psx_root)
        add_executable(test_psx_trace tests/test_psx_trace.c)
        target_link_libraries(test_psx_trace PRIVATE tekken3_fight)
        target_compile_options(test_psx_trace PRIVATE -Wall -Wextra -Werror)
        add_test(NAME ps1_pose_oracle_trace_encoding COMMAND test_psx_trace)
        add_executable(test_psx_shadow_combat tests/test_psx_shadow_combat.c)
        target_link_libraries(test_psx_shadow_combat PRIVATE tekken3_fight)
        target_compile_options(test_psx_shadow_combat PRIVATE -Wall -Wextra -Werror)
        add_test(NAME ps1_readonly_original_combat_contact COMMAND test_psx_shadow_combat)
        add_executable(test_psx_hit_damage tests/test_psx_hit_damage.c)
        target_link_libraries(test_psx_hit_damage PRIVATE tekken3_fight)
        target_compile_options(test_psx_hit_damage PRIVATE -Wall -Wextra -Werror)
        add_test(NAME ps1_readonly_hit_classification_damage COMMAND test_psx_hit_damage)
        add_executable(test_psx_reaction tests/test_psx_reaction.c)
        target_link_libraries(test_psx_reaction PRIVATE tekken3_fight)
        target_compile_options(test_psx_reaction PRIVATE -Wall -Wextra -Werror)
        add_test(NAME ps1_original_reaction_record_selection COMMAND test_psx_reaction)
        add_executable(test_psx_hit_apply tests/test_psx_hit_apply.c)
        target_link_libraries(test_psx_hit_apply PRIVATE tekken3_fight)
        target_compile_options(test_psx_hit_apply PRIVATE -Wall -Wextra -Werror)
        add_test(NAME ps1_original_hit_extra_health_apply_preview COMMAND test_psx_hit_apply)
        add_executable(test_psx_move_events tests/test_psx_move_events.c)
        target_link_libraries(test_psx_move_events PRIVATE tekken3_fight)
        target_compile_options(test_psx_move_events PRIVATE -Wall -Wextra -Werror)
        add_test(NAME ps1_divmot_frame_extra_damage_events COMMAND test_psx_move_events)
        add_executable(test_psx_hit_test_gate tests/test_psx_hit_test_gate.c)
        target_link_libraries(test_psx_hit_test_gate PRIVATE tekken3_fight)
        target_compile_options(test_psx_hit_test_gate PRIVATE -Wall -Wextra -Werror)
        add_test(NAME ps1_hit_test_gate_validates_original_contact COMMAND test_psx_hit_test_gate)
        add_executable(test_psx_combat_pipeline tests/test_psx_combat_pipeline.c)
        target_link_libraries(test_psx_combat_pipeline PRIVATE tekken3_fight)
        target_compile_options(test_psx_combat_pipeline PRIVATE -Wall -Wextra -Werror)
        add_test(NAME ps1_simultaneous_original_hit_test_hit_apply_pipeline
                 COMMAND test_psx_combat_pipeline)
        add_executable(test_psx_state_transition tests/test_psx_state_transition.c)
        target_link_libraries(test_psx_state_transition PRIVATE tekken3_fight)
        target_compile_options(test_psx_state_transition PRIVATE -Wall -Wextra -Werror)
        add_test(NAME ps1_readonly_hitstun_knockdown_recovery
                 COMMAND test_psx_state_transition)
        add_executable(test_psx_movevm_bridge tests/test_psx_movevm_bridge.c)
        target_link_libraries(test_psx_movevm_bridge PRIVATE tekken3_fight)
        target_compile_options(test_psx_movevm_bridge PRIVATE -Wall -Wextra -Werror)
        add_test(NAME ps1_original_movevm_post_hit_projection
                 COMMAND test_psx_movevm_bridge)
        # Independent numerical reference, imported from our existing
        # pinned research submodule. No commercial disc or fixture is used.
        add_executable(t3_motion_export tools/psx_motion_export.c)
        target_link_libraries(t3_motion_export PRIVATE tekken3_fight)
        target_compile_options(t3_motion_export PRIVATE -Wall -Wextra -Werror)
        add_executable(t3_hit_eval tools/psx_hit_eval.c)
        target_link_libraries(t3_hit_eval PRIVATE tekken3_fight)
        target_compile_options(t3_hit_eval PRIVATE -Wall -Wextra -Werror)
        add_executable(t3_hit_transaction_eval tools/psx_hit_transaction_eval.c)
        target_link_libraries(t3_hit_transaction_eval PRIVATE tekken3_fight)
        target_compile_options(t3_hit_transaction_eval PRIVATE -Wall -Wextra -Werror)
        add_executable(t3_hit_ram_eval tools/psx_hit_ram_eval.c)
        target_link_libraries(t3_hit_ram_eval PRIVATE tekken3_fight)
        target_compile_options(t3_hit_ram_eval PRIVATE -Wall -Wextra -Werror)
        add_executable(t3_exact_contact_eval tools/psx_exact_contact_eval.c)
        target_link_libraries(t3_exact_contact_eval PRIVATE tekken3_fight)
        target_compile_options(t3_exact_contact_eval PRIVATE -Wall -Wextra -Werror)
        add_executable(test_psx_exact_contact tests/test_psx_exact_contact.c)
        target_link_libraries(test_psx_exact_contact PRIVATE tekken3_fight)
        target_compile_options(test_psx_exact_contact PRIVATE -Wall -Wextra -Werror)
        add_test(NAME ps1_exact_collision_and_attack_placement COMMAND test_psx_exact_contact)
        add_executable(t3_contact_ram_eval tools/psx_contact_ram_eval.c)
        target_link_libraries(t3_contact_ram_eval PRIVATE tekken3_fight)
        target_compile_options(t3_contact_ram_eval PRIVATE -Wall -Wextra -Werror)
        add_executable(t3_body_ram_eval tools/psx_body_ram_eval.c)
        target_link_libraries(t3_body_ram_eval PRIVATE tekken3_fight)
        target_compile_options(t3_body_ram_eval PRIVATE -Wall -Wextra -Werror)
        add_executable(t3_ground_ram_eval tools/psx_ground_ram_eval.c)
        target_link_libraries(t3_ground_ram_eval PRIVATE tekken3_fight)
        target_compile_options(t3_ground_ram_eval PRIVATE -Wall -Wextra -Werror)
        add_executable(t3_clock_eval tools/psx_clock_eval.c)
        target_link_libraries(t3_clock_eval PRIVATE tekken3_fight)
        target_compile_options(t3_clock_eval PRIVATE -Wall -Wextra -Werror)
        add_executable(test_move_clock tests/test_move_clock.c)
        target_link_libraries(test_move_clock PRIVATE tekken3_fight)
        add_test(NAME ps1_move_clock_freeze_hold_and_reverse COMMAND test_move_clock)
        add_executable(test_psx_body tests/test_psx_body.c)
        target_link_libraries(test_psx_body PRIVATE tekken3_fight)
        target_compile_options(test_psx_body PRIVATE -Wall -Wextra -Werror)
        add_test(NAME ps1_grounded_body_separation_and_arena COMMAND test_psx_body)
        add_executable(test_psx_hit_transaction tests/test_psx_hit_transaction.c)
        target_link_libraries(test_psx_hit_transaction PRIVATE tekken3_fight)
        target_compile_options(test_psx_hit_transaction PRIVATE -Wall -Wextra -Werror)
        add_test(NAME ps1_owned_hit_transaction_and_ko_collapse COMMAND test_psx_hit_transaction)
        add_executable(test_psx_round tests/test_psx_round.c)
        add_executable(t3_round_score_eval tools/psx_round_score_eval.c)
        target_link_libraries(t3_round_score_eval PRIVATE tekken3_fight)
        target_compile_options(t3_round_score_eval PRIVATE -Wall -Wextra -Werror)
        target_link_libraries(test_psx_round PRIVATE tekken3_fight)
        add_test(NAME ps1_result_and_bounded_round_restart COMMAND test_psx_round)
        add_executable(test_psx_round_flow tests/test_psx_round_flow.c)
        target_link_libraries(test_psx_round_flow PRIVATE tekken3_fight)
        target_compile_options(test_psx_round_flow PRIVATE -Wall -Wextra -Werror)
        add_test(NAME ps1_original_vs_round_flow COMMAND test_psx_round_flow)
        add_executable(test_team_fill tests/test_team_fill.c)
        target_link_libraries(test_team_fill PRIVATE tekken3_fight)
        target_compile_options(test_team_fill PRIVATE -Wall -Wextra -Werror)
        add_test(NAME team_battle_cpu_fill COMMAND test_team_fill)
        add_executable(t3_team_fill_eval tests/team_fill_eval.c)
        target_link_libraries(t3_team_fill_eval PRIVATE tekken3_fight)
        if(EXISTS "${CMAKE_SOURCE_DIR}/third_party/Tekken3Remake/work/venv/bin/python")
            add_test(NAME team_battle_cpu_fill_reference
                COMMAND "${CMAKE_SOURCE_DIR}/third_party/Tekken3Remake/work/venv/bin/python"
                    "${CMAKE_SOURCE_DIR}/tests/test_team_fill_oracle.py" $<TARGET_FILE:t3_team_fill_eval>)
        endif()
        add_executable(test_team_battle tests/test_team_battle.c)
        target_link_libraries(test_team_battle PRIVATE tekken3_fight)
        target_compile_options(test_team_battle PRIVATE -Wall -Wextra -Werror)
        add_test(NAME team_battle_bout_progression COMMAND test_team_battle)
        add_executable(test_psx_replay tests/test_psx_replay.c)
        target_link_libraries(test_psx_replay PRIVATE tekken3_fight)
        target_compile_options(test_psx_replay PRIVATE -Wall -Wextra -Werror)
        add_test(NAME ps1_original_replay_ring_and_cursors COMMAND test_psx_replay)
        add_executable(t3_round_flow_eval tools/psx_round_flow_eval.c)
        target_link_libraries(t3_round_flow_eval PRIVATE tekken3_fight)
        target_compile_options(t3_round_flow_eval PRIVATE -Wall -Wextra -Werror)
        add_executable(test_psx_match tests/test_psx_match.c)
        target_link_libraries(test_psx_match PRIVATE tekken3_fight)
        add_test(NAME ps1_owned_ground_match_tick_order COMMAND test_psx_match)
        set(_t3_second_bank_enabled "")
        if(T3_PRIVATE_REPLAY_ASSET_DIR)
            file(STRINGS "${_replay_logic}/t3_local_divmot.h" _t3_second_bank_enabled
                REGEX "^#define T3_LOCAL_SECOND_BANK_BYTES [1-9][0-9]*u")
        endif()
        if(_t3_second_bank_enabled)
            find_package(Python3 REQUIRED COMPONENTS Interpreter)
            add_test(NAME ps1_original_first_round_continuous
                COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tests/test_psx_match_start.py"
                    --runner "$<TARGET_FILE:t3_match_replay_eval>")
            set_tests_properties(ps1_original_first_round_continuous PROPERTIES SKIP_RETURN_CODE 77)
            add_test(NAME ps1_original_throw_escape_continuous
                COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tests/test_psx_throw_escape.py"
                    --runner "$<TARGET_FILE:t3_match_replay_eval>")
            set_tests_properties(ps1_original_throw_escape_continuous PROPERTIES SKIP_RETURN_CODE 77)
            add_test(NAME ps1_original_fresh_timeout_continuous
                COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tests/test_psx_throw_escape.py"
                    --runner "$<TARGET_FILE:t3_match_replay_eval>" --timeout)
            set_tests_properties(ps1_original_fresh_timeout_continuous PROPERTIES SKIP_RETURN_CODE 77)
            add_test(NAME ps1_original_reversal_continuous
                COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tests/test_psx_reversal_match.py"
                    --runner "$<TARGET_FILE:t3_match_replay_eval>")
            set_tests_properties(ps1_original_reversal_continuous PROPERTIES SKIP_RETURN_CODE 77)
            add_test(NAME ps1_original_air_and_recovery_continuous
                COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tests/test_psx_air_recovery.py"
                    --runner "$<TARGET_FILE:t3_match_replay_eval>")
            set_tests_properties(ps1_original_air_and_recovery_continuous PROPERTIES SKIP_RETURN_CODE 77)
        endif()
        add_executable(test_psx_head tests/test_psx_head.c)
        target_link_libraries(test_psx_head PRIVATE tekken3_fight)
        target_compile_options(test_psx_head PRIVATE -Wall -Wextra -Werror)
        add_test(NAME ps1_procedural_head_tracking COMMAND test_psx_head)
        add_executable(test_practice_dummy tests/test_practice_dummy.c)
        target_link_libraries(test_practice_dummy PRIVATE tekken3_fight)
        target_compile_options(test_practice_dummy PRIVATE -Wall -Wextra -Werror -UNDEBUG)
        add_test(NAME practice_training_dummy COMMAND test_practice_dummy)
        add_executable(test_practice_menu tests/test_practice_menu.c)
        target_link_libraries(test_practice_menu PRIVATE tekken3_fight)
        target_compile_options(test_practice_menu PRIVATE -Wall -Wextra -Werror -UNDEBUG)
        add_test(NAME practice_pause_menu COMMAND test_practice_menu)
        add_executable(test_pause_menu tests/test_pause_menu.c)
        target_link_libraries(test_pause_menu PRIVATE tekken3_fight)
        target_compile_options(test_pause_menu PRIVATE -Wall -Wextra -Werror -UNDEBUG)
        add_test(NAME fight_pause_menu COMMAND test_pause_menu)
        add_executable(test_game_options tests/test_game_options.c)
        target_link_libraries(test_game_options PRIVATE tekken3_fight)
        target_compile_options(test_game_options PRIVATE -Wall -Wextra -Werror -UNDEBUG)
        add_test(NAME game_option_settings COMMAND test_game_options)
        add_executable(test_key_config tests/test_key_config.c)
        target_link_libraries(test_key_config PRIVATE tekken3_fight)
        target_compile_options(test_key_config PRIVATE -Wall -Wextra -Werror -UNDEBUG)
        add_test(NAME key_configuration COMMAND test_key_config)
        add_executable(test_practice_keys tests/test_practice_keys.c)
        target_link_libraries(test_practice_keys PRIVATE tekken3_fight)
        target_compile_options(test_practice_keys PRIVATE -Wall -Wextra -Werror -UNDEBUG)
        add_test(NAME practice_key_ring COMMAND test_practice_keys)
        add_executable(test_practice_golden tests/test_practice_golden.c)
        target_link_libraries(test_practice_golden PRIVATE tekken3_fight)
        target_compile_options(test_practice_golden PRIVATE -Wall -Wextra -Werror -UNDEBUG)
        add_test(NAME practice_attack_data_original_trace COMMAND test_practice_golden ${CMAKE_SOURCE_DIR}/build/practice-golden/cases.txt ${CMAKE_SOURCE_DIR}/build/practice-golden/keys.txt ${CMAKE_SOURCE_DIR}/build/practice-golden/markers.txt ${CMAKE_SOURCE_DIR}/build/practice-golden/guide.txt ${CMAKE_SOURCE_DIR}/build/practice-golden/practice-combos.bin ${CMAKE_SOURCE_DIR}/build/practice-golden/replay.txt)
        set_tests_properties(practice_attack_data_original_trace PROPERTIES SKIP_RETURN_CODE 77)
        # The input recorder's states (scripts/practice_record_trace.py): RECORD_WAIT, RECORDING, REPLAY, REPLAY_END.
        add_test(NAME practice_recorder_original_trace COMMAND test_practice_golden ${CMAKE_SOURCE_DIR}/build/practice-record-golden/cases.txt ${CMAKE_SOURCE_DIR}/build/practice-record-golden/keys.txt ${CMAKE_SOURCE_DIR}/build/practice-record-golden/markers.txt ${CMAKE_SOURCE_DIR}/build/practice-record-golden/guide.txt ${CMAKE_SOURCE_DIR}/build/practice-golden/practice-combos.bin ${CMAKE_SOURCE_DIR}/build/practice-record-golden/replay.txt)
        set_tests_properties(practice_recorder_original_trace PROPERTIES SKIP_RETURN_CODE 77)
        add_executable(test_practice_signal tests/test_practice_signal.c)
        target_link_libraries(test_practice_signal PRIVATE tekken3_fight)
        target_compile_options(test_practice_signal PRIVATE -Wall -Wextra -Werror -UNDEBUG)
        add_test(NAME practice_freeze_signal COMMAND test_practice_signal)
        add_executable(test_practice_guide tests/test_practice_guide.c)
        target_link_libraries(test_practice_guide PRIVATE tekken3_fight)
        target_compile_options(test_practice_guide PRIVATE -Wall -Wextra -Werror -UNDEBUG)
        add_test(NAME practice_guide_and_recorder COMMAND test_practice_guide)
        add_executable(test_practice_replay tests/test_practice_replay.c)
        target_link_libraries(test_practice_replay PRIVATE tekken3_fight)
        target_compile_options(test_practice_replay PRIVATE -Wall -Wextra -Werror -UNDEBUG)
        add_test(NAME practice_replay_settings COMMAND test_practice_replay)
        add_executable(test_practice_commands tests/test_practice_commands.c)
        target_link_libraries(test_practice_commands PRIVATE tekken3_fight)
        target_compile_options(test_practice_commands PRIVATE -Wall -Wextra -Werror -UNDEBUG)
        add_test(NAME practice_command_list COMMAND test_practice_commands)
        add_executable(test_practice_data tests/test_practice_data.c)
        target_link_libraries(test_practice_data PRIVATE tekken3_fight)
        target_compile_options(test_practice_data PRIVATE -Wall -Wextra -Werror -UNDEBUG)
        add_test(NAME practice_attack_data COMMAND test_practice_data)
        add_executable(test_force_progress tests/test_force_progress.c)
        target_link_libraries(test_force_progress PRIVATE tekken3_fight_force)
        target_compile_options(test_force_progress PRIVATE -Wall -Wextra -Werror -UNDEBUG)
        add_test(NAME force_progress_save_and_run_transitions COMMAND test_force_progress)
        add_executable(test_ball_progress tests/test_ball_progress.c)
        target_link_libraries(test_ball_progress PRIVATE tekken3_fight)
        target_compile_options(test_ball_progress PRIVATE -Wall -Wextra -Werror -UNDEBUG)
        add_test(NAME ball_progress_save COMMAND test_ball_progress)
        add_executable(test_psx_force_tables tests/test_psx_force_tables.c)
        target_link_libraries(test_psx_force_tables PRIVATE tekken3_fight)
        target_compile_options(test_psx_force_tables PRIVATE -Wall -Wextra -Werror -UNDEBUG)
        add_test(NAME force_reject_placeholder_tables COMMAND test_psx_force_tables)
        add_executable(test_psx_force_level tests/test_psx_force_level.c)
        target_link_libraries(test_psx_force_level PRIVATE tekken3_fight)
        target_compile_options(test_psx_force_level PRIVATE -Wall -Wextra -Werror)
        add_executable(test_psx_force_target tests/test_psx_force_target.c)
        target_link_libraries(test_psx_force_target PRIVATE tekken3_fight)
        target_compile_options(test_psx_force_target PRIVATE -Wall -Wextra -Werror)
        add_test(NAME force_target_choice_golden COMMAND test_psx_force_target)
        set_tests_properties(force_target_choice_golden PROPERTIES SKIP_RETURN_CODE 77
            ENVIRONMENT "T3_FORCE_TARGET_CASES=${CMAKE_SOURCE_DIR}/build/force-cases/target.bin")
        add_executable(test_ball_rules tests/test_ball_rules.c)
        target_link_libraries(test_ball_rules PRIVATE tekken3_fight)
        target_compile_options(test_ball_rules PRIVATE -Wall -Wextra -Werror)
        add_test(NAME ball_rules_golden COMMAND test_ball_rules)
        set_tests_properties(ball_rules_golden PROPERTIES SKIP_RETURN_CODE 77
            ENVIRONMENT "T3_BALL_CASES=${CMAKE_SOURCE_DIR}/build/ball-cases/rules.bin")
        add_executable(test_ball_camera tests/test_ball_camera.c)
        target_link_libraries(test_ball_camera PRIVATE tekken3_fight)
        target_compile_options(test_ball_camera PRIVATE -Wall -Wextra -Werror)
        add_test(NAME ball_camera_golden COMMAND test_ball_camera)
        set_tests_properties(ball_camera_golden PROPERTIES SKIP_RETURN_CODE 77
            ENVIRONMENT "T3_BALL_CAMERA_CASES=${CMAKE_SOURCE_DIR}/build/ball-cases/camera.bin")
        add_executable(test_ball_ai tests/test_ball_ai.c)
        target_link_libraries(test_ball_ai PRIVATE tekken3_fight)
        target_compile_options(test_ball_ai PRIVATE -Wall -Wextra -Werror)
        add_test(NAME ball_ai_golden COMMAND test_ball_ai)
        set_tests_properties(ball_ai_golden PROPERTIES SKIP_RETURN_CODE 77
            ENVIRONMENT "T3_BALL_AI_CASES=${CMAKE_SOURCE_DIR}/build/ball-cases/ai.bin")
        add_executable(test_ball_backdrop tests/test_ball_backdrop.c)
        target_link_libraries(test_ball_backdrop PRIVATE tekken3_fight)
        target_compile_options(test_ball_backdrop PRIVATE -Wall -Wextra -Werror)
        add_test(NAME ball_backdrop_golden COMMAND test_ball_backdrop)
        set_tests_properties(ball_backdrop_golden PROPERTIES SKIP_RETURN_CODE 77
            ENVIRONMENT "T3_BALL_BACKDROP_CASES=${CMAKE_SOURCE_DIR}/build/ball-cases/backdrop.bin")
        add_executable(test_ball_light tests/test_ball_light.c)
        target_link_libraries(test_ball_light PRIVATE tekken3_fight)
        target_compile_options(test_ball_light PRIVATE -Wall -Wextra -Werror)
        add_test(NAME ball_light_golden COMMAND test_ball_light)
        set_tests_properties(ball_light_golden PROPERTIES SKIP_RETURN_CODE 77
            ENVIRONMENT "T3_BALL_LIGHT_CASES=${CMAKE_SOURCE_DIR}/build/ball-cases/light.bin")
        add_executable(test_ball_pose tests/test_ball_pose.c)
        target_link_libraries(test_ball_pose PRIVATE tekken3_fight)
        target_compile_options(test_ball_pose PRIVATE -Wall -Wextra -Werror)
        add_test(NAME ball_pose_golden COMMAND test_ball_pose)
        set_tests_properties(ball_pose_golden PROPERTIES SKIP_RETURN_CODE 77
            ENVIRONMENT "T3_BALL_POSE_CASES=${CMAKE_SOURCE_DIR}/build/ball-cases/pose.bin")
        add_executable(test_ball_court tests/test_ball_court.c)
        target_link_libraries(test_ball_court PRIVATE tekken3_fight)
        target_compile_options(test_ball_court PRIVATE -Wall -Wextra -Werror)
        add_test(NAME ball_court_golden COMMAND test_ball_court)
        set_tests_properties(ball_court_golden PROPERTIES SKIP_RETURN_CODE 77
            ENVIRONMENT "T3_BALL_COURT_CASES=${CMAKE_SOURCE_DIR}/build/ball-cases/court.bin")
        add_executable(test_ball_flow tests/test_ball_flow.c)
        target_link_libraries(test_ball_flow PRIVATE tekken3_fight)
        target_compile_options(test_ball_flow PRIVATE -Wall -Wextra -Werror)
        add_test(NAME ball_flow_golden COMMAND test_ball_flow)
        set_tests_properties(ball_flow_golden PROPERTIES SKIP_RETURN_CODE 77
            ENVIRONMENT "T3_BALL_FLOW_CASES=${CMAKE_SOURCE_DIR}/build/ball-cases/flow.bin")
        add_executable(test_psx_force_floor tests/test_psx_force_floor.c)
        target_link_libraries(test_psx_force_floor PRIVATE tekken3_fight)
        target_compile_options(test_psx_force_floor PRIVATE -Wall -Wextra -Werror)
        add_test(NAME force_floor_layout COMMAND test_psx_force_floor)
        add_executable(test_psx_force_walls tests/test_psx_force_walls.c)
        target_link_libraries(test_psx_force_walls PRIVATE tekken3_fight)
        target_compile_options(test_psx_force_walls PRIVATE -Wall -Wextra -Werror)
        add_test(NAME force_walls_golden COMMAND test_psx_force_walls)
        set_tests_properties(force_walls_golden PROPERTIES SKIP_RETURN_CODE 77
            ENVIRONMENT "T3_FORCE_WALLS_CASES=${CMAKE_SOURCE_DIR}/build/force-cases/walls.bin")
        add_executable(test_practice_camera_replay tests/test_practice_camera_replay.c)
        target_link_libraries(test_practice_camera_replay PRIVATE tekken3_fight)
        target_compile_options(test_practice_camera_replay PRIVATE -Wall -Wextra -Werror -UNDEBUG)
        add_test(NAME practice_camera_replay COMMAND test_practice_camera_replay)
        add_executable(test_psx_force_camera tests/test_psx_force_camera.c)
        target_link_libraries(test_psx_force_camera PRIVATE tekken3_fight)
        target_compile_options(test_psx_force_camera PRIVATE -Wall -Wextra -Werror)
        add_test(NAME force_camera_golden COMMAND test_psx_force_camera)
        set_tests_properties(force_camera_golden PROPERTIES SKIP_RETURN_CODE 77
            ENVIRONMENT "T3_FORCE_CAMERA_CASES=${CMAKE_SOURCE_DIR}/build/force-cases/camera.bin")
        add_executable(test_psx_force_handoff tests/test_psx_force_handoff.c)
        add_executable(test_psx_force_input tests/test_psx_force_input.c)
        target_link_libraries(test_psx_force_input PRIVATE tekken3_fight_force)
        target_compile_options(test_psx_force_input PRIVATE -Wall -Wextra -Werror -UNDEBUG)
        add_test(NAME force_physical_input_current_target COMMAND test_psx_force_input)
        target_link_libraries(test_psx_force_handoff PRIVATE tekken3_fight)
        target_compile_options(test_psx_force_handoff PRIVATE -Wall -Wextra -Werror)
        add_test(NAME force_handoff_block COMMAND test_psx_force_handoff)
        add_executable(test_psx_force_roles tests/test_psx_force_roles.c)
        target_link_libraries(test_psx_force_roles PRIVATE tekken3_fight)
        target_compile_options(test_psx_force_roles PRIVATE -Wall -Wextra -Werror)
        add_test(NAME force_roles_golden COMMAND test_psx_force_roles)
        set_tests_properties(force_roles_golden PROPERTIES SKIP_RETURN_CODE 77
            ENVIRONMENT "T3_FORCE_ROLES_CASES=${CMAKE_SOURCE_DIR}/build/force-cases/roles.bin")
        add_test(NAME force_level_runner_golden COMMAND test_psx_force_level)
        set_tests_properties(force_level_runner_golden PROPERTIES SKIP_RETURN_CODE 77
            ENVIRONMENT "T3_FORCE_CASES=${CMAKE_SOURCE_DIR}/build/force-cases/level.bin")
        # Golden-trace camera check; private inputs from scripts/camera_trace_cases.py.
        add_executable(test_psx_camera_trace tests/test_psx_camera_trace.c)
        target_link_libraries(test_psx_camera_trace PRIVATE tekken3_fight)
        target_compile_options(test_psx_camera_trace PRIVATE -Wall -Wextra -Werror)
        # One test per golden fight trace (scripts/camera_trace_cases.py).
        foreach(_t3_camera_trace paul_law lei_king long_match)
            add_test(NAME ps1_original_camera_trace_${_t3_camera_trace} COMMAND test_psx_camera_trace
                     ${CMAKE_SOURCE_DIR}/build/camera-trace/${_t3_camera_trace}.cases
                     ${CMAKE_SOURCE_DIR}/assets/imported/tekken3-usa/pose-tables/psx_trig.bin
                     ${CMAKE_SOURCE_DIR}/assets/imported/tekken3-usa/pose-tables/psx_atan.bin
                     ${CMAKE_SOURCE_DIR}/assets/imported/tekken3-usa/pose-tables/psx_body_sqrt.bin)
            set_tests_properties(ps1_original_camera_trace_${_t3_camera_trace} PROPERTIES SKIP_RETURN_CODE 77)
        endforeach()
        add_executable(t3_psx_hud_bar_eval tools/psx_hud_bar_eval.c)
        target_link_libraries(t3_psx_hud_bar_eval PRIVATE tekken3_fight)
        target_compile_options(t3_psx_hud_bar_eval PRIVATE -Wall -Wextra -Werror)
        find_package(Python3 REQUIRED COMPONENTS Interpreter)
        add_executable(t3_psx_hud_messages_eval tools/psx_hud_messages_eval.c)
        target_link_libraries(t3_psx_hud_messages_eval PRIVATE tekken3_fight)
        target_compile_options(t3_psx_hud_messages_eval PRIVATE -Wall -Wextra -Werror)
        set(_t3_hud_oracle_python "${Python3_EXECUTABLE}")
        if(EXISTS "${CMAKE_SOURCE_DIR}/third_party/Tekken3Remake/work/venv/bin/python")
            set(_t3_hud_oracle_python "${CMAKE_SOURCE_DIR}/third_party/Tekken3Remake/work/venv/bin/python")
        endif()
        add_executable(t3_psx_blink_eval tools/psx_blink_eval.c)
        target_link_libraries(t3_psx_blink_eval PRIVATE tekken3_fight)
        target_compile_options(t3_psx_blink_eval PRIVATE -Wall -Wextra -Werror)
        add_test(NAME ps1_original_blink_rng
            COMMAND "${_t3_hud_oracle_python}" "${CMAKE_SOURCE_DIR}/tests/test_psx_blink.py"
                --runner "$<TARGET_FILE:t3_psx_blink_eval>")
        set_tests_properties(ps1_original_blink_rng PROPERTIES SKIP_RETURN_CODE 77)
        add_executable(t3_psx_hands_eval tools/psx_hands_eval.c)
        target_link_libraries(t3_psx_hands_eval PRIVATE tekken3_fight)
        target_compile_options(t3_psx_hands_eval PRIVATE -Wall -Wextra -Werror)
        add_test(NAME ps1_original_hand_channels
            COMMAND "${_t3_hud_oracle_python}" "${CMAKE_SOURCE_DIR}/tests/test_psx_hands.py"
                --runner "$<TARGET_FILE:t3_psx_hands_eval>")
        add_test(NAME ps1_original_shadow_shear
            COMMAND "${_t3_hud_oracle_python}" "${CMAKE_SOURCE_DIR}/tests/test_psx_shadow_shear.py")
        set_tests_properties(ps1_original_shadow_shear PROPERTIES SKIP_RETURN_CODE 77)
        set_tests_properties(ps1_original_hand_channels PROPERTIES SKIP_RETURN_CODE 77)
        add_executable(t3_psx_fighter_sounds_eval tools/psx_fighter_sounds_eval.c)
        target_link_libraries(t3_psx_fighter_sounds_eval PRIVATE tekken3_fight)
        target_compile_options(t3_psx_fighter_sounds_eval PRIVATE -Wall -Wextra -Werror)
        add_test(NAME ps1_original_fighter_sounds
            COMMAND "${_t3_hud_oracle_python}" "${CMAKE_SOURCE_DIR}/tests/test_psx_fighter_sounds.py"
                --runner "$<TARGET_FILE:t3_psx_fighter_sounds_eval>")
        set_tests_properties(ps1_original_fighter_sounds PROPERTIES SKIP_RETURN_CODE 77)
        add_executable(t3_psx_replay_sounds_eval tools/psx_replay_sounds_eval.c)
        target_link_libraries(t3_psx_replay_sounds_eval PRIVATE tekken3_fight)
        target_compile_options(t3_psx_replay_sounds_eval PRIVATE -Wall -Wextra -Werror)
        add_test(NAME ps1_original_replay_sounds
            COMMAND "${_t3_hud_oracle_python}" "${CMAKE_SOURCE_DIR}/tests/test_psx_replay_sounds.py"
                --runner "$<TARGET_FILE:t3_psx_replay_sounds_eval>")
        set_tests_properties(ps1_original_replay_sounds PROPERTIES SKIP_RETURN_CODE 77)
        add_executable(t3_psx_spark_eval tools/psx_spark_eval.c)
        target_link_libraries(t3_psx_spark_eval PRIVATE tekken3_fight)
        target_compile_options(t3_psx_spark_eval PRIVATE -Wall -Wextra -Werror)
        add_test(NAME ps1_original_spark_phases
            COMMAND "${_t3_hud_oracle_python}" "${CMAKE_SOURCE_DIR}/tests/test_psx_spark.py"
                --runner "$<TARGET_FILE:t3_psx_spark_eval>")
        set_tests_properties(ps1_original_spark_phases PROPERTIES SKIP_RETURN_CODE 77)
        add_executable(t3_psx_camera_joint_eval tools/psx_camera_joint_eval.c)
        target_link_libraries(t3_psx_camera_joint_eval PRIVATE tekken3_fight)
        target_compile_options(t3_psx_camera_joint_eval PRIVATE -Wall -Wextra -Werror)
        add_test(NAME ps1_camera_joint_original
            COMMAND "${_t3_hud_oracle_python}" "${CMAKE_SOURCE_DIR}/tests/test_psx_camera_joint.py"
                --runner "$<TARGET_FILE:t3_psx_camera_joint_eval>")
        set_tests_properties(ps1_camera_joint_original PROPERTIES SKIP_RETURN_CODE 77)
        add_executable(t3_psx_vertex_exchange_eval tools/psx_vertex_exchange_eval.c)
        target_link_libraries(t3_psx_vertex_exchange_eval PRIVATE tekken3_fight)
        target_compile_options(t3_psx_vertex_exchange_eval PRIVATE -Wall -Wextra -Werror)
        add_test(NAME ps1_vertex_exchange_original
            COMMAND "${_t3_hud_oracle_python}" "${CMAKE_SOURCE_DIR}/tests/test_psx_vertex_exchange.py"
                --runner "$<TARGET_FILE:t3_psx_vertex_exchange_eval>")
        set_tests_properties(ps1_vertex_exchange_original PROPERTIES SKIP_RETURN_CODE 77)
        add_executable(t3_psx_projected_mesh_eval tools/psx_projected_mesh_eval.c)
        target_link_libraries(t3_psx_projected_mesh_eval PRIVATE tekken3_fight)
        target_compile_options(t3_psx_projected_mesh_eval PRIVATE -Wall -Wextra -Werror)
        add_test(NAME ps1_projected_mesh_original
            COMMAND "${_t3_hud_oracle_python}" "${CMAKE_SOURCE_DIR}/tests/test_psx_projected_mesh.py"
                --runner "$<TARGET_FILE:t3_psx_projected_mesh_eval>")
        set_tests_properties(ps1_projected_mesh_original PROPERTIES SKIP_RETURN_CODE 77)
        add_executable(t3_psx_fighter_face_ot_eval tools/psx_fighter_face_ot_eval.c)
        target_link_libraries(t3_psx_fighter_face_ot_eval PRIVATE tekken3_fight)
        target_compile_options(t3_psx_fighter_face_ot_eval PRIVATE -Wall -Wextra -Werror)
        add_test(NAME ps1_fighter_original_face_ot
            COMMAND "${_t3_hud_oracle_python}" "${CMAKE_SOURCE_DIR}/tests/test_psx_fighter_face_ot.py"
                --runner "$<TARGET_FILE:t3_psx_fighter_face_ot_eval>")
        set_tests_properties(ps1_fighter_original_face_ot PROPERTIES SKIP_RETURN_CODE 77)
        add_executable(t3_psx_face_coverage_eval tools/psx_face_coverage_eval.c)
        target_link_libraries(t3_psx_face_coverage_eval PRIVATE tekken3_fight)
        target_compile_options(t3_psx_face_coverage_eval PRIVATE -Wall -Wextra -Werror)
        set(_t3_coverage_python "${_t3_hud_oracle_python}")
        if(EXISTS "${CMAKE_SOURCE_DIR}/build/asset-venv/bin/python")
            set(_t3_coverage_python "${CMAKE_SOURCE_DIR}/build/asset-venv/bin/python")
        endif()
        set(T3_PRIVATE_COVERAGE_PREVIEW "${CMAKE_SOURCE_DIR}/build/parity-bitmap-floor/generated/characters"
            CACHE PATH "Private dual-fighter generated preview for opacity audit; missing assets skip")
        add_test(NAME ps1_fighter_baked_texture_coverage
            COMMAND "${_t3_coverage_python}" "${CMAKE_SOURCE_DIR}/tests/test_psx_face_coverage.py"
                --runner "$<TARGET_FILE:t3_psx_face_coverage_eval>" --preview "${T3_PRIVATE_COVERAGE_PREVIEW}")
        set_tests_properties(ps1_fighter_baked_texture_coverage PROPERTIES SKIP_RETURN_CODE 77)
        add_test(NAME saturn_vdp1_rectangle_coverage
            COMMAND "${_t3_coverage_python}" "${CMAKE_SOURCE_DIR}/tests/test_vdp1_rectangle_coverage.py"
                --runner "$<TARGET_FILE:t3_psx_face_coverage_eval>")
        add_test(NAME saturn_vdp1_triangle_coverage
            COMMAND "${_t3_coverage_python}" "${CMAKE_SOURCE_DIR}/tests/test_vdp1_triangle_coverage.py"
                --runner "$<TARGET_FILE:t3_psx_face_coverage_eval>")
        add_test(NAME saturn_vdp1_parallelogram_coverage
            COMMAND "${_t3_coverage_python}" "${CMAKE_SOURCE_DIR}/tests/test_vdp1_parallelogram_coverage.py"
                --runner "$<TARGET_FILE:t3_psx_face_coverage_eval>")
        add_test(NAME saturn_vdp1_quad_coverage
            COMMAND "${_t3_coverage_python}" "${CMAKE_SOURCE_DIR}/tests/test_vdp1_quad_coverage.py"
                --runner "$<TARGET_FILE:t3_psx_face_coverage_eval>")
        add_test(NAME saturn_vdp1_rotated_experiment
            COMMAND "${_t3_coverage_python}" "${CMAKE_SOURCE_DIR}/scripts/experiment_vdp1_rotated.py")
        add_test(NAME saturn_vdp1_general_coverage
            COMMAND "${_t3_coverage_python}" "${CMAKE_SOURCE_DIR}/tests/test_vdp1_general_coverage.py"
                --runner "$<TARGET_FILE:t3_psx_face_coverage_eval>")
        add_executable(t3_psx_fighter_ot_eval tools/psx_fighter_ot_eval.c)
        target_link_libraries(t3_psx_fighter_ot_eval PRIVATE tekken3_fight)
        target_compile_options(t3_psx_fighter_ot_eval PRIVATE -Wall -Wextra -Werror)
        add_test(NAME ps1_fighter_original_ot
            COMMAND "${_t3_hud_oracle_python}" "${CMAKE_SOURCE_DIR}/tests/test_psx_fighter_ot.py"
                --runner "$<TARGET_FILE:t3_psx_fighter_ot_eval>")
        set_tests_properties(ps1_fighter_original_ot PROPERTIES SKIP_RETURN_CODE 77)
        add_executable(t3_psx_particle_order_eval tools/psx_particle_order_eval.c)
        target_link_libraries(t3_psx_particle_order_eval PRIVATE tekken3_fight)
        target_compile_options(t3_psx_particle_order_eval PRIVATE -Wall -Wextra -Werror)
        add_test(NAME ps1_particle_original_order
            COMMAND "${_t3_hud_oracle_python}" "${CMAKE_SOURCE_DIR}/tests/test_psx_particle_order.py"
                --runner "$<TARGET_FILE:t3_psx_particle_order_eval>")
        set_tests_properties(ps1_particle_original_order PROPERTIES SKIP_RETURN_CODE 77)
        add_executable(t3_psx_scene_ot_eval tools/psx_scene_ot_eval.c)
        target_link_libraries(t3_psx_scene_ot_eval PRIVATE tekken3_fight)
        target_compile_options(t3_psx_scene_ot_eval PRIVATE -Wall -Wextra -Werror)
        add_test(NAME ps1_original_mixed_scene_ot
            COMMAND "${_t3_hud_oracle_python}" "${CMAKE_SOURCE_DIR}/tests/test_psx_scene_ot.py"
                --runner "$<TARGET_FILE:t3_psx_scene_ot_eval>")
        set_tests_properties(ps1_original_mixed_scene_ot PROPERTIES SKIP_RETURN_CODE 77)
        add_executable(t3_psx_particle_prepare_eval tools/psx_particle_prepare_eval.c)
        target_link_libraries(t3_psx_particle_prepare_eval PRIVATE tekken3_fight)
        target_compile_options(t3_psx_particle_prepare_eval PRIVATE -Wall -Wextra -Werror)
        add_test(NAME ps1_particle_prepare_retail
            COMMAND "${_t3_hud_oracle_python}" "${CMAKE_SOURCE_DIR}/tests/test_psx_particle_prepare.py"
                --runner "$<TARGET_FILE:t3_psx_particle_prepare_eval>")
        set_tests_properties(ps1_particle_prepare_retail PROPERTIES SKIP_RETURN_CODE 77)
        add_executable(t3_psx_particle_projection_eval tools/psx_particle_projection_eval.c)
        target_link_libraries(t3_psx_particle_projection_eval PRIVATE tekken3_fight)
        target_compile_options(t3_psx_particle_projection_eval PRIVATE -Wall -Wextra -Werror)
        add_test(NAME ps1_original_particle_projection
            COMMAND "${_t3_hud_oracle_python}" "${CMAKE_SOURCE_DIR}/tests/test_psx_particle_projection.py"
                --runner "$<TARGET_FILE:t3_psx_particle_projection_eval>")
        set_tests_properties(ps1_original_particle_projection PROPERTIES SKIP_RETURN_CODE 77)
        add_test(NAME ps1_original_hud_messages
            COMMAND "${_t3_hud_oracle_python}" "${CMAKE_SOURCE_DIR}/tests/test_psx_hud_messages.py"
                --runner "$<TARGET_FILE:t3_psx_hud_messages_eval>")
        set_tests_properties(ps1_original_hud_messages PROPERTIES SKIP_RETURN_CODE 77)
        add_executable(t3_psx_tap_latch_eval tools/psx_tap_latch_eval.c)
        target_link_libraries(t3_psx_tap_latch_eval PRIVATE tekken3_fight)
        target_compile_options(t3_psx_tap_latch_eval PRIVATE -Wall -Wextra -Werror)
        add_test(NAME ps1_original_tap_latch
            COMMAND "${_t3_hud_oracle_python}" "${CMAKE_SOURCE_DIR}/tests/test_psx_tap_latch.py"
                --runner "$<TARGET_FILE:t3_psx_tap_latch_eval>")
        set_tests_properties(ps1_original_tap_latch PROPERTIES SKIP_RETURN_CODE 77)
        add_executable(t3_psx_reversal_eval tools/psx_reversal_eval.c)
        target_link_libraries(t3_psx_reversal_eval PRIVATE tekken3_fight)
        target_compile_options(t3_psx_reversal_eval PRIVATE -Wall -Wextra -Werror)
        add_test(NAME ps1_original_reversal_condition
            COMMAND "${_t3_hud_oracle_python}" "${CMAKE_SOURCE_DIR}/tests/test_psx_reversal.py"
                --runner "$<TARGET_FILE:t3_psx_reversal_eval>")
        set_tests_properties(ps1_original_reversal_condition PROPERTIES SKIP_RETURN_CODE 77)
        add_executable(t3_psx_reversal_lists_eval tools/psx_reversal_lists_eval.c)
        target_link_libraries(t3_psx_reversal_lists_eval PRIVATE tekken3_fight)
        target_compile_options(t3_psx_reversal_lists_eval PRIVATE -Wall -Wextra -Werror)
        add_test(NAME ps1_original_reversal_lists
            COMMAND "${_t3_hud_oracle_python}" "${CMAKE_SOURCE_DIR}/tests/test_psx_reversal_lists.py"
                --runner "$<TARGET_FILE:t3_psx_reversal_lists_eval>")
        set_tests_properties(ps1_original_reversal_lists PROPERTIES SKIP_RETURN_CODE 77)
        add_executable(t3_psx_reversal_walk_eval tools/psx_reversal_walk_eval.c)
        target_link_libraries(t3_psx_reversal_walk_eval PRIVATE tekken3_fight)
        target_compile_options(t3_psx_reversal_walk_eval PRIVATE -Wall -Wextra -Werror)
        add_test(NAME ps1_original_reversal_walk
            COMMAND "${_t3_hud_oracle_python}" "${CMAKE_SOURCE_DIR}/tests/test_psx_reversal_walk.py"
                --runner "$<TARGET_FILE:t3_psx_reversal_walk_eval>")
        set_tests_properties(ps1_original_reversal_walk PROPERTIES SKIP_RETURN_CODE 77)
        add_test(NAME ps1_original_hud_bar_trace
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tests/test_psx_hud_bar_trace.py"
                --runner "$<TARGET_FILE:t3_psx_hud_bar_eval>")
        set_tests_properties(ps1_original_hud_bar_trace PROPERTIES SKIP_RETURN_CODE 77)
        # The owned match with the original camera on private data, as on the Saturn.
        if(T3_PRIVATE_REPLAY_ASSET_DIR AND T3_LOCAL_CAMERA_BANK)
            add_executable(t3_match_camera_eval tools/psx_match_camera_eval.c
                "${_replay_logic}/t3_local_divmot.c" ${_replay_second} "${_replay_character}/t3_generated_character.c")
            target_include_directories(t3_match_camera_eval PRIVATE "${_replay_logic}" "${_replay_character}")
            t3_add_private_camera(t3_match_camera_eval)
            target_link_libraries(t3_match_camera_eval PRIVATE tekken3_fight m)
            target_compile_options(t3_match_camera_eval PRIVATE -Wall -Wextra -Werror)
            add_test(NAME ps1_owned_match_original_camera COMMAND t3_match_camera_eval)
            add_executable(t3_match_replay_camera_eval tools/psx_match_replay_eval.c
                "${_replay_logic}/t3_local_divmot.c" ${_replay_second}
                "${_replay_character}/t3_generated_character.c"
                "${CMAKE_BINARY_DIR}/generated/private_camera/t3_local_camera.c")
            target_include_directories(t3_match_replay_camera_eval PRIVATE
                "${_replay_logic}" "${_replay_character}" "${CMAKE_BINARY_DIR}/generated/private_camera")
            target_compile_definitions(t3_match_replay_camera_eval PRIVATE T3_REPLAY_OWN_CAMERA=1)
            target_compile_options(t3_match_replay_camera_eval PRIVATE -Wall -Wextra -Werror)
            target_link_libraries(t3_match_replay_camera_eval PRIVATE tekken3_fight m)
            add_executable(t3_psx_camera_edge_eval tools/psx_camera_edge_eval.c
                "${CMAKE_BINARY_DIR}/generated/private_camera/t3_local_camera.c")
            target_include_directories(t3_psx_camera_edge_eval PRIVATE "${CMAKE_BINARY_DIR}/generated/private_camera")
            target_link_libraries(t3_psx_camera_edge_eval PRIVATE tekken3_fight m)
            target_compile_options(t3_psx_camera_edge_eval PRIVATE -Wall -Wextra -Werror)
            add_test(NAME ps1_original_camera_edge_bugs
                COMMAND "${_t3_hud_oracle_python}" "${CMAKE_SOURCE_DIR}/tests/test_psx_camera_edges.py"
                    --runner "$<TARGET_FILE:t3_psx_camera_edge_eval>")
            set_tests_properties(ps1_original_camera_edge_bugs PROPERTIES SKIP_RETURN_CODE 77)
            # These private golden fixtures are Paul versus Law.
            if(_t3_second_bank_enabled AND T3_LOCAL_SECOND_CAMERA_BANK)
                add_test(NAME ps1_original_owned_camera_air_timeout
                    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tests/test_psx_owned_camera.py"
                        --runner "$<TARGET_FILE:t3_match_replay_camera_eval>")
                set_tests_properties(ps1_original_owned_camera_air_timeout PROPERTIES SKIP_RETURN_CODE 77)
                add_test(NAME ps1_original_owned_camera_rng
                    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tests/test_psx_owned_camera.py"
                        --runner "$<TARGET_FILE:t3_match_replay_camera_eval>" --full-state)
                set_tests_properties(ps1_original_owned_camera_rng PROPERTIES SKIP_RETURN_CODE 77)
                add_test(NAME ps1_original_owned_sound_escape
                    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tests/test_psx_owned_sound.py"
                        --runner "$<TARGET_FILE:t3_match_replay_camera_eval>")
                set_tests_properties(ps1_original_owned_sound_escape PROPERTIES SKIP_RETURN_CODE 77)
                add_test(NAME ps1_original_retail_camera_continuous
                    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tests/test_psx_retail_camera.py"
                        --runner "$<TARGET_FILE:t3_match_replay_camera_eval>")
                set_tests_properties(ps1_original_retail_camera_continuous PROPERTIES SKIP_RETURN_CODE 77)
                add_test(NAME ps1_original_effect_pool_continuous
                    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tests/test_psx_effect_pool.py"
                        --runner "$<TARGET_FILE:t3_match_replay_camera_eval>")
                set_tests_properties(ps1_original_effect_pool_continuous PROPERTIES SKIP_RETURN_CODE 77)
            endif()
        endif()
        add_executable(test_stage_backdrop tests/test_stage_backdrop.c)
        target_link_libraries(test_stage_backdrop PRIVATE tekken3_fight m)
        target_compile_options(test_stage_backdrop PRIVATE -Wall -Wextra -Werror)
        add_test(NAME stage_backdrop_line_mapping COMMAND test_stage_backdrop)
        add_executable(test_stage_rules tests/test_stage_rules.c)
        target_link_libraries(test_stage_rules PRIVATE tekken3_fight)
        target_compile_options(test_stage_rules PRIVATE -Wall -Wextra -Werror)
        add_test(NAME stage_rules COMMAND test_stage_rules)
        add_executable(test_stage_format tests/test_stage_format.c)
        target_link_libraries(test_stage_format PRIVATE tekken3_fight)
        target_compile_options(test_stage_format PRIVATE -Wall -Wextra -Werror)
        add_test(NAME stage_format COMMAND test_stage_format)
        if(EXISTS "${CMAKE_SOURCE_DIR}/../lib-saturn/src/hal/vdp2/nbg_logic.hpp")
            enable_language(CXX)
            add_executable(test_vdp2_stage_plan tests/test_vdp2_stage_plan.cpp)
            target_include_directories(test_vdp2_stage_plan PRIVATE "${CMAKE_SOURCE_DIR}/../lib-saturn")
            set_target_properties(test_vdp2_stage_plan PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON)
            target_compile_options(test_vdp2_stage_plan PRIVATE -Wall -Wextra -Werror)
            add_test(NAME vdp2_stage_layer_plan COMMAND test_vdp2_stage_plan)
        endif()
        # Line mapping on given cameras, for scripts/check_backdrop_mapping.py.
        add_executable(t3_stage_backdrop_eval tools/stage_backdrop_eval.c)
        target_link_libraries(t3_stage_backdrop_eval PRIVATE tekken3_fight)
        target_compile_options(t3_stage_backdrop_eval PRIVATE -Wall -Wextra -Werror)
        add_executable(t3_pose_eval tools/psx_pose_eval.c)
        target_link_libraries(t3_pose_eval PRIVATE tekken3_fight)
        target_compile_options(t3_pose_eval PRIVATE -Wall -Wextra -Werror)
        find_package(Python3 REQUIRED COMPONENTS Interpreter)
        add_test(NAME saturn_release_workload_identity
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tests/test_saturn_workload.py")
        add_test(NAME vs_screen_packer
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tests/test_pack_vs_art.py")
        add_test(NAME intro_video_packer
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tests/test_pack_intro_video.py")
        add_test(NAME fighter_draw_gate
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tests/test_fighter_draw_gate.py")
        add_test(NAME ps1_private_kmd_face_ot
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tests/test_kmd_face_ot.py")
        set_tests_properties(ps1_private_kmd_face_ot PROPERTIES SKIP_RETURN_CODE 77)
        add_test(NAME private_stage_converter
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tests/test_stage_packs.py")
        add_test(NAME arcade_stage_bake
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tests/test_arcade_stage_bake.py")
        add_test(NAME arcade_cart
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tests/test_arcade_cart.py")
        add_test(NAME cold_motion_file_layout
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tests/test_cold_motion_file.py")
        add_test(NAME simulation_profile_accounting
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tests/test_simulation_profile.py")
        add_test(NAME ps1_round_flow_snapshot_audit
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_audit_psx_round_flow.py"
                --runner "$<TARGET_FILE:t3_round_flow_eval>")
        add_test(NAME ps1_round_score_snapshot_audit
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_audit_psx_round_score.py"
                --runner "$<TARGET_FILE:t3_round_score_eval>")
        add_executable(test_psx_attachment tests/test_psx_attachment.c)
        target_link_libraries(test_psx_attachment PRIVATE tekken3_fight)
        target_compile_options(test_psx_attachment PRIVATE -Wall -Wextra -Werror)
        add_test(NAME ps1_attachment_dynamics_refusal COMMAND test_psx_attachment)
        add_executable(test_psx_blend_math tests/test_psx_blend_math.c)
        add_executable(test_psx_blend tests/test_psx_blend.c)
        target_link_libraries(test_psx_blend PRIVATE tekken3_fight)
        target_compile_options(test_psx_blend PRIVATE -Wall -Wextra -Werror)
        add_test(NAME ps1_live_transition_blend_modes COMMAND test_psx_blend)
        target_link_libraries(test_psx_blend_math PRIVATE tekken3_fight)
        target_compile_options(test_psx_blend_math PRIVATE -Wall -Wextra -Werror)
        add_test(NAME ps1_blend_math_validation_and_aliasing COMMAND test_psx_blend_math)
        add_executable(t3_blend_math_eval tools/psx_blend_math_eval.c)
        target_link_libraries(t3_blend_math_eval PRIVATE tekken3_fight)
        target_compile_options(t3_blend_math_eval PRIVATE -Wall -Wextra -Werror)
        add_test(NAME ps1_blend_math_upstream_differential
            COMMAND "${Python3_EXECUTABLE}"
                "${CMAKE_SOURCE_DIR}/tests/test_diff_psx_blend_math.py"
                --runner "$<TARGET_FILE:t3_blend_math_eval>"
                --upstream "${CMAKE_SOURCE_DIR}/third_party/Tekken3Remake/tools/research/fight_sim.py")
        add_test(NAME ps1_original_hitapply_ram_adapter
            COMMAND "${Python3_EXECUTABLE}"
                "${CMAKE_SOURCE_DIR}/tests/test_psx_hit_ram_eval.py"
                --runner "$<TARGET_FILE:t3_hit_ram_eval>")
        add_test(NAME ps1_move_clock_upstream_differential
            COMMAND "${Python3_EXECUTABLE}"
                "${CMAKE_SOURCE_DIR}/tests/test_diff_move_clock.py"
                --runner "$<TARGET_FILE:t3_clock_eval>"
                --upstream "${CMAKE_SOURCE_DIR}/third_party/Tekken3Remake/tools/research/fight_sim.py")
        add_test(NAME ps1_private_divmot_pose_export
            COMMAND "${Python3_EXECUTABLE}"
                "${CMAKE_SOURCE_DIR}/tests/test_psx_motion_export.py"
                --runner "$<TARGET_FILE:t3_motion_export>")
        set(_t3_pose_upstream
            "${CMAKE_SOURCE_DIR}/third_party/Tekken3Remake/tools/research/pose.py")
        set(_t3_hit_upstream
            "${CMAKE_SOURCE_DIR}/third_party/Tekken3Remake/tools/research/fight_math.py")
        if(EXISTS "${_t3_hit_upstream}")
            add_test(NAME ps1_exact_collision_upstream_differential
                COMMAND "${Python3_EXECUTABLE}"
                    "${CMAKE_SOURCE_DIR}/tests/test_diff_exact_contact.py"
                    --runner "$<TARGET_FILE:t3_exact_contact_eval>"
                    --upstream "${_t3_hit_upstream}")
            add_test(NAME ps1_hit_damage_upstream_differential
                COMMAND "${Python3_EXECUTABLE}"
                    "${CMAKE_SOURCE_DIR}/tests/test_diff_psx_hit_damage.py"
                    --evaluator "$<TARGET_FILE:t3_hit_eval>"
                    --upstream "${_t3_hit_upstream}")
        endif()
        if(EXISTS "${_t3_pose_upstream}")
            find_package(Python3 REQUIRED COMPONENTS Interpreter)
            add_test(NAME ps1_fk_ik_upstream_differential
                COMMAND "${Python3_EXECUTABLE}"
                    "${CMAKE_SOURCE_DIR}/tests/test_diff_psx_solver.py"
                    --runner "$<TARGET_FILE:t3_pose_eval>"
                    --upstream "${_t3_pose_upstream}")
            add_test(NAME ps1_divmot_batch_fk_ik_coverage
                COMMAND "${Python3_EXECUTABLE}"
                    "${CMAKE_SOURCE_DIR}/tests/test_batch_psx_pose_oracle.py"
                    --exporter "$<TARGET_FILE:t3_motion_export>"
                    --solver "$<TARGET_FILE:t3_pose_eval>"
                    --upstream "${_t3_pose_upstream}")
        else()
            message(STATUS "PS1 reference comparison unavailable: "
                "git submodule update --init third_party/Tekken3Remake")
        endif()
    endif()
endif()
