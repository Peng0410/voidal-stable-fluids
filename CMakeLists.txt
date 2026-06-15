cmake_minimum_required(VERSION 3.16)
project(ImageFluidVFX LANGUAGES C CXX)

if(APPLE)
    enable_language(OBJCXX)
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

list(APPEND CMAKE_PREFIX_PATH /opt/homebrew)

find_package(glfw3 REQUIRED)
find_package(glm REQUIRED)

add_library(glad STATIC external/glad/src/gl.c)
target_include_directories(glad PUBLIC external/glad/include)

add_executable(image_fluid
    src/main.cpp
    src/Shader.cpp
    src/FluidSolver.cpp
    src/ParticleSystem.cpp
    src/Renderer.cpp
    src/ImageProcessor.cpp
    src/HUD.cpp
)

if(APPLE)
    target_sources(image_fluid PRIVATE
        src/FileDialog.mm
        src/ImageProcessor.mm
    )
endif()

target_include_directories(image_fluid PRIVATE
    src
    external/stb
)

target_link_libraries(image_fluid PRIVATE glad glfw glm::glm)

if(APPLE)
    target_link_libraries(image_fluid PRIVATE
        "-framework OpenGL"
        "-framework Cocoa"
        "-framework IOKit"
        "-framework CoreVideo"
        # Vision: neural subject extraction (VNGenerateForegroundInstanceMaskRequest)
        # for arbitrary backgrounds. CoreImage transitively required.
        "-framework Vision"
        "-framework CoreImage"
    )
    target_compile_definitions(image_fluid PRIVATE GL_SILENCE_DEPRECATION)
endif()

# Symlink shaders and assets next to the binary (instead of copying), so
# editing a shader takes effect on the next run without needing a rebuild.
add_custom_command(TARGET image_fluid POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E rm -rf $<TARGET_FILE_DIR:image_fluid>/shaders
    COMMAND ${CMAKE_COMMAND} -E create_symlink ${CMAKE_SOURCE_DIR}/shaders $<TARGET_FILE_DIR:image_fluid>/shaders
    COMMAND ${CMAKE_COMMAND} -E rm -rf $<TARGET_FILE_DIR:image_fluid>/assets
    COMMAND ${CMAKE_COMMAND} -E create_symlink ${CMAKE_SOURCE_DIR}/assets $<TARGET_FILE_DIR:image_fluid>/assets
)
