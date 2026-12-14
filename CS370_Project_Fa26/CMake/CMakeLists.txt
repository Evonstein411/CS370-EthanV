cmake_minimum_required(VERSION 3.17)

#-------------------------------------------------------------
# Include Assignment Information
#-------------------------------------------------------------

# Single assignment_info configuration file (assignments with no milestones)
file(GLOB ASSIGNMENT_INFO_FILE
        "${CMAKE_CURRENT_LIST_DIR}/assignment_info.cmake"
)

foreach(FILE ${ASSIGNMENT_INFO_FILE})
    #    message(STATUS "Including assignment file: ${FILE}")
    include(${FILE})
endforeach()

# Multiple assignment_info_ms# configuration files (assignments with multiple milestones)
file(GLOB ASSIGNMENT_INFO_MS_FILES
        "${CMAKE_CURRENT_LIST_DIR}/assignment_info_ms*.cmake"
)

list(SORT ASSIGNMENT_INFO_MS_FILES)

foreach(FILE ${ASSIGNMENT_INFO_MS_FILES})
    #    message(STATUS "Including milestone file: ${FILE}")
    include(${FILE})
endforeach()

# Resubmit configuration
file(GLOB ASSIGNMENT_INFO_RESUBMIT_FILE
    "${CMAKE_CURRENT_LIST_DIR}/assignment_info_resubmit.cmake"
)

foreach(FILE ${ASSIGNMENT_INFO_RESUBMIT_FILE})
    include(${FILE})
endforeach()

#-------------------------------------------------------------
# Project
#-------------------------------------------------------------
project(${PROJECT_NAME})

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY
        ${CMAKE_SOURCE_DIR}/${SRC_FOLDER}/bin)

#-------------------------------------------------------------
# OpenGL
#-------------------------------------------------------------
find_package(OpenGL REQUIRED)
include_directories(${OPENGL_INCLUDE_DIR})

#-------------------------------------------------------------
# Platform-specific libraries
#-------------------------------------------------------------
if(APPLE)
    find_library(cf_lib CoreFoundation)
    find_library(cg_lib CoreGraphics)
    find_library(cocoa_lib Cocoa)
    find_library(io_lib IOKit)

    if(CMAKE_SYSTEM_PROCESSOR STREQUAL "arm64")
        link_directories(${CMAKE_SOURCE_DIR}/lib/MacOSX_Silicon)
    else()
        link_directories(${CMAKE_SOURCE_DIR}/lib/MacOSX_x86_64)
    endif()

elseif(WIN32)
    file(COPY ${CMAKE_SOURCE_DIR}/lib/Win/glew32.dll DESTINATION ${CMAKE_RUNTIME_OUTPUT_DIRECTORY})
    file(COPY ${CMAKE_SOURCE_DIR}/lib/Win/glfw3.dll DESTINATION ${CMAKE_RUNTIME_OUTPUT_DIRECTORY})
    link_directories(${CMAKE_SOURCE_DIR}/lib/Win)
endif()

link_directories(${CMAKE_SOURCE_DIR}/common)

#-------------------------------------------------------------
# Source Files
#-------------------------------------------------------------
set(SOURCE_FILES
        ${CMAKE_CURRENT_SOURCE_DIR}/../main.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/../app/desertfox.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/../editor/editorcontroller.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/../editor/callbacks.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/../editor/editorui.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/../rendering/renderer.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/../rendering/camera.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/../rendering/stbimpl.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/../scene/scenemodel.cpp
        ../scene/scene.cpp
)

