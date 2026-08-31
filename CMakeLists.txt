# CMake configuration for the granny.dll replacement.
#
# Builds the 32-bit compatibility DLL (output name granny.dll)
# and verifies the built export table against original_exports.csv.

cmake_minimum_required(VERSION 3.25)

project(open_grn
  VERSION 1.2.0
  DESCRIPTION "open-grn: open-source 32-bit compatibility replacement for legacy 3D game engine DLL (Granny 1.2b)"
  LANGUAGES C CXX)


include(cmake/FindGrannyToolchain.cmake)
include(cmake/gen_exports.cmake)

option(GRANNY_LOG "Enable granny.dll file logger to C:/Temp/granny.log" OFF)

if(NOT GRANNY_TARGET_ARCH STREQUAL "x86")
  message(FATAL_ERROR "This project currently requires GRANNY_TARGET_ARCH=x86 (32-bit ABI).")
endif()

# ---------------------------------------------------------------------------
# Compatibility DLL (output name granny.dll)
# ---------------------------------------------------------------------------
add_library(granny_compat SHARED
  src/core/cookie.cpp
  src/core/file_location.cpp
  src/core/file_system.cpp
  src/core/granny_string.cpp
  src/core/logger.cpp
  src/core/ray_intersect.cpp
  src/core/registry.cpp
  src/core/result_context.cpp
  src/core/session.cpp
  src/format/file_object.cpp
  src/format/old_mesh_parser.cpp
  src/format/old_model.cpp
  src/format/old_model_parser.cpp
  src/format/old_parse.cpp
  src/format/old_texture.cpp
  src/format/bink_decode.cpp
  src/math/bbox.cpp
  src/math/mat3x3.cpp
  src/math/quat.cpp
  src/math/transform_math.cpp
  src/math/vec3.cpp
  src/skeleton/model.cpp
  src/skeleton/model_transform.cpp
  src/skeleton/pose.cpp
  src/skeleton/skeleton_builder.cpp
  src/animation/animation.cpp
  src/animation/control.cpp

  src/animation/interleaved_track.cpp
  src/animation/root_motion.cpp
  src/animation/split_track.cpp
  src/animation/track_sampler.cpp
  src/skinning/mesh_geometry.cpp
  src/skinning/rendering_state.cpp
  src/skinning/skin_blend.cpp
  src/texture/texture_queue.cpp
  src/abi/session_exports.cpp
  src/abi/error_exports.cpp
  src/abi/model_exports.cpp
  src/abi/animation_exports.cpp
  src/abi/animation_parameter_exports.cpp
  src/abi/sequence_exports.cpp
  src/abi/sequence_state_exports.cpp
  src/abi/sequence_transform_exports.cpp
  src/abi/control_exports.cpp
  src/abi/control_create_exports.cpp
  src/abi/cs_transform_exports.cpp
  src/abi/rendering_exports.cpp
  src/abi/pose_transform_exports.cpp
  src/abi/bone_state_exports.cpp
  src/abi/advance_time_exports.cpp
  src/abi/mesh_rendering_exports.cpp
  src/abi/preference_exports.cpp
  src/abi/pose_exports.cpp
  src/abi/pose_bone_exports.cpp
  src/abi/userdata_exports.cpp
  src/abi/texture_exports.cpp
  src/abi/userdata_typed_exports.cpp
  )

set_target_properties(granny_compat PROPERTIES
  OUTPUT_NAME granny
  PREFIX "")

target_include_directories(granny_compat PUBLIC
  ${CMAKE_SOURCE_DIR}/src/include
  PRIVATE
  src
  src/core
  src/math
  src/format
  src/skeleton
  src/animation
  src/skinning
  src/texture
  src/abi)

target_link_libraries(granny_compat PRIVATE user32)

target_compile_options(granny_compat PRIVATE ${GRANNY_CLANG_IMSVCS})
target_compile_definitions(granny_compat PRIVATE _CRT_SECURE_NO_WARNINGS)

if(GRANNY_LOG)
  target_compile_definitions(granny_compat PRIVATE GRANNY_LOG=1)
  message(STATUS "granny: GRANNY_LOG enabled")
endif()
target_link_options(granny_compat PRIVATE ${GRANNY_MSVC_LIBPATHS})

# Link-time export table comes from the generated .def file.
target_link_options(granny_compat PRIVATE "/def:${GRANNY_GENERATED_DEF}")

# Build-time verification: the built DLL's export names + ordinals must
# exactly match the original DLL (cmake/original_exports.csv).
add_custom_command(TARGET granny_compat POST_BUILD
  COMMAND ${CMAKE_COMMAND}
    -DGRANNY_CSV=${CMAKE_SOURCE_DIR}/cmake/original_exports.csv
    -DGRANNY_DLL=$<TARGET_FILE:granny_compat>
    -DGRANNY_READOBJ=${GRANNY_LLVM_READOBJ}
    -P ${CMAKE_SOURCE_DIR}/cmake/verify_exports.cmake
  VERBATIM)

# ---------------------------------------------------------------------------
# Test Suite
# ---------------------------------------------------------------------------
enable_testing()
add_subdirectory(tests)
