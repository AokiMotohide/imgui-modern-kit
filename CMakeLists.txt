cmake_minimum_required(VERSION 3.20)
if(POLICY CMP0141)
    cmake_policy(SET CMP0141 NEW)
endif()

project(imgui-modern-kit VERSION 4.3.0 LANGUAGES CXX)

if(CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
    set(IMKIT_IS_TOP_LEVEL ON)
else()
    set(IMKIT_IS_TOP_LEVEL OFF)
endif()

option(IMKIT_BUILD_GALLERY "Build the ImKit development gallery" ${IMKIT_IS_TOP_LEVEL})
option(IMKIT_BUILD_DESIGN_GALLERY "Build the experimental theme comparison gallery" OFF)
option(IMKIT_BUILD_TESTS "Build the ImKit foundation tests" ${IMKIT_IS_TOP_LEVEL})
if(WIN32 AND IMKIT_IS_TOP_LEVEL)
    set(IMKIT_WINDOW_FRAME_WIN32_DEFAULT ON)
else()
    set(IMKIT_WINDOW_FRAME_WIN32_DEFAULT OFF)
endif()
if(APPLE AND IMKIT_IS_TOP_LEVEL)
    set(IMKIT_WINDOW_FRAME_MACOS_DEFAULT ON)
else()
    set(IMKIT_WINDOW_FRAME_MACOS_DEFAULT OFF)
endif()
option(IMKIT_BUILD_WINDOW_FRAME_WIN32 "Build the borrowed HWND window-frame adapter" ${IMKIT_WINDOW_FRAME_WIN32_DEFAULT})
option(IMKIT_BUILD_WINDOW_FRAME_MACOS "Build the borrowed NSWindow window-frame adapter" ${IMKIT_WINDOW_FRAME_MACOS_DEFAULT})
option(IMKIT_BUILD_WINDOW_FRAME_DEMO_MACOS "Build the lightweight macOS window-frame demo" OFF)
option(IMKIT_ENABLE_PCH "Use precompiled headers for faster local development builds" OFF)

function(imkit_configure_target_build target is_executable)
    set_property(TARGET "${target}" PROPERTY MSVC_DEBUG_INFORMATION_FORMAT Embedded)
endfunction()

set(IMKIT_FONT_ASSET_DIR "${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts"
    CACHE INTERNAL "ImKit optional host font assets" FORCE)
include(cmake/imkitFontAssets.cmake)

if(NOT DEFINED IMKIT_IMGUI_TARGET)
    set(IMKIT_IMGUI_TARGET "" CACHE STRING "Existing Dear ImGui CMake target used by ImKit")
endif()

include(cmake/Dependencies.cmake)

set(IMKIT_USES_BUNDLED_IMGUI OFF)
set(IMKIT_IMGUI_SOURCE_DIR "")

if(IMKIT_IMGUI_TARGET STREQUAL "")
    if(NOT IMKIT_IS_TOP_LEVEL)
        message(FATAL_ERROR
            "IMKIT_IMGUI_TARGET is required when imgui-modern-kit is added as a subdirectory. "
            "Create the host Dear ImGui target first and set IMKIT_IMGUI_TARGET to its name.")
    endif()

    imkit_provide_bundled_imgui(IMKIT_IMGUI_TARGET IMKIT_IMGUI_SOURCE_DIR)
    set(IMKIT_USES_BUNDLED_IMGUI ON)
endif()

if(NOT TARGET "${IMKIT_IMGUI_TARGET}")
    message(FATAL_ERROR
        "IMKIT_IMGUI_TARGET names '${IMKIT_IMGUI_TARGET}', but no such CMake target exists. "
        "Create the Dear ImGui target before adding imgui-modern-kit.")
endif()

# Easing and keyframe-track arithmetic with no Dear ImGui dependency (imkit/easing.h, imkit/motion_curve.h).
add_library(imkit_motion STATIC src/easing.cpp src/motion_curve.cpp)
add_library(imkit::motion ALIAS imkit_motion)
target_compile_features(imkit_motion PUBLIC cxx_std_20)
target_include_directories(imkit_motion
    PUBLIC
        "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
        "$<INSTALL_INTERFACE:include>"
)
set_target_properties(imkit_motion PROPERTIES EXPORT_NAME motion DEBUG_POSTFIX d)
imkit_configure_target_build(imkit_motion FALSE)
target_compile_options(imkit_motion PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
target_compile_options(imkit_motion PRIVATE "$<$<CXX_COMPILER_ID:MSVC>:/pathmap:${CMAKE_CURRENT_SOURCE_DIR}=imkit>")
target_compile_options(imkit_motion PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/experimental:deterministic>)

add_library(imkit STATIC src/part_style.cpp src/widgets.cpp src/widgets_controls.cpp src/widgets_containers.cpp src/theme.cpp src/theme_text.cpp src/decor.cpp src/motion.cpp src/components.cpp src/components_layout.cpp src/component_internal.cpp src/draw_internal.cpp src/icons.cpp src/icons_data.cpp src/accessibility.cpp src/patterns.cpp src/workflow.cpp src/toast.cpp src/charts.cpp src/range_slider.cpp src/transfer_curve.cpp src/ptz.cpp src/shell.cpp src/window_frame.cpp)
add_library(imkit::imkit ALIAS imkit)

target_compile_features(imkit PUBLIC cxx_std_20)
target_include_directories(imkit
    PUBLIC
        "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
        "$<INSTALL_INTERFACE:include>"
)
target_link_libraries(imkit PUBLIC imkit_motion "$<BUILD_INTERFACE:${IMKIT_IMGUI_TARGET}>" "$<INSTALL_INTERFACE:imkit::host_imgui>")
set_target_properties(imkit PROPERTIES DEBUG_POSTFIX d)
imkit_configure_target_build(imkit FALSE)
target_compile_options(imkit PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
target_compile_options(imkit PRIVATE "$<$<CXX_COMPILER_ID:MSVC>:/pathmap:${CMAKE_CURRENT_SOURCE_DIR}=imkit>")
target_compile_options(imkit PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/experimental:deterministic>)
if(MSVC)
    get_filename_component(IMKIT_MSVC_ROOT "${CMAKE_CXX_COMPILER}/../../../.." ABSOLUTE)
    target_compile_options(imkit PRIVATE "/pathmap:${IMKIT_MSVC_ROOT}=toolchain/msvc")
    get_filename_component(IMKIT_WINDOWS_KITS_ROOT
        "[HKEY_LOCAL_MACHINE\\SOFTWARE\\Microsoft\\Windows Kits\\Installed Roots;KitsRoot10]" ABSOLUTE)
    if(EXISTS "${IMKIT_WINDOWS_KITS_ROOT}/Include")
        target_compile_options(imkit PRIVATE "/pathmap:${IMKIT_WINDOWS_KITS_ROOT}=toolchain/windows-sdk")
    endif()
endif()

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)
option(IMKIT_BUILD_ACCESSIBILITY_WIN32 "Build the host-owned HWND UI Automation adapter" OFF)
option(IMKIT_BUILD_ACCESSIBILITY_MACOS "Build the host-owned NSAccessibility adapter" ${IMKIT_WINDOW_FRAME_MACOS_DEFAULT})
if(IMKIT_BUILD_ACCESSIBILITY_WIN32)
    if(NOT WIN32)
        message(FATAL_ERROR "IMKIT_BUILD_ACCESSIBILITY_WIN32 requires Windows")
    endif()
    add_library(imkit_accessibility_win32 STATIC src/accessibility_win32.cpp)
    add_library(imkit::accessibility_win32 ALIAS imkit_accessibility_win32)
    set_target_properties(imkit_accessibility_win32 PROPERTIES EXPORT_NAME accessibility_win32 DEBUG_POSTFIX d)
    imkit_configure_target_build(imkit_accessibility_win32 FALSE)
    target_link_libraries(imkit_accessibility_win32 PUBLIC imkit::imkit PRIVATE uiautomationcore oleaut32 user32)
    target_compile_definitions(imkit_accessibility_win32 PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
    install(TARGETS imkit_accessibility_win32 EXPORT imkitTargets ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR})
endif()
if(IMKIT_BUILD_ACCESSIBILITY_MACOS)
    if(NOT APPLE)
        message(FATAL_ERROR "IMKIT_BUILD_ACCESSIBILITY_MACOS requires macOS")
    endif()
    enable_language(OBJCXX)
    add_library(imkit_accessibility_macos STATIC src/accessibility_macos.mm)
    add_library(imkit::accessibility_macos ALIAS imkit_accessibility_macos)
    set_target_properties(imkit_accessibility_macos PROPERTIES EXPORT_NAME accessibility_macos DEBUG_POSTFIX d)
    target_link_libraries(imkit_accessibility_macos PUBLIC imkit::imkit PRIVATE "-framework Cocoa")
    target_compile_options(imkit_accessibility_macos PRIVATE -fobjc-arc)
    install(TARGETS imkit_accessibility_macos EXPORT imkitTargets ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR})
    install(FILES include/imkit/accessibility_macos.h DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/imkit)
endif()
if(IMKIT_BUILD_WINDOW_FRAME_WIN32)
    if(NOT WIN32)
        message(FATAL_ERROR "IMKIT_BUILD_WINDOW_FRAME_WIN32 requires Windows")
    endif()
    add_library(imkit_window_frame_win32 STATIC src/window_frame_win32.cpp)
    add_library(imkit::window_frame_win32 ALIAS imkit_window_frame_win32)
    set_target_properties(imkit_window_frame_win32 PROPERTIES EXPORT_NAME window_frame_win32 DEBUG_POSTFIX d)
    imkit_configure_target_build(imkit_window_frame_win32 FALSE)
    target_link_libraries(imkit_window_frame_win32 PUBLIC imkit::imkit PRIVATE comctl32 dwmapi user32)
    target_compile_definitions(imkit_window_frame_win32 PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
    install(TARGETS imkit_window_frame_win32 EXPORT imkitTargets ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR})
    install(FILES include/imkit/window_frame_win32.h DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/imkit)
endif()
if(IMKIT_BUILD_WINDOW_FRAME_MACOS)
    if(NOT APPLE)
        message(FATAL_ERROR "IMKIT_BUILD_WINDOW_FRAME_MACOS requires macOS")
    endif()
    enable_language(OBJCXX)
    add_library(imkit_window_frame_macos STATIC src/window_frame_macos.mm)
    add_library(imkit::window_frame_macos ALIAS imkit_window_frame_macos)
    set_target_properties(imkit_window_frame_macos PROPERTIES EXPORT_NAME window_frame_macos DEBUG_POSTFIX d)
    target_link_libraries(imkit_window_frame_macos PUBLIC imkit::imkit PRIVATE "-framework Cocoa")
    install(TARGETS imkit_window_frame_macos EXPORT imkitTargets ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR})
    install(FILES include/imkit/window_frame_macos.h DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/imkit)
