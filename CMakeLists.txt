cmake_minimum_required(VERSION 3.20)
project(imgui_viewport_edge_repro LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(IMGUI_SOURCE_DIR "" CACHE PATH
    "Path to the Dear ImGui source tree, e.g. /path/to/imgui")
if(NOT IMGUI_SOURCE_DIR)
    message(FATAL_ERROR
        "Set IMGUI_SOURCE_DIR to an unpacked Dear ImGui source tree. "
        "Example: -DIMGUI_SOURCE_DIR=/home/kyle/src/imgui-docking")
endif()

set(IMGUI_SOURCES
    "${IMGUI_SOURCE_DIR}/imgui.cpp"
    "${IMGUI_SOURCE_DIR}/imgui_draw.cpp"
    "${IMGUI_SOURCE_DIR}/imgui_tables.cpp"
    "${IMGUI_SOURCE_DIR}/imgui_widgets.cpp"
    "${IMGUI_SOURCE_DIR}/backends/imgui_impl_glfw.cpp"
    "${IMGUI_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp")

foreach(source IN LISTS IMGUI_SOURCES)
    if(NOT EXISTS "${source}")
        message(FATAL_ERROR "Missing Dear ImGui source file: ${source}")
    endif()
endforeach()

find_package(glfw3 CONFIG REQUIRED)
find_package(OpenGL REQUIRED)
find_package(Threads REQUIRED)

add_executable(imgui_viewport_edge_repro
    main.cpp
    ${IMGUI_SOURCES})
target_include_directories(imgui_viewport_edge_repro PRIVATE
    "${IMGUI_SOURCE_DIR}"
    "${IMGUI_SOURCE_DIR}/backends")
target_link_libraries(imgui_viewport_edge_repro PRIVATE
    glfw
    OpenGL::GL
    Threads::Threads
    ${CMAKE_DL_LIBS})
