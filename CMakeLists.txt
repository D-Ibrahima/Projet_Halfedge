cmake_minimum_required(VERSION 3.10)
project(halfedge CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

find_package(Eigen3 REQUIRED NO_MODULE)
find_package(OpenGL REQUIRED)
find_package(glfw3 REQUIRED)
find_package(assimp REQUIRED)

# Noyau Half-Edge : aucune dependance externe
add_library(he_core STATIC halfedge.cpp)
target_compile_options(he_core PRIVATE -Wall -Wextra)
target_include_directories(he_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

# Lecture de fichiers 3D (Assimp)
add_library(he_lecture STATIC lecture.cpp)
target_compile_options(he_lecture PRIVATE -Wall -Wextra)
target_link_libraries(he_lecture PUBLIC he_core assimp::assimp)

# Visualiseur OpenGL
add_executable(visualiseur visualiseur.cpp)
target_compile_options(visualiseur PRIVATE -Wall -Wextra)
target_link_libraries(visualiseur PRIVATE
  he_core he_lecture
  Eigen3::Eigen
  OpenGL::GL
  glfw)

# Tests (ctest) : cube du TD1, cas limites, flip, split, integrite, export, selection
enable_testing()
add_executable(tests tests.cpp)
target_compile_options(tests PRIVATE -Wall -Wextra)
target_link_libraries(tests PRIVATE he_core he_lecture Eigen3::Eigen)
add_test(NAME tests COMMAND tests)