endif()
add_library(imkit_editor_core STATIC src/editor_core.cpp src/editor_canvas.cpp)
add_library(imkit::editor_core ALIAS imkit_editor_core)
set_target_properties(imkit_editor_core PROPERTIES EXPORT_NAME editor_core DEBUG_POSTFIX d)
imkit_configure_target_build(imkit_editor_core FALSE)
target_link_libraries(imkit_editor_core PUBLIC imkit::imkit)
target_compile_options(imkit_editor_core PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
install(TARGETS imkit_editor_core EXPORT imkitTargets ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR})
add_library(imkit_video STATIC src/video.cpp src/video_edit.cpp src/video_monitors.cpp)
add_library(imkit::video ALIAS imkit_video)
set_target_properties(imkit_video PROPERTIES EXPORT_NAME video DEBUG_POSTFIX d)
imkit_configure_target_build(imkit_video FALSE)
target_link_libraries(imkit_video PUBLIC imkit::editor_core)
target_compile_options(imkit_video PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
install(TARGETS imkit_video EXPORT imkitTargets ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR})
add_library(imkit_cg STATIC src/cg.cpp src/preview.cpp)
add_library(imkit::cg ALIAS imkit_cg)
set_target_properties(imkit_cg PROPERTIES EXPORT_NAME cg DEBUG_POSTFIX d)
imkit_configure_target_build(imkit_cg FALSE)
target_link_libraries(imkit_cg PUBLIC imkit::editor_core)
target_compile_options(imkit_cg PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
add_library(imkit_editor_suite INTERFACE)
add_library(imkit::editor_suite ALIAS imkit_editor_suite)
set_target_properties(imkit_editor_suite PROPERTIES EXPORT_NAME editor_suite)
target_link_libraries(imkit_editor_suite INTERFACE imkit::editor_core imkit::video imkit::cg)
install(TARGETS imkit_cg imkit_editor_suite EXPORT imkitTargets ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR})
# Optional Show module: live, schedule, rule, beat and script components for media servers and show control.
add_library(imkit_show STATIC src/show/common.cpp src/show/controls.cpp src/show/live.cpp src/show/rules.cpp src/show/rules_ui.cpp src/show/schedule.cpp src/show/schedule_ui.cpp src/show/beat.cpp src/show/script.cpp src/show/image.cpp src/show/surface.cpp src/show/led_color.cpp src/show/led_view.cpp src/show/address.cpp)
add_library(imkit::show ALIAS imkit_show)
set_target_properties(imkit_show PROPERTIES EXPORT_NAME show DEBUG_POSTFIX d)
imkit_configure_target_build(imkit_show FALSE)
target_link_libraries(imkit_show PUBLIC imkit::editor_core)
target_include_directories(imkit_show PRIVATE src)
target_compile_options(imkit_show PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
if(IMKIT_ENABLE_PCH AND IMKIT_IS_TOP_LEVEL AND NOT APPLE)
    target_precompile_headers(imkit_show PRIVATE
        <imgui.h> <imkit/theme.h> <imkit/components.h> <algorithm> <array> <cmath> <span>)
endif()
install(TARGETS imkit_show EXPORT imkitTargets ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR})
add_library(imkit_preview_opengl3 STATIC src/preview_opengl3.cpp)
add_library(imkit::preview_opengl3 ALIAS imkit_preview_opengl3)
set_target_properties(imkit_preview_opengl3 PROPERTIES EXPORT_NAME preview_opengl3 DEBUG_POSTFIX d)
imkit_configure_target_build(imkit_preview_opengl3 FALSE)
target_link_libraries(imkit_preview_opengl3 PUBLIC imkit::cg)
install(TARGETS imkit_preview_opengl3 EXPORT imkitTargets ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR})
if(APPLE)
    enable_language(OBJCXX)
    add_library(imkit_preview_metal STATIC src/preview_metal.mm)
    add_library(imkit::preview_metal ALIAS imkit_preview_metal)
    set_target_properties(imkit_preview_metal PROPERTIES EXPORT_NAME preview_metal DEBUG_POSTFIX d)
    target_link_libraries(imkit_preview_metal PUBLIC imkit::cg PRIVATE "-framework Metal" "-framework QuartzCore")
    install(TARGETS imkit_preview_metal EXPORT imkitTargets ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR})