set(COMMON_FILES
        #commons
        ${CMAKE_SOURCE_DIR}/common/GLFWutils.cpp
        ${CMAKE_SOURCE_DIR}/common/shaderutils.cpp
        ${CMAKE_SOURCE_DIR}/common/textureutils.cpp
        ${CMAKE_SOURCE_DIR}/common/objloader.cpp
        ${CMAKE_SOURCE_DIR}/common/tangentspace.cpp


        # editor
        ${CMAKE_CURRENT_SOURCE_DIR}/../editor/editorui.h
        ${CMAKE_CURRENT_SOURCE_DIR}/../editor/callbacks.h
        ../editor/editorcontroller.h


        # kitUI
        ${CMAKE_CURRENT_SOURCE_DIR}/../kitUI/widgets.h
        ${CMAKE_CURRENT_SOURCE_DIR}/../kitUI/hud.h
        ${CMAKE_CURRENT_SOURCE_DIR}/../kitUI/widget.h
        ${CMAKE_CURRENT_SOURCE_DIR}/../kitUI/panel.h
        ${CMAKE_CURRENT_SOURCE_DIR}/../kitUI/button.h
        ${CMAKE_CURRENT_SOURCE_DIR}/../kitUI/textfield.h
        ${CMAKE_CURRENT_SOURCE_DIR}/../kitUI/label.h
        ${CMAKE_CURRENT_SOURCE_DIR}/../kitUI/section.h
        ${CMAKE_CURRENT_SOURCE_DIR}/../kitUI/dropdown.h
        ${CMAKE_CURRENT_SOURCE_DIR}/../kitUI/scrollpanel.h
        ${CMAKE_CURRENT_SOURCE_DIR}/../kitUI/filebrowser.h
        ${CMAKE_CURRENT_SOURCE_DIR}/../kitUI/canvas.h

        # scene
        ${CMAKE_CURRENT_SOURCE_DIR}/../scene/scene.h
        ../nodes/scenenode.h
        ../nodes/meshcomponent.h
        ../nodes/lightcomponent.h
        ../scene/scenemodel.h

        # rendering
        ../rendering/renderer.h
        ../rendering/camera.h
        ${CMAKE_CURRENT_SOURCE_DIR}/../rendering/geometry.h
        ${CMAKE_CURRENT_SOURCE_DIR}/../rendering/lightlimits.h
        ../rendering/lightpacking.h
        ../rendering/lightpacking.cpp
        ../editor/gizmomath.h
        ../editor/gizmomath.cpp
        ../rendering/gizmoshapes.h
        ../rendering/gizmoshapes.cpp
        ../rendering/cameramath.h
        ../rendering/cameramath.cpp
        ../rendering/viewsetup.h
        ../nodes/cameracomponent.h
        ../nodes/cameracomponent.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/../rendering/materials.h
        ${CMAKE_CURRENT_SOURCE_DIR}/../rendering/textures.h
        ${CMAKE_CURRENT_SOURCE_DIR}/../rendering/drawobjects.h
        ${CMAKE_CURRENT_SOURCE_DIR}/../rendering/shaders.h

        #app
        ../app/desertfox.h
        ../nodes/scenenode.cpp
        ../nodes/component.h
        ../nodes/meshcomponent.cpp
        ../kitUI/widget.cpp
        ../kitUI/hud.cpp
        ../kitUI/button.cpp
        ../kitUI/rendercontext.cpp
        ../kitUI/rendercontext.h
        ../kitUI/canvas.cpp
        ../kitUI/dropdown.cpp
        ../kitUI/popuplist.cpp
        ../kitUI/menudropdown.cpp
        ../kitUI/toolstrip.cpp
        ../kitUI/checkbox.cpp
        ../kitUI/dockpanel.cpp
        ../kitUI/scrollbar.cpp
        ../kitUI/contextmenu.cpp
        ../kitUI/dialog.cpp
        ../kitUI/colorpicker.cpp
        ../kitUI/filebrowser.cpp
        ../kitUI/label.cpp
        ../kitUI/panel.cpp
        ../kitUI/scrollpanel.cpp
        ../kitUI/section.cpp
        ../kitUI/textfield.cpp
        ../kitUI/layout.h
        ../kitUI/gridlayout.cpp
        ../kitUI/gridlayout.h
        ../editor/property.h
        ../rendering/gizmo.h
        ../kitUI/theme.h
        ../nodes/lightcomponent.cpp
        ../nodes/transformmath.cpp
        ../nodes/transformmath.h
        ../content/assetpaths.h
        ../content/assettype.h
        ../content/assettype.cpp
        ../content/assetdatabase.h
        ../content/assetdatabase.cpp
        ../content/materialasset.h
        ../content/materialasset.cpp
        ../content/materiallibrary.h
        ../content/materiallibrary.cpp
        ../content/assetops.cpp
        ../rendering/materialshaders.h
        ../rendering/materialshaders.cpp
        ../rendering/materialrenderer.h
        ../rendering/materialrenderer.cpp
        ../kitUI/spacer.cpp
        ../kitUI/spacer.h
        ../kitUI/tile.cpp
        ../kitUI/tile.h
        ../editor/contentdrawer.cpp
        ../editor/contentdrawer.h
        ../editor/materialeditor.cpp
        ../editor/materialeditor.h
        ../editor/editorexposed.h


)

