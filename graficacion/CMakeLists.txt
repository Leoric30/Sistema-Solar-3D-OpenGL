cmake_minimum_required(VERSION 3.14)   # 3.14+ needed for FetchContent_MakeAvailable

project(exampleGL LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ---------------------------------------------------------------------------
# Dependencies
# ---------------------------------------------------------------------------

find_package(OpenGL REQUIRED)
find_package(GLEW   REQUIRED)
find_package(glfw3  REQUIRED)

# GLM is header-only. Try the system package first; if not found, fetch it.
find_package(glm QUIET)
if (NOT glm_FOUND)
    message(STATUS "System GLM not found — downloading via FetchContent")
    include(FetchContent)
    FetchContent_Declare(
        glm
        GIT_REPOSITORY https://github.com/g-truc/glm.git
        GIT_TAG        1.0.1   # stable release
        GIT_SHALLOW    TRUE
    )
    FetchContent_MakeAvailable(glm)
endif()

# ---------------------------------------------------------------------------
# Executable
# ---------------------------------------------------------------------------

add_executable(app
    src/main.cpp
)

target_link_libraries(app PRIVATE
    OpenGL::GL
    GLEW::GLEW
    glfw
    glm::glm          # header-only, but provides the include path target
)
