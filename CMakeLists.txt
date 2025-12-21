cmake_minimum_required(VERSION 3.16)
project(rpi-gpu-hub75-matrix C)

# Build options similar to Makefile variants
set(BUILD release CACHE STRING "Build type: release or debug")
set_property(CACHE BUILD PROPERTY STRINGS release debug)

option(BUILD_EXAMPLE "Build example executable" ON)

# Allow selecting hat pinout like in Makefile via -DHZELLER=1 or -DADA_HAT=1, etc.
# Example: cmake -S . -B build -DHZELLER=1
# You can also pass any other custom defs the same way.
# If set, they’ll be added as compile definitions below.

# Language and PIC
set(CMAKE_C_STANDARD 23)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# Include dir
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/include)

# Detect CPU flags (optional)
find_program(SH_BINARY sh)
set(DETECTED_CPU_FLAGS "")
if(SH_BINARY AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/detect_flags.sh")
    execute_process(
            COMMAND ${SH_BINARY} ${CMAKE_CURRENT_SOURCE_DIR}/detect_flags.sh
            OUTPUT_VARIABLE DETECTED_CPU_FLAGS
            OUTPUT_STRIP_TRAILING_WHITESPACE
            ERROR_QUIET
    )
endif()

# Compiler flags to mirror Makefile groups
set(STD_FLAGS "-std=gnu2x")
set(WARN_FLAGS "-Wall;-Wextra;-Wpedantic;-Wconversion;-Wdouble-promotion")
if(BUILD STREQUAL "debug")
    set(OPT_FLAGS "-O0;-g;-fno-omit-frame-pointer")
    add_compile_definitions(DEBUG)
else()
    set(OPT_FLAGS "-O3;-g;-pipe;-fno-math-errno;-ffast-math;-funroll-loops;-ftree-vectorize")
    add_compile_definitions(NDEBUG=1)
endif()

# Common feature flags
set(FEATURE_FLAGS "-fPIC;-pthread")

# Apply flags
add_compile_options(${STD_FLAGS} ${WARN_FLAGS} ${OPT_FLAGS} ${FEATURE_FLAGS})
if(DETECTED_CPU_FLAGS)
    separate_arguments(DETECTED_CPU_FLAGS_LIST NATIVE_COMMAND ${DETECTED_CPU_FLAGS})
    add_compile_options(${DETECTED_CPU_FLAGS_LIST})
endif()

# Dependencies via pkg-config
find_package(PkgConfig REQUIRED)
pkg_check_modules(AVCODEC REQUIRED IMPORTED_TARGET libavcodec)
pkg_check_modules(AVFORMAT REQUIRED IMPORTED_TARGET libavformat)
pkg_check_modules(SWSCALE REQUIRED IMPORTED_TARGET libswscale)
pkg_check_modules(AVUTIL  REQUIRED IMPORTED_TARGET libavutil)
pkg_check_modules(GLESV2  REQUIRED IMPORTED_TARGET glesv2)
pkg_check_modules(GBM     REQUIRED IMPORTED_TARGET gbm)
pkg_check_modules(EGL     REQUIRED IMPORTED_TARGET egl)

# Libpng support: Try standard find first, then pkg-config (libpng or libpng16)
find_package(PNG)

if(NOT PNG_FOUND)
    pkg_check_modules(PNG_PKG libpng)
    if(NOT PNG_PKG_FOUND)
        pkg_check_modules(PNG_PKG libpng16)
endif()

    if(PNG_PKG_FOUND)
        set(PNG_FOUND TRUE)
        set(PNG_INCLUDE_DIRS ${PNG_PKG_INCLUDE_DIRS})
        set(PNG_LIBRARIES ${PNG_PKG_LIBRARIES})
    endif()
endif()

if(PNG_FOUND)
    add_compile_definitions(HAVE_LIBPNG=1)
    # Important: Include directories globally so all targets find png.h
    include_directories(${PNG_INCLUDE_DIRS})
    message(STATUS "Found PNG: ${PNG_INCLUDE_DIRS}")
else()
    message(WARNING "PNG not found. If the build fails with 'png.h not found', install libpng-dev")
endif()

# Sources (mirrors Makefile lists)
set(SRC_COMMON
        src/util.c
        src/spsc.c
        src/lowlevel.c
        src/pixels.c
        src/rpihub75.c
        src/api.c
        src/scene.c
        src/transformers.c
        src/3d.c
        src/gradient.c
        src/text_sdf.c
        src/compositor.c
        src/functions.c
)

set(SRC_GPU
        src/gpu.c
        src/video.c
)

# Target names and variant suffix (debug adds _dbg)
set(LIB_BASENAME rpihub75)
if(BUILD STREQUAL "debug")
    set(VARIANT_SUFFIX "_dbg")
else()
    set(VARIANT_SUFFIX "")
endif()

# CPU-only shared lib
add_library(${LIB_BASENAME}${VARIANT_SUFFIX} SHARED ${SRC_COMMON})
target_link_libraries(${LIB_BASENAME}${VARIANT_SUFFIX}
        PRIVATE m pthread rt
)
if(PNG_FOUND)
    target_link_libraries(${LIB_BASENAME}${VARIANT_SUFFIX} PRIVATE ${PNG_LIBRARIES})
endif()

set_target_properties(${LIB_BASENAME}${VARIANT_SUFFIX}
        PROPERTIES OUTPUT_NAME "${LIB_BASENAME}${VARIANT_SUFFIX}"
)
# Make headers under include/ visible to dependents and the IDE
target_include_directories(${LIB_BASENAME}${VARIANT_SUFFIX}
        PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include
)

# GPU+FFmpeg shared lib
add_library(${LIB_BASENAME}_gpu${VARIANT_SUFFIX} SHARED ${SRC_COMMON} ${SRC_GPU})
target_link_libraries(${LIB_BASENAME}_gpu${VARIANT_SUFFIX}
        PRIVATE
        m pthread rt
        PkgConfig::AVFORMAT
        PkgConfig::AVCODEC
        PkgConfig::SWSCALE
        PkgConfig::AVUTIL
        PkgConfig::GLESV2
        PkgConfig::GBM
        PkgConfig::EGL
)
if(PNG_FOUND)
    target_link_libraries(${LIB_BASENAME}_gpu${VARIANT_SUFFIX} PRIVATE ${PNG_LIBRARIES})
endif()

set_target_properties(${LIB_BASENAME}_gpu${VARIANT_SUFFIX}
        PROPERTIES OUTPUT_NAME "${LIB_BASENAME}_gpu${VARIANT_SUFFIX}"
)
# Make headers under include/ visible to dependents and the IDE
target_include_directories(${LIB_BASENAME}_gpu${VARIANT_SUFFIX}
        PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include
)

# Optional static lib (CPU subset)
add_library(${LIB_BASENAME}${VARIANT_SUFFIX}_static STATIC ${SRC_COMMON})
set_target_properties(${LIB_BASENAME}${VARIANT_SUFFIX}_static
        PROPERTIES OUTPUT_NAME "${LIB_BASENAME}${VARIANT_SUFFIX}"
)

# Pass through user-provided preprocessor defs like -DHZELLER=1 or -DADA_HAT=1
# Any cache variable defined on the command line will be visible; list the common ones here:
foreach(opt IN ITEMS HZELLER ADA_HAT RED_SCALE GREEN_SCALE BLUE_SCALE RED_GAMMA_SCALE GREEN_GAMMA_SCALE BLUE_GAMMA_SCALE GAMMA)
    if(DEFINED ${opt})
        target_compile_definitions(${LIB_BASENAME}${VARIANT_SUFFIX}      PRIVATE ${opt}=${${opt}})
        target_compile_definitions(${LIB_BASENAME}_gpu${VARIANT_SUFFIX}  PRIVATE ${opt}=${${opt}})
        target_compile_definitions(${LIB_BASENAME}${VARIANT_SUFFIX}_static PRIVATE ${opt}=${${opt}})
    endif()
endforeach()

# Install headers and libs (reflects Makefile install set)
include(GNUInstallDirs)
set(RPIHUB75_INCLUDE_SUBDIR ${CMAKE_INSTALL_INCLUDEDIR}/rpihub75)

install(TARGETS
        ${LIB_BASENAME}${VARIANT_SUFFIX}
        ${LIB_BASENAME}_gpu${VARIANT_SUFFIX}
        LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
        ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
)

# Header set currently installed by Makefile
install(FILES
        include/hub75gpu.h
        include/spsc.h
        include/pixels.h
        include/util.h
        DESTINATION ${RPIHUB75_INCLUDE_SUBDIR}
)

# Example (rpath to run from build tree similar to Makefile)
if(BUILD_EXAMPLE)
    add_executable(example example.c)
    target_link_libraries(example
            PRIVATE
            ${LIB_BASENAME}_gpu${VARIANT_SUFFIX}
            m pthread rt
    )
    # Add rpath to find adjacent shared libs when running from build dir
    set_target_properties(example PROPERTIES INSTALL_RPATH "\$ORIGIN")

    # --- Auto-copy assets and shaders to build directory ---
    add_custom_command(TARGET example POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_CURRENT_SOURCE_DIR}/assets
            $<TARGET_FILE_DIR:example>/assets
            COMMENT "Copying assets/ to binary directory..."
    )

    add_executable(example2 example2.c)
    target_link_libraries(example2
            PRIVATE
            ${LIB_BASENAME}_gpu${VARIANT_SUFFIX}
            m pthread rt
    )
    # Add rpath to find adjacent shared libs when running from build dir
    set_target_properties(example2 PROPERTIES INSTALL_RPATH "\$ORIGIN")

    add_executable(minimal minimal.c)
    target_link_libraries(minimal
            PRIVATE
            ${LIB_BASENAME}_gpu${VARIANT_SUFFIX}
            m pthread rt
    )
    # Add rpath to find adjacent shared libs when running from build dir
    set_target_properties(minimal PROPERTIES INSTALL_RPATH "\$ORIGIN")
endif()

# Helpful build type mapping to CMake's CMAKE_BUILD_TYPE if users prefer it
if(NOT CMAKE_BUILD_TYPE)
    if(BUILD STREQUAL "debug")
        set(CMAKE_BUILD_TYPE Debug CACHE STRING "" FORCE)
    else()
        set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
    endif()
endif()