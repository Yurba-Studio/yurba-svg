cmake_minimum_required(VERSION 3.28)
project(YurbaSVG LANGUAGES C CXX)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

# plutovg: the rasterizer. Its headers are public: Matrix converts to plutovg_matrix_t.
add_library(plutovg STATIC
    third_party/plutovg/source/plutovg-blend.c
    third_party/plutovg/source/plutovg-canvas.c
    third_party/plutovg/source/plutovg-font.c
    third_party/plutovg/source/plutovg-ft-math.c
    third_party/plutovg/source/plutovg-ft-raster.c
    third_party/plutovg/source/plutovg-ft-stroker.c
    third_party/plutovg/source/plutovg-matrix.c
    third_party/plutovg/source/plutovg-paint.c
    third_party/plutovg/source/plutovg-path.c
    third_party/plutovg/source/plutovg-rasterize.c
    third_party/plutovg/source/plutovg-surface.c
)
target_include_directories(plutovg PUBLIC third_party/plutovg/include PRIVATE third_party/plutovg/source)
target_compile_definitions(plutovg PUBLIC PLUTOVG_BUILD_STATIC PRIVATE PLUTOVG_BUILD _CRT_SECURE_NO_WARNINGS)
if(MSVC)
    target_compile_options(plutovg PRIVATE /wd4244 /wd4267 /wd4305 /wd4018 /wd4146)
endif()

add_library(yurba-svg STATIC
    src/graphics.cpp
    src/svg.cpp
    src/svgelement.cpp
    src/svggeometryelement.cpp
    src/svglayoutstate.cpp
    src/svgpaintelement.cpp
    src/svgparser.cpp
    src/svgproperty.cpp
    src/svgrenderstate.cpp
    src/svgtextelement.cpp
)
target_include_directories(yurba-svg PUBLIC include PRIVATE src)
target_compile_definitions(yurba-svg PRIVATE YURBA_SVG_DISABLE_EXTERNAL_RESOURCES _CRT_SECURE_NO_WARNINGS NOMINMAX)
target_link_libraries(yurba-svg PUBLIC plutovg)
target_compile_features(yurba-svg PRIVATE cxx_std_20)
if(MSVC)
    target_compile_options(yurba-svg PRIVATE /wd4244 /wd4267 /wd4305 /wd4018 /wd4146)
endif()

if(PROJECT_IS_TOP_LEVEL)
    get_filename_component(YS_PRESET ${CMAKE_BINARY_DIR} NAME)
    set(YS_TARGETS yurba-svg plutovg)

    add_executable(svg_test tests/svg_test.cpp)
    target_link_libraries(svg_test PRIVATE yurba-svg)
    target_compile_features(svg_test PRIVATE cxx_std_20)
    set_target_properties(svg_test PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_SOURCE_DIR}/dist/${YS_PRESET})
    # the DLL CRT next to the test (Visual Studio's redist files)
    set(CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS_SKIP ON)
    include(InstallRequiredSystemLibraries)
    list(FILTER CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS INCLUDE REGEX "(vcruntime|msvcp)140[^/]*\\.dll$")
    add_custom_command(TARGET svg_test POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different ${CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS} $<TARGET_FILE_DIR:svg_test>
        VERBATIM)

    # find_package(YurbaSVG CONFIG PATHS <this folder>/build/<preset>). yurba_libs and YURBA_IMPORTED_LIBS are what
    # yurba_require of the Yurba projects builds and relinks by.
    export(TARGETS ${YS_TARGETS} FILE ${CMAKE_BINARY_DIR}/YurbaSVGTargets.cmake)
    add_custom_target(yurba_libs)
    add_dependencies(yurba_libs ${YS_TARGETS})
    set(_config "include_guard(GLOBAL)\ninclude(\"\${CMAKE_CURRENT_LIST_DIR}/YurbaSVGTargets.cmake\")\n")
    string(APPEND _config "set_property(GLOBAL APPEND PROPERTY YURBA_IMPORTED_LIBS")
    foreach(t ${YS_TARGETS})
        string(APPEND _config " \"$<TARGET_LINKER_FILE:${t}>\"")
    endforeach()
    string(APPEND _config ")\n")
    file(GENERATE OUTPUT ${CMAKE_BINARY_DIR}/YurbaSVGConfig.cmake CONTENT "${_config}")
endif()
