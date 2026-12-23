# 与实验四的 CMakeLists 保持一致，只是项目名改成 demo，
# 并把 shaders 目录自动复制到可执行文件旁边（InitShader 按相对路径读着色器）
cmake_minimum_required(VERSION 3.16)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# vcpkg
if(DEFINED ENV{VCPKG_ROOT} AND NOT DEFINED CMAKE_TOOLCHAIN_FILE)
  set(CMAKE_TOOLCHAIN_FILE "$ENV{VCPKG_ROOT}/scripts/buildsystems/vcpkg.cmake"
      CACHE STRING "")
endif()
if(DEFINED ENV{VCPKG_DEFAULT_TRIPLET} AND NOT DEFINED VCPKG_TARGET_TRIPLET)
  set(VCPKG_TARGET_TRIPLET "$ENV{VCPKG_DEFAULT_TRIPLET}" CACHE STRING "")
endif()

project(demo)

aux_source_directory("./" PROJECT_SOURCES)
add_executable(demo ${PROJECT_SOURCES})
target_include_directories(demo PRIVATE include)

# 用 MinGW 编译时，把 gcc/g++ 运行时静态链进去。
# 否则生成的 exe 会依赖 libstdc++-6.dll / libgcc_s_seh-1.dll，
# 拷到别的机器（或者换到没有把这些 DLL 加进 PATH 的环境）就会双击无反应。
if(MINGW)
	target_link_options(demo PRIVATE -static)
endif()

if(APPLE)
	include_directories(/System/Library/Frameworks)
	find_library(OpenGL_LIBRARY OpenGL)
	find_library(GLUT_LIBRARY GLUT)
	set(LIBS ${OpenGL_LIBRARY} ${GLUT_LIBRARY})
	target_link_libraries(demo ${LIBS})
else()
	find_package(glad CONFIG REQUIRED)
	find_package(glfw3 CONFIG REQUIRED)
	find_package(glm CONFIG REQUIRED)
	target_link_libraries(demo PRIVATE glad::glad)
	target_link_libraries(demo PRIVATE glfw)
	target_link_libraries(demo PRIVATE glm::glm)
endif(APPLE)

# 编译完把 shaders 拷到 exe 旁边，这样在任何目录下双击都能找到着色器
add_custom_command(TARGET demo POST_BUILD
	COMMAND ${CMAKE_COMMAND} -E copy_directory
		"${CMAKE_CURRENT_SOURCE_DIR}/shaders"
		"$<TARGET_FILE_DIR:demo>/shaders")
