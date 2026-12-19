# Building

YurbaSVG is two static libraries, a drawing target and two tests, built with CMake and Ninja:

| Target | Header | What it has |
| --- | --- | --- |
| `yurba-svg` | `yurba/svg/svg.h` | Parsing, style, layout, rendering, recording |
| `plutovg` | `plutovg.h` | The rasterizer `yurba-svg` draws with |
| `yurba-svg-draw` | `yurba/svg/draw.h` | Drawing a recording with YurbaDisplay |

`yurba-svg` brings `plutovg` with it. `yurba-svg-draw` is compiled into the target that links it and needs YurbaDisplay's
`yurba-display-draw` in the same CMake project.

## Requirements

| Name | Version | Where |
| --- | --- | --- |
| Visual Studio | 2026 18.11 LTSC or 18.12+ with "Desktop development with C++" (MSVC v145; CMake and Ninja come with it) | https://visualstudio.microsoft.com/ |
| CMake | 3.28+ | with Visual Studio |

The sources are portable C++20 and C11; the presets are for MSVC.

## Building from source

```
cmake --preset x64-release
cmake --build --preset x64-release
```

Run it from a Visual Studio developer prompt of the architecture you build (x64, or x86 for `x86-lite`). The output
is `build\<preset>\yurba-svg.lib`, `build\<preset>\plutovg.lib`, `build\<preset>\YurbaSVGConfig.cmake` and
`dist\<preset>\svg_test.exe`.

`svg_draw_test.exe` is built too when `..\YurbaDisplay\build\<preset>` holds a build of YurbaDisplay.

Every preset uses the DLL release CRT ([`/MD`](https://learn.microsoft.com/en-us/cpp/build/reference/md-mt-ld-use-run-time-library), in Debug too) and puts debug information into the objects ([`/Z7`](https://learn.microsoft.com/en-us/cpp/build/reference/z7-zi-zi-debug-information-format)). A
program that links the libraries must use the same CRT; build with other settings by passing
`-DCMAKE_MSVC_RUNTIME_LIBRARY=...` or by adding the folder to your own project (below).

| Preset | What it is |
| --- | --- |
| `x64-release`, `x64-lite`, `x86-lite` | Release (`x64-lite` is the same build as `x64-release`) |
| `x64-debug` | Debug code with the release CRT |
| `x64-memcheck` | [AddressSanitizer](https://learn.microsoft.com/en-us/cpp/sanitizers/asan) |
| `x64-fuzzer` | AddressSanitizer with libFuzzer coverage |
| `x64-ltcg` | Release with link-time code generation (`/GL`, `/LTCG`) |

The library is built as C++20; its header needs C++17.

## Using it from another CMake project

Add the folder: the libraries are built with your project's compiler settings and CRT, and the test is not built.

```cmake
add_subdirectory(path/to/YurbaSVG YurbaSVG)
target_link_libraries(my_app PRIVATE yurba-svg)
```

Or link a build made with a preset:

```cmake
find_package(YurbaSVG CONFIG REQUIRED PATHS path/to/YurbaSVG/build/x64-release NO_DEFAULT_PATH)
target_link_libraries(my_app PRIVATE yurba-svg)
```

The library reads and writes no files other than those you name (`loadFromFile`, `writeToPng`, font files) and the
system fonts folder; external references in documents (`<image href="file.png">`) are not loaded.

Next: [API](03-api.md).
