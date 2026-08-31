# Test Suite
cmake_minimum_required(VERSION 3.25)

set(TEST_COMMON_SRCS
  ${CMAKE_CURRENT_SOURCE_DIR}/common/test_common.c
  ${CMAKE_CURRENT_SOURCE_DIR}/common/test_common.h
)

set(ORIGINAL_GRANNY_DLL "${CMAKE_SOURCE_DIR}/granny.dll")

function(add_granny_test TEST_NAME SRC_FILE)
  add_executable(${TEST_NAME} ${SRC_FILE} ${TEST_COMMON_SRCS})
  target_include_directories(${TEST_NAME} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/common)
  target_compile_definitions(${TEST_NAME} PRIVATE _CRT_SECURE_NO_WARNINGS)
  target_compile_options(${TEST_NAME} PRIVATE ${GRANNY_CLANG_IMSVCS})
  target_link_options(${TEST_NAME} PRIVATE ${GRANNY_MSVC_LIBPATHS})

  add_test(
    NAME "${TEST_NAME}"
    COMMAND ${CMAKE_COMMAND}
      -DGRANNY_PROBE=$<TARGET_FILE:${TEST_NAME}>
      -DGRANNY_ORIGINAL=${ORIGINAL_GRANNY_DLL}
      -DGRANNY_REPLACEMENT=$<TARGET_FILE:granny_compat>
      -DGRANNY_OUTDIR=${CMAKE_CURRENT_BINARY_DIR}/test_out/${TEST_NAME}
      -P ${CMAKE_SOURCE_DIR}/cmake/run_differential.cmake
  )
endfunction()

add_granny_test(test_filesystem_pak integration/test_filesystem_pak.c)
add_granny_test(test_model_loading integration/test_model_loading.c)
add_granny_test(test_texture_pipeline integration/test_texture_pipeline.c)
add_granny_test(test_animation_params integration/test_animation_params.c)
add_granny_test(test_sequence_lifecycle integration/test_sequence_lifecycle.c)
add_granny_test(test_control_blending integration/test_control_blending.c)
add_granny_test(test_skeleton_bones integration/test_skeleton_bones.c)
add_granny_test(test_equipment_layering integration/test_equipment_layering.c)
add_granny_test(test_mesh_rendering_d3d integration/test_mesh_rendering_d3d.c)
add_granny_test(test_ray_intersection integration/test_ray_intersection.c)
add_granny_test(test_real_pak_pipeline integration/test_real_pak_pipeline.c)
add_granny_test(test_item_orientation integration/test_item_orientation.c)
add_granny_test(test_character_pipeline integration/test_character_pipeline.c)
add_granny_test(test_dwarf_pipeline integration/test_dwarf_pipeline.c)
add_granny_test(test_equipment_corpus integration/test_equipment_corpus.c)
add_granny_test(test_character_selection_menu integration/test_character_selection_menu.c)
add_granny_test(test_npc_and_prop_pipeline integration/test_npc_and_prop_pipeline.c)
add_granny_test(test_multi_animations integration/test_multi_animations.c)
add_granny_test(test_skinned_vertex_corpus integration/test_skinned_vertex_corpus.c)
add_granny_test(test_world_placement integration/test_world_placement.c)
add_granny_test(test_bone_state_placement integration/test_bone_state_placement.c)
add_granny_test(test_wear_unwear_restore integration/test_wear_unwear_restore.c)
add_granny_test(test_animation_playback integration/test_animation_playback.c)
add_granny_test(test_animation_looping integration/test_animation_looping.c)
add_granny_test(test_animation_speed integration/test_animation_speed.c)
add_granny_test(test_delv_animation_corpus integration/test_delv_animation_corpus.c)
add_granny_test(test_late_clock_diagnostic integration/test_late_clock_diagnostic.c)

add_executable(test_pak_sweep integration/test_pak_sweep.c ${TEST_COMMON_SRCS})
target_include_directories(test_pak_sweep PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/common)
target_compile_definitions(test_pak_sweep PRIVATE _CRT_SECURE_NO_WARNINGS)
target_compile_options(test_pak_sweep PRIVATE ${GRANNY_CLANG_IMSVCS})
target_link_options(test_pak_sweep PRIVATE ${GRANNY_MSVC_LIBPATHS})

add_executable(test_corpus_sweep integration/test_corpus_sweep.c ${TEST_COMMON_SRCS})
target_include_directories(test_corpus_sweep PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/common)
target_compile_definitions(test_corpus_sweep PRIVATE _CRT_SECURE_NO_WARNINGS)
target_compile_options(test_corpus_sweep PRIVATE ${GRANNY_CLANG_IMSVCS})
target_link_options(test_corpus_sweep PRIVATE ${GRANNY_MSVC_LIBPATHS})

add_executable(granny_bench bench/granny_bench.c ${TEST_COMMON_SRCS})
target_include_directories(granny_bench PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/common)
target_compile_definitions(granny_bench PRIVATE _CRT_SECURE_NO_WARNINGS)
target_compile_options(granny_bench PRIVATE ${GRANNY_CLANG_IMSVCS})
target_link_options(granny_bench PRIVATE ${GRANNY_MSVC_LIBPATHS})
