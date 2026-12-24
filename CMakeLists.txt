cmake_minimum_required(VERSION 3.10)

# Optimise by default, must be before project()
if(NOT CMAKE_BUILD_TYPE)
	set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type")
endif()

project(final_project)

find_package(OpenGL REQUIRED)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")

add_subdirectory(external)

include_directories(
	external/glfw-3.4/include/
	external/glm-0.9.7.1/
	external/glad-3.3/include/
	external/tinygltf-2.9.3/
	external/
	project/
)

add_executable(final_project
	project/main.cpp
	project/lighting.cpp
	project/skybox.cpp
	project/terrain.cpp
	project/ice.cpp
	project/boulder.cpp
	project/tower.cpp
	project/xwing.cpp
	project/raytracer.cpp
	project/softshadows.cpp
	project/drone.cpp
	project/postprocess.cpp
	project/menu.cpp
	project/bloom.cpp
	project/ssao.cpp
	project/render/shader.cpp
	project/render/texture.cpp
	project/render/model.cpp
	project/render/animation.cpp
)
target_link_libraries(final_project
	${OPENGL_LIBRARY}
	glfw
	glad
)
