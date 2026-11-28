cmake_minimum_required(VERSION 3.16)
project(GPScene CXX C)
set(CMAKE_CXX_STANDARD 17)
find_package(OpenGL REQUIRED)
find_package(glfw3 QUIET)
add_executable(GPScene
  GPScene/src/main.cpp GPScene/src/Shader.cpp GPScene/src/Mesh.cpp GPScene/src/Texture.cpp
  GPScene/src/Scene.cpp GPScene/src/Rain.cpp external/glad/src/glad.c)
target_include_directories(GPScene PRIVATE external/glad/include external/glm external/stb external/glfw/include)
if (glfw3_FOUND)
  target_link_libraries(GPScene PRIVATE glfw OpenGL::GL ${CMAKE_DL_LIBS})
else()
  target_link_libraries(GPScene PRIVATE ${GLFW_LIB} OpenGL::GL ${CMAKE_DL_LIBS} pthread)
endif()