endif()
install(TARGETS imkit imkit_motion EXPORT imkitTargets ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR})
install(DIRECTORY include/imkit DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
    PATTERN "window_frame_win32.h" EXCLUDE
    PATTERN "window_frame_macos.h" EXCLUDE
    PATTERN "accessibility_macos.h" EXCLUDE)
install(EXPORT imkitTargets NAMESPACE imkit:: DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/imkit)
set(IMKIT_SDK_SYSTEM_NAME "${CMAKE_SYSTEM_NAME}")
set(IMKIT_SDK_PROCESSOR "${CMAKE_SYSTEM_PROCESSOR}")
set(IMKIT_SDK_ARCHITECTURES "${CMAKE_OSX_ARCHITECTURES}")
set(IMKIT_SDK_COMPILER_ID "${CMAKE_CXX_COMPILER_ID}")
set(IMKIT_SDK_COMPILER_VERSION "${CMAKE_CXX_COMPILER_VERSION}")
set(IMKIT_SDK_POINTER_SIZE "${CMAKE_SIZEOF_VOID_P}")
set(IMKIT_SDK_IMGUI_COMMIT "${IMKIT_IMGUI_COMMIT}")
configure_package_config_file(cmake/imkitConfig.cmake.in "${CMAKE_CURRENT_BINARY_DIR}/imkitConfig.cmake" INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/imkit)
write_basic_package_version_file("${CMAKE_CURRENT_BINARY_DIR}/imkitConfigVersion.cmake" VERSION ${PROJECT_VERSION} COMPATIBILITY SameMinorVersion)
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/imkitConfig.cmake" "${CMAKE_CURRENT_BINARY_DIR}/imkitConfigVersion.cmake" DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/imkit)
install(FILES README.md README.ja.md LICENSE THIRD_PARTY_NOTICES.md CHANGELOG.md DESTINATION .)
install(FILES website/public/media/imkit-poster.jpg DESTINATION website/public/media)
install(DIRECTORY docs/ DESTINATION docs
    PATTERN "precision-layers-implementation-prompt.md" EXCLUDE
    PATTERN "completion-plan.md" EXCLUDE
    PATTERN "design-proposals.md" EXCLUDE
    PATTERN "design-refinements.md" EXCLUDE)