#-------------------------------------------------------------
# Configure Target Function
#-------------------------------------------------------------
function(configure_target TARGET)

    target_compile_features(${TARGET} PRIVATE cxx_std_17)
    target_compile_definitions(${TARGET} PRIVATE TARGET_NAME="${TARGET}")

    target_include_directories(${TARGET} PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/..
            ${CMAKE_CURRENT_SOURCE_DIR}/../kitUI
    )

    if(APPLE)
        target_link_libraries(${TARGET}
            ${cf_lib}
            ${cg_lib}
            ${cocoa_lib}
            ${io_lib}
            ${OPENGL_gl_LIBRARY}
            glfw3
            glew
        )
    elseif(WIN32)
        target_link_libraries(${TARGET}
            ${OPENGL_gl_LIBRARY}
            glfw3
            glew32
        )
    else()
        target_link_libraries(${TARGET}
            OpenGL::GL
            glfw
            GLEW
        )
    endif()

endfunction()

#-------------------------------------------------------------
# Determine Executable Targets
#-------------------------------------------------------------

list(LENGTH ASSIGNMENT_INFO_FILE SINGLE_COUNT)
list(LENGTH ASSIGNMENT_INFO_MS_FILES MS_COUNT)
list(LENGTH ASSIGNMENT_INFO_RESUBMIT_FILE RESUBMIT_COUNT)

# Validate configuration
if((SINGLE_COUNT GREATER 0) AND (MS_COUNT GREATER 0))
    message(FATAL_ERROR
        "Cannot mix assignment_info.cmake "
        "with assignment_info_ms*.cmake."
        "A project can use only one of these configuration styles."
    )
endif()

if((SINGLE_COUNT EQUAL 0) AND (MS_COUNT EQUAL 0))
    message(FATAL_ERROR
        "No assignment information files were found."
    )
endif()

if(RESUBMIT_COUNT GREATER 1)
    message(FATAL_ERROR
        "Only one assignment_info_resubmit.cmake is permitted."
    )
endif()

# Build the list of executable targets
set(TARGET_LIST)

# Standard executables (single and multi-milestone)
if(SINGLE_COUNT EQUAL 1)
    list(APPEND TARGET_LIST ${PROJECT_NAME})
else()
    foreach(FILE ${ASSIGNMENT_INFO_MS_FILES})
        get_filename_component(FILE_NAME ${FILE} NAME)
        string(REGEX MATCH "ms([0-9]+)" MATCH "${FILE_NAME}")
        if(NOT MATCH)
            message(FATAL_ERROR
                    "Unable to determine milestone from ${FILE_NAME}"
            )
        endif()

        string(TOUPPER "${MATCH}" TARGET_SUFFIX)
        list(APPEND TARGET_LIST
                ${PROJECT_NAME}_${TARGET_SUFFIX}
        )
    endforeach()
endif()

# resubmit executables (useful for exams)
if(RESUBMIT_COUNT EQUAL 1)
    list(APPEND TARGET_LIST ${PROJECT_NAME}_RESUBMIT)
endif()

message(STATUS "")
message(STATUS "Executable Targets:")

foreach(TARGET ${TARGET_LIST})
    message(STATUS "    ${TARGET}")
