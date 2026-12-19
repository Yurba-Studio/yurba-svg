cmake_minimum_required(VERSION 3.28)
project(YurbaSVG LANGUAGES CXX)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

add_library(yurba-svg STATIC
    src/color.cpp
    src/element.cpp
    src/filter_element.cpp
    src/font_face.cpp
    src/geometry_element.cpp
    src/graphics.cpp
    src/image_file.cpp
    src/layout_state.cpp
    src/paint_element.cpp
    src/parser.cpp
    src/path.cpp
    src/property.cpp
    src/record.cpp
    src/render_state.cpp
    src/svg.cpp
    src/text_element.cpp
)
target_include_directories(yurba-svg PUBLIC include PRIVATE src)
target_compile_definitions(yurba-svg PRIVATE _CRT_SECURE_NO_WARNINGS NOMINMAX)
target_link_libraries(yurba-svg PUBLIC dwrite windowscodecs ole32)
target_compile_features(yurba-svg PRIVATE cxx_std_23)
if(MSVC)
    target_compile_options(yurba-svg PRIVATE /wd4244 /wd4267 /wd4305 /wd4018 /wd4146)
endif()

# Draws a recording with YurbaDisplay. It is compiled into the target that links it, which brings YurbaDisplay, so
# yurba-svg builds without it.
add_library(yurba-svg-draw INTERFACE)
target_sources(yurba-svg-draw INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}/src/draw/bitmap.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/draw/filter.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/draw/replay.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/draw/shapes.cpp
)
target_link_libraries(yurba-svg-draw INTERFACE yurba-svg yurba-display-draw)
target_compile_features(yurba-svg-draw INTERFACE cxx_std_23)

if(PROJECT_IS_TOP_LEVEL)
    get_filename_component(YS_PRESET ${CMAKE_BINARY_DIR} NAME)
    set(YS_TARGETS yurba-svg yurba-svg-draw)

    add_executable(svg_test tests/svg_test.cpp)
    target_link_libraries(svg_test PRIVATE yurba-svg)
    target_compile_features(svg_test PRIVATE cxx_std_23)
    set_target_properties(svg_test PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_SOURCE_DIR}/dist/${YS_PRESET})
    # the DLL CRT next to the test (Visual Studio's redist files)
    set(CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS_SKIP ON)
    include(InstallRequiredSystemLibraries)
    list(FILTER CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS INCLUDE REGEX "(vcruntime|msvcp)140[^/]*\\.dll$")
    add_custom_command(TARGET svg_test POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different ${CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS} $<TARGET_FILE_DIR:svg_test>
        VERBATIM)

    # the drawing test, with YurbaDisplay's build of the same preset next to this project
    set(YS_DISPLAY ${CMAKE_SOURCE_DIR}/../YurbaDisplay/build/${YS_PRESET}/YurbaDisplayConfig.cmake)
    if(WIN32 AND EXISTS ${YS_DISPLAY})
        include(${YS_DISPLAY})
        add_executable(svg_draw_test tests/svg_draw_test.cpp)
        target_link_libraries(svg_draw_test PRIVATE yurba-svg-draw yurba-display-image)
        target_compile_definitions(svg_draw_test PRIVATE NOMINMAX SVG_TEST_PICTURES="${CMAKE_SOURCE_DIR}/tests/pictures")
        set_target_properties(svg_draw_test PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_SOURCE_DIR}/dist/${YS_PRESET})
    endif()

    # find_package(YurbaSVG CONFIG PATHS <this folder>/build/<preset>). yurba_libs and YURBA_IMPORTED_LIBS are what
    # yurba_require of the Yurba projects builds and relinks by.
    export(TARGETS ${YS_TARGETS} FILE ${CMAKE_BINARY_DIR}/YurbaSVGTargets.cmake)
    add_custom_target(yurba_libs)
    add_dependencies(yurba_libs ${YS_TARGETS})
    set(_config "include_guard(GLOBAL)\ninclude(\"\${CMAKE_CURRENT_LIST_DIR}/YurbaSVGTargets.cmake\")\n")
    string(APPEND _config "set_property(GLOBAL APPEND PROPERTY YURBA_IMPORTED_LIBS \"$<TARGET_LINKER_FILE:yurba-svg>\")\n")
    file(GENERATE OUTPUT ${CMAKE_BINARY_DIR}/YurbaSVGConfig.cmake CONTENT "${_config}")
endif()