install(DIRECTORY examples/consumer DESTINATION examples)
install(DIRECTORY assets/icons/ DESTINATION share/imkit/icons
    PATTERN "originals" EXCLUDE PATTERN "rejected" EXCLUDE)
install(DIRECTORY assets/fonts/ DESTINATION share/imkit/fonts)
install(FILES cmake/imkitFontAssets.cmake DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/imkit)
install(FILES examples/design_gallery/assets/OFL.txt examples/design_gallery/assets/NotoSansJP-OFL.txt
    DESTINATION examples/design_gallery/assets)

if(IMKIT_BUILD_GALLERY OR IMKIT_BUILD_DESIGN_GALLERY OR IMKIT_BUILD_WINDOW_FRAME_DEMO_MACOS)
    if((IMKIT_BUILD_GALLERY OR IMKIT_BUILD_DESIGN_GALLERY) AND NOT (WIN32 OR APPLE))
        message(FATAL_ERROR "Gallery hosts are supported on Windows and macOS.")
    endif()
    if(IMKIT_IMGUI_SOURCE_DIR STREQUAL "")
        imkit_find_imgui_source_dir_from_target(
            "${IMKIT_IMGUI_TARGET}"
            IMKIT_IMGUI_SOURCE_DIR
        )
    endif()

    if(IMKIT_IMGUI_SOURCE_DIR STREQUAL "")
        message(FATAL_ERROR
            "IMKIT_BUILD_GALLERY requires access to the official Dear ImGui backend sources. "
            "The source directory could not be inferred from IMKIT_IMGUI_TARGET include paths.")
    endif()

    imkit_provide_gallery_dependencies(
        "${IMKIT_IMGUI_TARGET}"
        "${IMKIT_IMGUI_SOURCE_DIR}"
        IMKIT_GALLERY_BACKEND_TARGET
    )
endif()

