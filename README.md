# open-grn - Open-Source Compatibility Implementation for 32-bit Legacy 3D Game Engines


An open-source PoC replacement for the legacy 32-bit granny.dll (v1.2b, PE i386), focused on achieving drop-in compatibility with Sacred Gold game. 

---

## Purpose & Scope

> **Project Purpose:**  
> This project was developed through clean-room reverse engineering strictly for the purposes of **digital game preservation** and **software interoperability**.

> [!IMPORTANT]
> **Experimental Proof of Concept & AI-Assisted Notice:**  
> This repository is strictly an experimental Proof of Concept (PoC) developed with **100% AI assistance**. It is provided "as is" for educational, archival, and research purposes. The code and documentation may contain errors, inaccuracies, or incomplete behavior. The authors and contributors assume **no responsibility or liability** for any issues, crashes, data loss, or inaccuracies arising from the use, testing, or modification of this project.

### Compatibility Scope
- **Tested Target**: Compatibility has been tested and verified specifically with **Sacred Gold** (2004/2006, `Sacred.exe`).
- **API Implementation & Verification**: All 105 exported functions of the legacy Granny 1.2b ABI are implemented across `src/abi/`. However, end-to-end game compatibility, runtime pipelines, and asset decoding have been validated specifically against the workload of **Sacred Gold**:
  - `.grn` container parsing & chunk stream decoding
  - Model & bone hierarchy transforms and procedural poses
  - Multi-track skeletal animation playback, ADSR envelope blending, and clock progression
  - Direct3D vertex skinning and multi-bone weight blending
  - Asynchronous texture queue and format negotiation
  - Virtual filesystem hooks and game archive package (`.pak`) reading
- Functions and subsystems not exercised by Sacred Gold (such as certain procedural IK setups or unused texture formats) have not been tested against other games and may behave differently under unverified edge cases.

---

## Technology Stack

- **Language**: C++20 (clean-room standard-compliant implementation)
- **Target Architecture**: x86 32-bit (`i686-pc-windows-msvc` / Win32 PE DLL)
- **ABI Specifications**: `__stdcall` calling convention, `#pragma pack(push, 4)`, 4-byte pointer semantics, matching the exact 105 export names and ordinals of legacy `granny.dll` (1.2b)
- **Build System**: CMake 3.25+ with `CMakePresets.json`
- **Supported Compilers**:
  - **Clang-CL** (LLVM 16+) with LLD (`lld-link`)
  - **MSVC** (Visual Studio 2022 / Toolset v143+)
- **Verification Tooling**: LLVM `llvm-readobj` for automated post-link export table verification
- **Asset Utilities**: Python 3.10+ (pure Python container inspector and unpacker)

---

## Repository Structure

```
├── .github/workflows/  # Continuous integration (CI) workflows for GitHub Actions
├── cmake/              # Toolchain discovery, export stub generator, and verification scripts
├── docs/               # Technical documentation on container formats and architecture
├── src/
│   ├── abi/            # stdcall export wrappers matching DLL surface (105 exports)
│   ├── animation/      # Animation tracks, samplers, controls, clock progression, and blending
│   ├── core/           # Memory management, virtual filesystem, handles, and ray-casting
│   ├── format/         # .grn container decoding, chunk parsing, and model materialization
│   ├── include/        # Public headers, ABI definitions, and static layout assertions
│   ├── math/           # Vector, quaternion, matrix, and bounding-box spatial mathematics
│   ├── skeleton/       # Bone hierarchies, rest/procedural poses, and model transforms
│   ├── skinning/       # Vertex skinning, weight blend matrices, and mesh geometry
│   └── texture/        # Texture format queues, lock mechanisms, and palette mappings
├── tests/              # Test suite (integration tests, benchmarks)
│   ├── bench/          # Scaling performance benchmark
│   ├── common/         # Test harness and PAK archive reader
│   └── integration/    # Subsystem integration tests
└── tools/              # Python utilities (grn_dump.py, grn_unpack.py, corpus_sweep.py)
```

---

## Building from Source (x86 / Win32)

### Prerequisites

1. **Visual Studio 2022** (Community, Professional, or Build Tools) with:
   - *Desktop development with C++* workload
   - *MSVC v143 - VS 2022 C++ x64/x86 build tools*
   - *Windows 10 / 11 SDK*
   - *C++ Clang Compiler for Windows* (optional, for Clang-CL builds)
2. **CMake 3.25** or newer (included with Visual Studio or standalone).
3. **LLVM `llvm-readobj`** (included with VS Clang tools or available via standalone LLVM).

---

### Building with CMake Presets (Recommended)

Open **x64_x86 Cross Tools Command Prompt for VS 2022** (or **x86 Native Tools Command Prompt**):

#### Release Build (Optimized)
```bat
# Configure
cmake --preset x86-release

# Build
cmake --build build/x86-release --config Release
```
Output DLL: `build/x86-release/granny.dll`

#### Debug Build (with full debug symbols)
```bat
# Configure
cmake --preset x86-debug

# Build
cmake --build build/x86-debug --config Debug
```
Output DLL: `build/x86-debug/granny.dll`

---

### Building Manually (Without Presets)

```bat
# 1. Configure for 32-bit x86 (Win32)
cmake -B build -G "Visual Studio 17 2022" -A Win32

# 2. Compile Release DLL
cmake --build build --config Release
```

---

### x86 Build Tips & Troubleshooting

- **Architecture Flag**: `granny.dll` **must** be built as a 32-bit (x86 / Win32) binary. Building as x64 will fail to link with 32-bit game executables. Always specify `-A Win32` if generating Visual Studio solutions manually.
- **Export Table Check**: The build pipeline automatically runs `llvm-readobj` to verify that all 105 exported symbols and their ordinals match the reference export definition. If `llvm-readobj` is not found, specify its path via `-DGRANNY_LLVM_READOBJ="C:/path/to/llvm-readobj.exe"`.
- **Diagnostic Logging Build**: To enable diagnostic console/file logging in the DLL, pass `-DGRANNY_LOG=ON` during CMake configuration.

---

## Installation & In-Game Usage

1. Build the Release DLL: `cmake --build build/x86-release --config Release`.
2. Locate the generated `granny.dll` (in `build/x86-release/granny.dll`).
3. Make a backup copy of the original `granny.dll` in your **Sacred Gold** installation directory.
4. Copy the new `granny.dll` into the game directory (replacing the original).
5. Launch `Sacred.exe`.

---

## Python Utilities

The `tools/` folder contains standalone Python scripts for inspecting `.grn` files:

- **`grn_dump.py`**: Quick container structure and chunk stream inspector:
  ```bat
  python tools/grn_dump.py path/to/asset.grn
  ```
- **`grn_unpack.py`**: Extracts textures, models, meshes, and animation tracks:
  ```bat
  python tools/grn_unpack.py path/to/asset.grn --extract-textures ./output_dir
  ```

---

## License

This project is licensed under the [MIT License](LICENSE).

---

## Disclaimer & Trademark Notice

This repository is an independent, open-source experimental research and digital preservation project. It is **not** affiliated with, associated with, sponsored by, endorsed by, or in any way officially connected with **RAD Game Tools**, **Epic Games, Inc.**, **Ascaron Entertainment**, or any of their subsidiaries or affiliates.

All trademarks, registered trademarks, service marks, trade names, and brand names referenced in this repository are the property of their respective owners. Any reference to specific third-party games, formats, or company names is made solely for the purposes of identification, technical description, software interoperability, and digital preservation.
