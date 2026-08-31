# Locates the MSVC toolset, Windows SDK, and llvm-readobj needed for the
# 32-bit clang-cl + lld-link build.

find_program(GRANNY_VSWHERE
  NAMES vswhere.exe vswhere
  PATHS
    "$ENV{ProgramFiles\(x86\)}/Microsoft Visual Studio/Installer"
    "$ENV{ProgramFiles}/Microsoft Visual Studio/Installer"
    "C:/Program Files (x86)/Microsoft Visual Studio/Installer"
    "C:/Program Files/Microsoft Visual Studio/Installer"
)

if(GRANNY_VSWHERE)
  execute_process(
    COMMAND "${GRANNY_VSWHERE}" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    OUTPUT_VARIABLE GRANNY_VS_INSTALL
    OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_QUIET)
endif()

if(NOT GRANNY_VS_INSTALL)
  if(DEFINED ENV{VCINSTALLDIR})
    set(_env_vc "$ENV{VCINSTALLDIR}")
    string(REPLACE "\\" "/" _env_vc "${_env_vc}")
    string(REGEX REPLACE "/+$" "" _env_vc "${_env_vc}")
    get_filename_component(GRANNY_VS_INSTALL "${_env_vc}" DIRECTORY)
  endif()
endif()

if(NOT GRANNY_VS_INSTALL)
  message(FATAL_ERROR "Visual Studio with the VC x86/x64 tools was not found. "
                      "Set GRANNY_VS_INSTALL or install the VS C++ workload.")
endif()

string(REPLACE "\\" "/" GRANNY_VS_INSTALL "${GRANNY_VS_INSTALL}")

# Newest MSVC toolset (VC/Tools/MSVC/<version>).
file(GLOB GRANNY_MSVC_TOOLSETS "${GRANNY_VS_INSTALL}/VC/Tools/MSVC/*")
list(SORT GRANNY_MSVC_TOOLSETS ORDER DESCENDING)
if(NOT GRANNY_MSVC_TOOLSETS)
  message(FATAL_ERROR "No VC/Tools/MSVC toolset under ${GRANNY_VS_INSTALL}")
endif()
list(GET GRANNY_MSVC_TOOLSETS 0 GRANNY_MSVC_TOOLSET)
message(STATUS "Toolchain: MSVC toolset: ${GRANNY_MSVC_TOOLSET}")

# Newest Windows SDK include/lib roots.
foreach(candidate "$ENV{WindowsSdkDir}" "$ENV{ProgramFiles\(x86\)}/Windows Kits/10" "$ENV{ProgramFiles}/Windows Kits/10" "C:/Program Files (x86)/Windows Kits/10" "C:/Program Files/Windows Kits/10")
  if(candidate AND EXISTS "${candidate}/Include")
    set(GRANNY_SDK_ROOT "${candidate}")
    break()
  endif()
endforeach()
if(NOT GRANNY_SDK_ROOT)
  message(FATAL_ERROR "Windows SDK (10.x) include root not found.")
endif()
string(REPLACE "\\" "/" GRANNY_SDK_ROOT "${GRANNY_SDK_ROOT}")

if(DEFINED ENV{WindowsSDKVersion} AND EXISTS "${GRANNY_SDK_ROOT}/Include/$ENV{WindowsSDKVersion}")
  string(REGEX REPLACE "[/\\]+$" "" GRANNY_SDK_VERSION "$ENV{WindowsSDKVersion}")
  set(GRANNY_SDK_INCLUDE_ROOT "${GRANNY_SDK_ROOT}/Include/${GRANNY_SDK_VERSION}")
else()
  file(GLOB GRANNY_SDK_VERSIONS "${GRANNY_SDK_ROOT}/Include/10.*")
  list(SORT GRANNY_SDK_VERSIONS ORDER DESCENDING)
  list(GET GRANNY_SDK_VERSIONS 0 GRANNY_SDK_INCLUDE_ROOT)
  get_filename_component(GRANNY_SDK_VERSION "${GRANNY_SDK_INCLUDE_ROOT}" NAME)
endif()
set(GRANNY_SDK_LIB_ROOT "${GRANNY_SDK_ROOT}/Lib/${GRANNY_SDK_VERSION}")
message(STATUS "Toolchain: Windows SDK ${GRANNY_SDK_VERSION}")

# -imsvc flags for clang-cl and /libpath flags for lld-link.
set(GRANNY_CLANG_IMSVCS
  "-imsvc${GRANNY_MSVC_TOOLSET}/include"
  "-imsvc${GRANNY_SDK_INCLUDE_ROOT}/ucrt"
  "-imsvc${GRANNY_SDK_INCLUDE_ROOT}/shared"
  "-imsvc${GRANNY_SDK_INCLUDE_ROOT}/um")
set(GRANNY_MSVC_LIBPATHS
  "/libpath:${GRANNY_MSVC_TOOLSET}/lib/x86"
  "/libpath:${GRANNY_SDK_LIB_ROOT}/ucrt/x86"
  "/libpath:${GRANNY_SDK_LIB_ROOT}/um/x86")

# llvm-readobj used by export-table verification step.
find_program(GRANNY_LLVM_READOBJ
  NAMES llvm-readobj.exe llvm-readobj
  PATHS
    "${GRANNY_VS_INSTALL}/VC/Tools/Llvm/x64/bin"
    "${GRANNY_VS_INSTALL}/VC/Tools/Llvm/bin"
    "$ENV{ProgramFiles}/LLVM/bin"
    "$ENV{ProgramFiles\(x86\)}/LLVM/bin"
    "C:/Program Files/LLVM/bin"
)

if(NOT GRANNY_LLVM_READOBJ)
  message(FATAL_ERROR "llvm-readobj not found. Set GRANNY_LLVM_READOBJ to the LLVM bin path.")
endif()
message(STATUS "Toolchain: llvm-readobj: ${GRANNY_LLVM_READOBJ}")