if(IMKIT_BUILD_GALLERY)
    if(WIN32 AND NOT TARGET imkit_window_frame_win32)
        message(FATAL_ERROR "Windows Gallery requires IMKIT_BUILD_WINDOW_FRAME_WIN32")
    endif()
    if(APPLE AND NOT TARGET imkit_window_frame_macos)
        message(FATAL_ERROR "macOS Gallery requires IMKIT_BUILD_WINDOW_FRAME_MACOS")
    endif()
    if(APPLE)
        set(IMKIT_GALLERY_MAIN examples/gallery/main_macos.mm)
    else()
        set(IMKIT_GALLERY_MAIN
            examples/gallery/main.cpp
            examples/gallery/gallery_verify.cpp
            examples/gallery/gallery_capture_motion.cpp
            examples/gallery/gallery_verify_models.cpp
            examples/design_gallery/capture.cpp)
    endif()
    add_executable(imkit_gallery
        ${IMKIT_GALLERY_MAIN}
        examples/gallery/gallery.cpp
        examples/gallery/design_pages.cpp
        examples/gallery/workflow_pages.cpp
        examples/gallery/toast_page.cpp
        examples/gallery/glow_page.cpp
        examples/gallery/charts_page.cpp
        examples/gallery/forms_page.cpp
        examples/gallery/ptz_page.cpp
        examples/gallery/show_pages.cpp
        examples/gallery/show_live_page.cpp
        examples/gallery/show_rules_page.cpp
        examples/gallery/show_schedule_page.cpp
        examples/gallery/show_beat_page.cpp
        examples/gallery/show_script_page.cpp
        examples/gallery/show_surface_page.cpp
        examples/gallery/show_led_page.cpp
        examples/gallery/show_images_page.cpp
        examples/gallery/look_pages.cpp
        examples/gallery/start_page.cpp
        examples/gallery/editor_workspaces.cpp
        examples/gallery/editor_workspaces_events.cpp
        examples/gallery/editor_video_workspace.cpp
        examples/gallery/editor_cg_workspace.cpp
        examples/gallery/allocation_probe.cpp
        examples/gallery/gallery.h
    )
    target_compile_features(imkit_gallery PRIVATE cxx_std_20)
    imkit_configure_target_build(imkit_gallery TRUE)
    set_target_properties(imkit_gallery PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/catalog")
    target_compile_options(imkit_gallery PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
    target_compile_definitions(imkit_gallery PRIVATE $<$<BOOL:${WIN32}>:NOMINMAX;WIN32_LEAN_AND_MEAN>)
    target_include_directories(imkit_gallery PRIVATE examples/gallery)
    if(IMKIT_ENABLE_PCH AND IMKIT_IS_TOP_LEVEL AND NOT APPLE)
        target_precompile_headers(imkit_gallery PRIVATE
            <imgui.h> <imkit/theme.h> <imkit/components.h> <algorithm> <array> <cmath> <cstdint> <span> <string> <string_view> <vector>)
    endif()
    target_link_libraries(imkit_gallery
        PRIVATE
            imkit::imkit
            imkit::editor_suite
            imkit::show
            imkit::preview_opengl3
            "${IMKIT_GALLERY_BACKEND_TARGET}"
    )
    if(WIN32)
        target_link_libraries(imkit_gallery PRIVATE imkit::window_frame_win32 windowscodecs ole32 comctl32 dwmapi)
    else()
        target_link_libraries(imkit_gallery PRIVATE imkit::window_frame_macos imkit::preview_metal
            "-framework Cocoa" "-framework Metal" "-framework QuartzCore")
        set_target_properties(imkit_gallery PROPERTIES MACOSX_BUNDLE TRUE)
    endif()
    imkit_copy_font_assets(imkit_gallery "design-assets")
endif()

if(IMKIT_BUILD_WINDOW_FRAME_DEMO_MACOS)
    if(NOT APPLE OR NOT TARGET imkit_window_frame_macos)
        message(FATAL_ERROR "IMKIT_BUILD_WINDOW_FRAME_DEMO_MACOS requires macOS and IMKIT_BUILD_WINDOW_FRAME_MACOS")
    endif()
    add_executable(imkit_window_frame_demo_macos examples/window_frame_macos/main.mm)
    target_compile_features(imkit_window_frame_demo_macos PRIVATE cxx_std_20)
    target_link_libraries(imkit_window_frame_demo_macos PRIVATE
        imkit::imkit imkit::window_frame_macos "${IMKIT_GALLERY_BACKEND_TARGET}" "-framework Cocoa")
endif()

if(IMKIT_BUILD_DESIGN_GALLERY)
    if(WIN32)
        add_executable(imkit_design_gallery
            examples/design_gallery/main.cpp
            examples/design_gallery/design_lab.cpp
            examples/design_gallery/capture.cpp
        )
        target_compile_features(imkit_design_gallery PRIVATE cxx_std_20)
        target_compile_options(imkit_design_gallery PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
        target_compile_definitions(imkit_design_gallery PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
        target_link_libraries(imkit_design_gallery PRIVATE imkit::imkit
            "${IMKIT_GALLERY_BACKEND_TARGET}" windowscodecs ole32)
        imkit_copy_font_assets(imkit_design_gallery "design-assets")
    else()
        message(STATUS "The full macOS Gallery contains the design pages; standalone capture remains Windows-only")
    endif()
endif()

if(IMKIT_BUILD_TESTS)
    include(CTest)
    if(IMKIT_ENABLE_PCH AND IMKIT_IS_TOP_LEVEL AND NOT APPLE)
        add_library(imkit_test_pch STATIC tests/pch_anchor.cpp)
        target_link_libraries(imkit_test_pch PRIVATE imkit::imkit)
        imkit_configure_target_build(imkit_test_pch FALSE)
        target_precompile_headers(imkit_test_pch PRIVATE
            <imgui.h> <imkit/theme.h> <algorithm> <array> <cmath> <cstdio> <string_view>)
    endif()
    add_executable(imkit_toast_test tests/toast.cpp)
    target_link_libraries(imkit_toast_test PRIVATE imkit::imkit)
    add_test(NAME imkit.toast COMMAND imkit_toast_test)
    add_executable(imkit_toast_api_compile tests/toast_api_compile.cpp)
    target_link_libraries(imkit_toast_api_compile PRIVATE imkit::imkit)
    add_test(NAME imkit.toast_api_compile COMMAND imkit_toast_api_compile)
    add_executable(imkit_charts_test tests/charts.cpp)
    target_link_libraries(imkit_charts_test PRIVATE imkit::imkit)
    add_test(NAME imkit.charts COMMAND imkit_charts_test)
    add_executable(imkit_charts_api_compile tests/charts_api_compile.cpp)
    target_link_libraries(imkit_charts_api_compile PRIVATE imkit::imkit)
    add_test(NAME imkit.charts_api_compile COMMAND imkit_charts_api_compile)
    add_executable(imkit_ptz_test tests/ptz.cpp)
    target_link_libraries(imkit_ptz_test PRIVATE imkit::imkit)
    add_test(NAME imkit.ptz COMMAND imkit_ptz_test)
    add_executable(imkit_show_controls_test tests/show_controls.cpp)
    target_link_libraries(imkit_show_controls_test PRIVATE imkit::show)
    add_test(NAME imkit.show_controls COMMAND imkit_show_controls_test)
    add_executable(imkit_show_live_test tests/show_live.cpp)
    target_link_libraries(imkit_show_live_test PRIVATE imkit::show)
    add_test(NAME imkit.show_live COMMAND imkit_show_live_test)
    add_executable(imkit_show_rules_test tests/show_rules.cpp)
    target_link_libraries(imkit_show_rules_test PRIVATE imkit::show)
    add_test(NAME imkit.show_rules COMMAND imkit_show_rules_test)
    add_executable(imkit_show_schedule_test tests/show_schedule.cpp)
    target_link_libraries(imkit_show_schedule_test PRIVATE imkit::show)
    add_test(NAME imkit.show_schedule COMMAND imkit_show_schedule_test)
    add_executable(imkit_show_beat_test tests/show_beat.cpp)
    target_link_libraries(imkit_show_beat_test PRIVATE imkit::show)
    add_test(NAME imkit.show_beat COMMAND imkit_show_beat_test)
    add_executable(imkit_show_api_compile tests/show_api_compile.cpp)
    target_link_libraries(imkit_show_api_compile PRIVATE imkit::show)
    add_test(NAME imkit.show_api_compile COMMAND imkit_show_api_compile)
    add_executable(imkit_show_script_test tests/show_script.cpp)
    target_link_libraries(imkit_show_script_test PRIVATE imkit::show)
    add_test(NAME imkit.show_script COMMAND imkit_show_script_test)
    add_executable(imkit_show_surface_test tests/show_surface.cpp)
    target_link_libraries(imkit_show_surface_test PRIVATE imkit::show)
    add_test(NAME imkit.show_surface COMMAND imkit_show_surface_test)
    add_executable(imkit_show_image_test tests/show_image.cpp)
    target_link_libraries(imkit_show_image_test PRIVATE imkit::show)
    add_test(NAME imkit.show_image COMMAND imkit_show_image_test)
    add_executable(imkit_show_led_test tests/show_led.cpp)
    target_link_libraries(imkit_show_led_test PRIVATE imkit::show)
    add_test(NAME imkit.show_led COMMAND imkit_show_led_test)
    add_executable(imkit_ptz_api_compile tests/ptz_api_compile.cpp)
    target_link_libraries(imkit_ptz_api_compile PRIVATE imkit::imkit)
    add_test(NAME imkit.ptz_api_compile COMMAND imkit_ptz_api_compile)
    add_executable(imkit_workflow_test tests/workflow.cpp examples/gallery/allocation_probe.cpp)
    target_link_libraries(imkit_workflow_test PRIVATE imkit::editor_core)
    add_test(NAME imkit.workflow COMMAND imkit_workflow_test)
    add_executable(imkit_workflow_api_compile tests/workflow_api_compile.cpp)
    target_link_libraries(imkit_workflow_api_compile PRIVATE imkit::editor_core)
    add_test(NAME imkit.workflow_api_compile COMMAND imkit_workflow_api_compile)
    add_executable(imkit_design_system_test tests/design_system.cpp examples/gallery/allocation_probe.cpp)
    target_link_libraries(imkit_design_system_test PRIVATE imkit::imkit)
    add_test(NAME imkit.design_system COMMAND imkit_design_system_test)
    add_executable(imkit_design_api_compile tests/design_api_compile.cpp)
    target_link_libraries(imkit_design_api_compile PRIVATE imkit::imkit)
    add_test(NAME imkit.design_api_compile COMMAND imkit_design_api_compile)
    if(IMKIT_BUILD_ACCESSIBILITY_WIN32)
        add_executable(imkit_accessibility_win32_test tests/accessibility_win32.cpp)
        target_link_libraries(imkit_accessibility_win32_test PRIVATE imkit::accessibility_win32 ole32)
        add_test(NAME imkit.accessibility_win32 COMMAND imkit_accessibility_win32_test)
    endif()
    if(IMKIT_BUILD_ACCESSIBILITY_MACOS)
        add_executable(imkit_accessibility_macos_test tests/accessibility_macos.mm)
        target_link_libraries(imkit_accessibility_macos_test PRIVATE imkit::accessibility_macos "-framework Cocoa")
        add_test(NAME imkit.accessibility_macos COMMAND imkit_accessibility_macos_test)
    endif()
    add_executable(imkit_editor_core_test tests/editor_core.cpp)
    target_link_libraries(imkit_editor_core_test PRIVATE imkit::editor_core)
    add_test(NAME imkit.editor_core COMMAND imkit_editor_core_test)
    add_executable(imkit_video_test tests/video.cpp examples/gallery/allocation_probe.cpp)
    target_link_libraries(imkit_video_test PRIVATE imkit::video)
    add_test(NAME imkit.video COMMAND imkit_video_test)
    add_executable(imkit_cg_test tests/cg.cpp)
    target_link_libraries(imkit_cg_test PRIVATE imkit::cg)
    add_test(NAME imkit.cg COMMAND imkit_cg_test)
    add_executable(imkit_editor_api_compile tests/editor_api_compile.cpp)
    target_link_libraries(imkit_editor_api_compile PRIVATE imkit::editor_suite imkit::preview_opengl3)
    add_test(NAME imkit.editor_api_compile COMMAND imkit_editor_api_compile)
    if(TARGET imkit_preview_metal)
        add_executable(imkit_preview_metal_api_compile tests/preview_metal_api_compile.mm)
        target_link_libraries(imkit_preview_metal_api_compile PRIVATE imkit::preview_metal "-framework Metal")
        add_test(NAME imkit.preview_metal_api_compile COMMAND imkit_preview_metal_api_compile)
    endif()
    add_executable(imkit_icons_test tests/icons.cpp)
    target_link_libraries(imkit_icons_test PRIVATE imkit::imkit)
    add_test(NAME imkit.icons COMMAND imkit_icons_test)
    set_tests_properties(imkit.icons PROPERTIES TIMEOUT 30)
    add_executable(imkit_api_compile tests/api_compile.cpp)
    target_link_libraries(imkit_api_compile PRIVATE imkit::imkit)
    add_test(NAME imkit.api_compile COMMAND imkit_api_compile)
    add_executable(imkit_window_frame_test tests/window_frame.cpp)
    target_link_libraries(imkit_window_frame_test PRIVATE imkit::imkit)
    add_test(NAME imkit.window_frame COMMAND imkit_window_frame_test)
    add_executable(imkit_window_frame_api_compile tests/window_frame_api_compile.cpp)
    target_link_libraries(imkit_window_frame_api_compile PRIVATE imkit::imkit)
    if(TARGET imkit_window_frame_win32)
        target_link_libraries(imkit_window_frame_api_compile PRIVATE imkit::window_frame_win32)
    endif()
    if(TARGET imkit_window_frame_macos)
        target_link_libraries(imkit_window_frame_api_compile PRIVATE imkit::window_frame_macos)
    endif()
    add_test(NAME imkit.window_frame_api_compile COMMAND imkit_window_frame_api_compile)

    add_executable(imkit_theme_test tests/theme.cpp)
    target_link_libraries(imkit_theme_test PRIVATE imkit::imkit)
    add_test(NAME imkit.theme COMMAND imkit_theme_test)
    add_executable(imkit_part_style_test tests/part_style.cpp)
    target_link_libraries(imkit_part_style_test PRIVATE imkit::imkit)
    add_test(NAME imkit.part_style COMMAND imkit_part_style_test)
    add_executable(imkit_form_components_test tests/form_components.cpp examples/gallery/allocation_probe.cpp)
    target_link_libraries(imkit_form_components_test PRIVATE imkit::imkit)
    add_test(NAME imkit.form_components COMMAND imkit_form_components_test)
    add_executable(imkit_transfer_curve_test tests/transfer_curve.cpp)
    target_link_libraries(imkit_transfer_curve_test PRIVATE imkit::imkit)
    add_test(NAME imkit.transfer_curve COMMAND imkit_transfer_curve_test)
    add_executable(imkit_decor_test tests/decor.cpp)
    target_link_libraries(imkit_decor_test PRIVATE imkit::imkit)
    add_test(NAME imkit.decor COMMAND imkit_decor_test)
    add_executable(imkit_motion_test tests/motion.cpp)
    target_link_libraries(imkit_motion_test PRIVATE imkit::imkit)
    add_test(NAME imkit.motion COMMAND imkit_motion_test)
    # imkit::motion alone must build and link without Dear ImGui.
    add_executable(imkit_motion_curve_api_compile tests/motion_curve_api_compile.cpp)
    target_link_libraries(imkit_motion_curve_api_compile PRIVATE imkit::motion)
    add_test(NAME imkit.motion_curve_api_compile COMMAND imkit_motion_curve_api_compile)

    add_executable(imkit_context_smoke tests/context_smoke.cpp)
    target_compile_features(imkit_context_smoke PRIVATE cxx_std_20)
    target_link_libraries(imkit_context_smoke PRIVATE imkit::imkit)

    add_test(NAME imkit.context_smoke COMMAND imkit_context_smoke)

    set(_imkit_all_test_executables
        imkit_toast_test imkit_toast_api_compile
        imkit_charts_test imkit_charts_api_compile
        imkit_ptz_test imkit_ptz_api_compile
        imkit_show_controls_test imkit_show_live_test imkit_show_rules_test
        imkit_show_schedule_test imkit_show_beat_test imkit_show_api_compile
        imkit_show_script_test imkit_show_surface_test imkit_show_image_test imkit_show_led_test
        imkit_workflow_test imkit_workflow_api_compile
        imkit_design_system_test imkit_design_api_compile
        imkit_editor_core_test imkit_video_test imkit_cg_test imkit_editor_api_compile
        imkit_icons_test imkit_api_compile
        imkit_window_frame_test imkit_window_frame_api_compile
        imkit_theme_test imkit_part_style_test imkit_form_components_test imkit_transfer_curve_test
        imkit_decor_test imkit_motion_test imkit_motion_curve_api_compile
        imkit_context_smoke
    )
    if(TARGET imkit_accessibility_win32_test)
        list(APPEND _imkit_all_test_executables imkit_accessibility_win32_test)
    endif()
    if(TARGET imkit_accessibility_macos_test)
        list(APPEND _imkit_all_test_executables imkit_accessibility_macos_test)
    endif()
    if(TARGET imkit_preview_metal_api_compile)
        list(APPEND _imkit_all_test_executables imkit_preview_metal_api_compile)
    endif()
    foreach(_t IN LISTS _imkit_all_test_executables)
        imkit_configure_target_build("${_t}" TRUE)
    endforeach()

    if(TARGET imkit_test_pch)
        set(_imkit_pch_unit_tests
            imkit_toast_test imkit_charts_test imkit_ptz_test
            imkit_show_controls_test imkit_show_live_test imkit_show_rules_test
            imkit_show_schedule_test imkit_show_beat_test imkit_show_script_test
            imkit_show_surface_test imkit_show_image_test imkit_show_led_test
            imkit_workflow_test imkit_design_system_test imkit_editor_core_test
            imkit_video_test imkit_cg_test imkit_icons_test imkit_window_frame_test
            imkit_theme_test imkit_part_style_test imkit_form_components_test imkit_transfer_curve_test
            imkit_decor_test imkit_motion_test imkit_context_smoke
        )
        foreach(_t IN LISTS _imkit_pch_unit_tests)
            target_precompile_headers("${_t}" REUSE_FROM imkit_test_pch)
        endforeach()
    endif()

    configure_file(
        tests/consumer/run_consumer.cmake.in
        "${CMAKE_CURRENT_BINARY_DIR}/run_consumer.cmake"
        @ONLY
    )
    add_test(
        NAME imkit.consumer_build
        COMMAND "${CMAKE_COMMAND}"
            "-DIMKIT_CONSUMER_CONFIG=$<CONFIG>"
            -P "${CMAKE_CURRENT_BINARY_DIR}/run_consumer.cmake"
    )
    if(WIN32 AND TARGET imkit_gallery)
        add_test(
            NAME imkit.gallery_learning
            COMMAND $<TARGET_FILE:imkit_gallery> --verify
                --output "${CMAKE_CURRENT_BINARY_DIR}/gallery-learning-smoke"
        )
        set_tests_properties(imkit.gallery_learning PROPERTIES SKIP_RETURN_CODE 77)
    endif()
endif()

include(cmake/imkitNodeEditor.cmake)

if(TARGET imkit_gallery)
    install(TARGETS imkit_gallery RUNTIME DESTINATION bin BUNDLE DESTINATION .)
endif()
if(TARGET imkit_node_editor_gallery)
    install(TARGETS imkit_node_editor_gallery RUNTIME DESTINATION bin BUNDLE DESTINATION .)
endif()
if(APPLE AND CMAKE_OSX_ARCHITECTURES MATCHES "arm64" AND CMAKE_OSX_ARCHITECTURES MATCHES "x86_64")
    set(IMKIT_PACKAGE_ARCH universal2)
elseif(CMAKE_GENERATOR_PLATFORM)
    string(TOLOWER "${CMAKE_GENERATOR_PLATFORM}" IMKIT_PACKAGE_ARCH)
else()
    string(TOLOWER "${CMAKE_SYSTEM_PROCESSOR}" IMKIT_PACKAGE_ARCH)
endif()
set(CPACK_GENERATOR ZIP)
set(CPACK_PACKAGE_NAME "imgui-modern-kit")
set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
set(CPACK_PACKAGE_FILE_NAME "imgui-modern-kit-${PROJECT_VERSION}-${CMAKE_SYSTEM_NAME}-${IMKIT_PACKAGE_ARCH}")
set(CPACK_RESOURCE_FILE_LICENSE "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE")
include(CPack)
