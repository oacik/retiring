cmake_minimum_required(VERSION 3.16)
project(retiring C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)

# ---- GLFW -------------------------------------------------------------------
# Emscripten ships its own GLFW, so it is only fetched for desktop builds.
if(NOT EMSCRIPTEN)
    set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
    set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
    set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(
        glfw
        GIT_REPOSITORY https://github.com/glfw/glfw.git
        GIT_TAG 3.4
    )
    FetchContent_MakeAvailable(glfw)
endif()

# ---- Dear ImGui -------------------------------------------------------------
FetchContent_Declare(
    imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG v1.91.5
)
FetchContent_MakeAvailable(imgui)

# ---- ImPlot (plotting) ------------------------------------------------------
FetchContent_Declare(
    implot
    GIT_REPOSITORY https://github.com/epezent/implot.git
    GIT_TAG v0.16
)
FetchContent_MakeAvailable(implot)

# ---- ImGui + ImPlot sources -------------------------------------------------
add_library(imgui STATIC
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp
    ${implot_SOURCE_DIR}/implot.cpp
    ${implot_SOURCE_DIR}/implot_items.cpp
)
target_include_directories(imgui PUBLIC
    ${imgui_SOURCE_DIR}
    ${imgui_SOURCE_DIR}/backends
    ${implot_SOURCE_DIR}
)
if(EMSCRIPTEN)
    target_link_options(imgui PUBLIC -sUSE_GLFW=3)
else()
    find_package(OpenGL REQUIRED)
    target_link_libraries(imgui PUBLIC glfw OpenGL::GL)
endif()

# ---- App --------------------------------------------------------------------
add_executable(retiring src/main.cpp)
target_include_directories(retiring PRIVATE src)
target_link_libraries(retiring PRIVATE imgui)

# Web build outputs index.html/.js/.wasm, ready to serve as a static site.
if(EMSCRIPTEN)
    set(SHELL_FILE ${CMAKE_SOURCE_DIR}/web/shell.html)
    set_target_properties(retiring PROPERTIES
        OUTPUT_NAME index
        SUFFIX ".html"
        LINK_DEPENDS ${SHELL_FILE}
    )
    target_link_options(retiring PRIVATE
        -sALLOW_MEMORY_GROWTH=1
        "SHELL:--shell-file ${SHELL_FILE}"
    )
endif()
