# GAMES106-HW3: Mesh Simplification using QEM (Quadric Error Metrics)
#
# This homework is INDEPENDENT of the Vulkan framework.
# It uses: libigl (visualization), assimp (model I/O), UHEMesh (half-edge structure)
#
# Build instructions (standalone):
#   mkdir build && cd build
#   cmake .. -G "Visual Studio 17 2022" -A x64
#   cmake --build . --config Release
#
# Build integrated with parent project: automatically handled via add_subdirectory()

cmake_minimum_required(VERSION 3.16)
project(GAMES106-HW3 LANGUAGES CXX)

# =========================== Options ===========================
option(HW3_USE_OPENMESH   "Use OpenMesh instead of UHEMesh for half-edge data" OFF)
option(HW3_USE_UHEMESH    "Use UHEMesh for half-edge data (default)"           ON )
option(HW3_OUTPUT_TO_MAIN_BIN "Redirect exe output to main project build/bin"  ON )

# =========================== C++ Standard ===========================
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# =========================== FetchContent deps ===========================
include(FetchContent)

# --- libigl (geometry processing + glfw/imgui viewer) ---
if(NOT TARGET igl::core)
    FetchContent_Declare(
        libigl
        GIT_REPOSITORY https://github.com/libigl/libigl.git
        GIT_TAG        v2.4.0
    )
    FetchContent_MakeAvailable(libigl)
    igl_include(glfw)
    igl_include(imgui)
endif()

# --- assimp (3D model importer/exporter) ---
if(NOT TARGET assimp::assimp)
    FetchContent_Declare(
        assimp
        GIT_REPOSITORY https://github.com/assimp/assimp.git
        GIT_TAG        v5.2.5
    )
    set(BUILD_SHARED_LIBS      OFF CACHE BOOL "" FORCE)
    set(ASSIMP_BUILD_TESTS     OFF CACHE BOOL "" FORCE)
    set(ASSIMP_INSTALL         OFF CACHE BOOL "" FORCE)
    set(ASSIMP_INSTALL_PDB     OFF CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(assimp)
endif()

# --- OpenMesh (optional alternative half-edge library) ---
if(HW3_USE_OPENMESH AND NOT TARGET OpenMeshCore)
    FetchContent_Declare(
        openmesh
        GIT_REPOSITORY https://gitlab.vci.rwth-aachen.de:9000/OpenMesh/OpenMesh.git
        GIT_TAG        OpenMesh-9.0
    )
    FetchContent_MakeAvailable(openmesh)
endif()

# =========================== Sources ===========================
file(GLOB HW3_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/*.h
)

add_executable(${PROJECT_NAME} ${HW3_SOURCES})

target_include_directories(${PROJECT_NAME} PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include   # QEM*, UHEMesh/
    ${CMAKE_CURRENT_SOURCE_DIR}/src       # application.h etc.
)

target_compile_definitions(${PROJECT_NAME} PUBLIC
    _USE_MATH_DEFINES
)

# =========================== Link libraries ===========================
target_link_libraries(${PROJECT_NAME} PUBLIC
    igl::glfw
    igl::imgui
    assimp::assimp
)

if(HW3_USE_UHEMESH)
    target_compile_definitions(${PROJECT_NAME} PUBLIC QEM_USE_UHEMESH)
endif()

if(HW3_USE_OPENMESH)
    target_link_libraries(${PROJECT_NAME} PUBLIC OpenMeshCore OpenMeshTools)
    target_compile_definitions(${PROJECT_NAME} PUBLIC QEM_USE_OPENMESH)
endif()

# =========================== Platform specifics ===========================
if(MSVC)
    target_compile_options(${PROJECT_NAME} PRIVATE /W3 /EHsc)
    # Fix: libigl+assimp can produce C4244 narrowing warnings en masse
    target_compile_definitions(${PROJECT_NAME} PRIVATE _CRT_SECURE_NO_WARNINGS)
elseif(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    target_compile_options(${PROJECT_NAME} PRIVATE -Wall -Wextra)
endif()

# =========================== IDE organization ===========================
set_target_properties(${PROJECT_NAME} PROPERTIES
    FOLDER          "Homework/HW3-MeshSimplification"
    VS_DEBUGGER_WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/debug-model"
)

# Redirect exe to main project's build/bin so it sits next to other homeworks
if(HW3_OUTPUT_TO_MAIN_BIN)
    # homework3 is at <root>/homework/homework3, main build/bin is <root>/build/bin
    get_filename_component(HW3_MAIN_BIN "${CMAKE_CURRENT_SOURCE_DIR}/../../build/bin" ABSOLUTE)
    set_target_properties(${PROJECT_NAME} PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${HW3_MAIN_BIN}"
    )
    message(STATUS "HW3 exe output -> ${HW3_MAIN_BIN}")
endif()

source_group("src"     FILES ${HW3_SOURCES})
source_group("include\\QEM" REGULAR_EXPRESSION "^${CMAKE_CURRENT_SOURCE_DIR}/include/QEM.*\\.h$")
source_group("include\\UHEMesh" FILES ${CMAKE_CURRENT_SOURCE_DIR}/include/UHEMesh/*.{h,inl})
