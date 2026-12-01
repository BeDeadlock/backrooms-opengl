cmake_minimum_required(VERSION 3.16)
project(backrooms_opengl LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if (MSVC)
    add_compile_options(/utf-8 /W3 /MP)
endif()

# ------------------------------------------------------------------ GLFW
set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)
add_subdirectory(third_party/glfw EXCLUDE_FROM_ALL)

# ------------------------------------------------------------------ GLAD
add_library(glad STATIC third_party/glad/src/glad.c)
target_include_directories(glad PUBLIC third_party/glad/include)

# ----------------------------------------------------------------- targets
add_executable(backrooms
    src/main.cpp
    src/Level.cpp
    src/Renderer.cpp
    src/Textures.cpp
    src/Font.cpp
)

target_include_directories(backrooms PRIVATE
    src
    third_party/glm
    third_party/glad/include
)

target_link_libraries(backrooms PRIVATE glad glfw)
if (WIN32)
    target_link_libraries(backrooms PRIVATE opengl32)
    target_compile_definitions(backrooms PRIVATE NOMINMAX _CRT_SECURE_NO_WARNINGS)
endif()
target_compile_definitions(backrooms PRIVATE BACKROOMS_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")

# shaders are loaded from disk at runtime, keep a copy next to the binary
add_custom_command(TARGET backrooms POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_CURRENT_SOURCE_DIR}/shaders
            $<TARGET_FILE_DIR:backrooms>/shaders
    COMMENT "Copying shaders next to the executable"
)
