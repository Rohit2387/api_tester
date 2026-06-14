cmake_minimum_required(VERSION 3.16)
project(cpp-postman-gui LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ====================== Find Packages ======================
find_package(OpenGL REQUIRED)
find_package(glfw3 REQUIRED)
find_package(GLEW REQUIRED)
find_package(OpenSSL REQUIRED)

# ====================== Dear ImGui ======================
# User should clone https://github.com/ocornut/imgui.git into this folder or update path
set(IMGUI_DIR ${CMAKE_CURRENT_SOURCE_DIR}/imgui CACHE PATH "Path to Dear ImGui")

if(NOT EXISTS ${IMGUI_DIR}/imgui.h)
    message(FATAL_ERROR "Dear ImGui not found. Please run: git clone https://github.com/ocornut/imgui.git")
endif()

# ImGui sources
set(IMGUI_SOURCES
    ${IMGUI_DIR}/imgui.cpp
    ${IMGUI_DIR}/imgui_draw.cpp
    ${IMGUI_DIR}/imgui_widgets.cpp
    ${IMGUI_DIR}/imgui_tables.cpp
    ${IMGUI_DIR}/backends/imgui_impl_glfw.cpp
    ${IMGUI_DIR}/backends/imgui_impl_opengl3.cpp
)

# ====================== Main Executable ======================
add_executable(cpp-postman-gui
    src/main.cpp
    ${IMGUI_SOURCES}
)

target_include_directories(cpp-postman-gui PRIVATE
    ${IMGUI_DIR}
    ${IMGUI_DIR}/backends
)

target_link_libraries(cpp-postman-gui PRIVATE
    glfw
    GLEW::GLEW
    OpenGL::GL
    OpenSSL::SSL
    OpenSSL::Crypto
)

# Platform specific
if(APPLE)
    target_link_libraries(cpp-postman-gui PRIVATE "-framework Cocoa" "-framework IOKit" "-framework CoreVideo")
endif()

if(UNIX AND NOT APPLE)
    target_link_libraries(cpp-postman-gui PRIVATE pthread dl)
endif()

# Output name
set_target_properties(cpp-postman-gui PROPERTIES OUTPUT_NAME "cpp-postman-gui")