endforeach()

#-------------------------------------------------------------
# Create Executables
#-------------------------------------------------------------

foreach(TARGET ${TARGET_LIST})
    add_executable(${TARGET}
            ${SOURCE_FILES}
            ${COMMON_FILES}
    )
    configure_target(${TARGET})
endforeach()

#-------------------------------------------------------------
# Headless scene graph tests (off by default)
#   cmake -DDESERTFOX_BUILD_TESTS=ON ...  then build DesertFoxSceneTests
#-------------------------------------------------------------
option(DESERTFOX_BUILD_TESTS "Build the headless scene graph tests" OFF)
if(DESERTFOX_BUILD_TESTS)
    add_executable(DesertFoxSceneTests
            ${CMAKE_CURRENT_SOURCE_DIR}/../tests/scenetests.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/../scene/scene.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/../nodes/scenenode.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/../nodes/transformmath.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/../nodes/meshcomponent.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/../content/materialasset.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/../content/materiallibrary.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/../nodes/lightcomponent.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/../rendering/lightpacking.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/../rendering/cameramath.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/../editor/gizmomath.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/../nodes/cameracomponent.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/../rendering/stbimpl.cpp
            ${CMAKE_SOURCE_DIR}/common/textureutils.cpp
            ${CMAKE_SOURCE_DIR}/common/objloader.cpp
            ${CMAKE_SOURCE_DIR}/common/shaderutils.cpp
            ${CMAKE_SOURCE_DIR}/common/GLFWutils.cpp
            ${CMAKE_SOURCE_DIR}/common/tangentspace.cpp
    )
    configure_target(DesertFoxSceneTests)

    # asset layer tests: file system only, no GL
    add_executable(DesertFoxAssetTests
            ${CMAKE_CURRENT_SOURCE_DIR}/../tests/assettests.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/../content/assettype.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/../content/assetdatabase.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/../content/materialasset.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/../content/materiallibrary.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/../content/assetops.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/../rendering/materialshaders.cpp
    )
    target_compile_features(DesertFoxAssetTests PRIVATE cxx_std_17)
    target_compile_definitions(DesertFoxAssetTests PRIVATE SHADER_TEST_BIN_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../bin")
    target_include_directories(DesertFoxAssetTests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/..)

    # kitUI tests: widget tree and hit-testing only, no window or GL context
    add_executable(DesertFoxKitUITests
            ${CMAKE_CURRENT_SOURCE_DIR}/../tests/kituitests.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/../kitUI/hud.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/../kitUI/widget.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/../kitUI/panel.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/../kitUI/button.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/../kitUI/label.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/../kitUI/dropdown.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/../kitUI/popuplist.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/../kitUI/menudropdown.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/../kitUI/toolstrip.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/../kitUI/checkbox.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/../kitUI/dockpanel.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/../kitUI/scrollbar.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/../kitUI/contextmenu.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/../kitUI/dialog.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/../kitUI/colorpicker.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/../kitUI/scrollpanel.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/../kitUI/section.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/../kitUI/canvas.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/../kitUI/gridlayout.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/../kitUI/tile.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/../kitUI/spacer.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/../kitUI/filebrowser.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/../editor/contentdrawer.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/../scene/scenemodel.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/../rendering/camera.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/../content/assetdatabase.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/../content/assettype.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/../content/materialasset.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/../content/materiallibrary.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/../scene/scene.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/../nodes/scenenode.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/../nodes/transformmath.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/../nodes/meshcomponent.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/../nodes/lightcomponent.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/../nodes/cameracomponent.cpp
            ${CMAKE_SOURCE_DIR}/common/objloader.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/../kitUI/textfield.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/../kitUI/rendercontext.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/../rendering/stbimpl.cpp
            ${CMAKE_SOURCE_DIR}/common/textureutils.cpp
            ${CMAKE_SOURCE_DIR}/common/shaderutils.cpp
            ${CMAKE_SOURCE_DIR}/common/GLFWutils.cpp
    )
    configure_target(DesertFoxKitUITests)

endif()
