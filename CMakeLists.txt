cmake_minimum_required(VERSION 3.21)   # PROJECT_IS_TOP_LEVEL
project(rpi-gpu-hub75-matrix VERSION 0.3.0 LANGUAGES C)

# CMake build mirroring the Makefile (libs + examples). The Makefile stays the
# reference for tests and install of the .pc files.
#
#   cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug     -> librpihub75_dbg.so, -O0
#   cmake -S . -B build -DCMAKE_BUILD_TYPE=Release   -> librpihub75.so, -O3 fast-math
#
# Hat / colour overrides are forwarded as compile definitions, e.g. -DHZELLER=1.
#
# As a subproject (git submodule + add_subdirectory), link the aliases:
#   target_link_libraries(app PRIVATE rpihub75::gpu)   # or rpihub75::rpihub75 (no GPU)
# Examples and install rules are then off, and only the linked libraries are built.

option(BUILD_EXAMPLES "Build example_runtime and the c_* starter programs" ${PROJECT_IS_TOP_LEVEL})
option(RPIHUB75_INSTALL "Generate install rules" ${PROJECT_IS_TOP_LEVEL})

if(PROJECT_IS_TOP_LEVEL AND NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

set(CMAKE_C_STANDARD 23)
set(CMAKE_C_EXTENSIONS ON)          # gnu2x / gnu23, like the Makefile
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Flags normally provided by CMAKE_C_FLAGS_<CONFIG> are replaced by the Makefile ones.
set(CMAKE_C_FLAGS_DEBUG "")
set(CMAKE_C_FLAGS_RELEASE "")

if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    set(VARIANT_SUFFIX "_dbg")
    set(OPT_FLAGS -O0 -g -fno-omit-frame-pointer)
    set(OPT_DEFS DEBUG)
else()
    set(VARIANT_SUFFIX "")
    set(OPT_FLAGS -O3 -g -pipe -fno-math-errno -ffast-math -funroll-loops -ftree-vectorize)
    set(OPT_DEFS NDEBUG=1)
endif()

set(WARN_FLAGS -Wall -Wextra -Wpedantic -Wconversion -Wdouble-promotion)

# CPU tuning (-mcpu=cortex-a76 on a Pi 5), same script as the Makefile.
set(CPU_FLAGS "")
execute_process(
        COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/detect_flags.sh
        OUTPUT_VARIABLE CPU_FLAGS_RAW
        OUTPUT_STRIP_TRAILING_WHITESPACE
        ERROR_QUIET)
if(CPU_FLAGS_RAW)
    separate_arguments(CPU_FLAGS UNIX_COMMAND "${CPU_FLAGS_RAW}")
endif()
message(STATUS "CPU flags: ${CPU_FLAGS}")

add_compile_options(${OPT_FLAGS} ${WARN_FLAGS} ${CPU_FLAGS} -pthread)
add_compile_definitions(${OPT_DEFS})

foreach(opt IN ITEMS HZELLER ADA_HAT RED_SCALE GREEN_SCALE BLUE_SCALE
        RED_GAMMA_SCALE GREEN_GAMMA_SCALE BLUE_GAMMA_SCALE GAMMA)
    if(DEFINED ${opt})
        add_compile_definitions(${opt}=${${opt}})
    endif()
endforeach()

# ---------------------------------------------------------------- dependencies
find_package(PkgConfig REQUIRED)
find_package(Threads REQUIRED)

pkg_check_modules(FFMPEG REQUIRED IMPORTED_TARGET libavcodec libavformat libswscale libavutil)
pkg_check_modules(GPU    REQUIRED IMPORTED_TARGET glesv2 gbm egl)

pkg_search_module(PNG  IMPORTED_TARGET libpng libpng16)
pkg_search_module(JPEG IMPORTED_TARGET libjpeg libjpeg-turbo)

set(IMAGE_LIBS "")
set(IMAGE_DEFS "")
if(PNG_FOUND)
    list(APPEND IMAGE_LIBS PkgConfig::PNG)
    list(APPEND IMAGE_DEFS HAVE_LIBPNG=1)
else()
    message(WARNING "libpng not found (apt install libpng-dev)")
endif()
if(JPEG_FOUND)
    list(APPEND IMAGE_LIBS PkgConfig::JPEG)
    list(APPEND IMAGE_DEFS HAVE_LIBJPEG=1)
else()
    message(WARNING "libjpeg not found (apt install libjpeg-dev)")
endif()

# --------------------------------------------------------------------- sources
set(SRC_COMMON
        src/util.c src/spsc.c src/lowlevel.c src/pixels.c src/rpihub75.c src/api.c
        src/scene.c src/transformers.c src/3d.c src/gradient.c src/text_sdf.c
        src/functions.c src/compositor.c src/runtime.c src/render_commands.c
        src/weighted_bcm.c src/weighted_rio.c src/gpio_lock.c src/row_address.c
        src/gpio_affinity.c src/gpio_rt.c src/pio_oe.c src/rio_scan.c src/legacy_scan.c)
set(SRC_GPU src/gpu.c src/video.c src/runtime_media.c)

# Validation code must not inherit finite-math assumptions (see Makefile).
# Source-level options come after the target ones, so this overrides -ffast-math.
set_source_files_properties(
        src/runtime.c src/render_commands.c src/runtime_media.c src/text_sdf.c src/weighted_bcm.c
        PROPERTIES COMPILE_OPTIONS -fno-fast-math)

# Each library compiles its own objects, as the Makefile links the same .o into both.
function(rpihub75_library name type)
    add_library(${name} ${type} ${ARGN})
    target_include_directories(${name} PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
    target_compile_definitions(${name} PUBLIC ${IMAGE_DEFS})
    target_link_libraries(${name} PUBLIC Threads::Threads m rt ${IMAGE_LIBS})
endfunction()

set(LIB_CPU rpihub75${VARIANT_SUFFIX})
set(LIB_GPU rpihub75_gpu${VARIANT_SUFFIX})

rpihub75_library(${LIB_CPU} SHARED ${SRC_COMMON})

rpihub75_library(${LIB_GPU} SHARED ${SRC_COMMON} ${SRC_GPU})
target_link_libraries(${LIB_GPU} PUBLIC PkgConfig::FFMPEG PkgConfig::GPU)

rpihub75_library(${LIB_CPU}_static STATIC ${SRC_COMMON})
set_target_properties(${LIB_CPU}_static PROPERTIES OUTPUT_NAME ${LIB_CPU})

# Stable names, independent of the _dbg suffix.
add_library(rpihub75::rpihub75 ALIAS ${LIB_CPU})
add_library(rpihub75::gpu ALIAS ${LIB_GPU})
add_library(rpihub75::static ALIAS ${LIB_CPU}_static)

# As a subproject, build only the libraries the parent links.
if(NOT PROJECT_IS_TOP_LEVEL)
    set_target_properties(${LIB_CPU} ${LIB_GPU} ${LIB_CPU}_static PROPERTIES EXCLUDE_FROM_ALL ON)
endif()

# -------------------------------------------------------------------- examples
if(BUILD_EXAMPLES)
    add_executable(example_runtime examples/runtime.c)
    target_include_directories(example_runtime PRIVATE examples)
    target_link_libraries(example_runtime PRIVATE ${LIB_GPU})

    foreach(ex c_pixel_buffer c_solid_color)
        add_executable(${ex} examples/${ex}.c)
        target_link_libraries(${ex} PRIVATE ${LIB_CPU})
    endforeach()

    foreach(ex c_shader c_video)
        add_executable(${ex} examples/${ex}.c)
        target_link_libraries(${ex} PRIVATE ${LIB_GPU})
    endforeach()

    # Programs open "assets/..." and "shaders/..." relative to the working
    # directory: link them into the build dir so it can be used as cwd.
    foreach(dir assets shaders)
        if(NOT EXISTS ${CMAKE_CURRENT_BINARY_DIR}/${dir})
            file(CREATE_LINK ${CMAKE_CURRENT_SOURCE_DIR}/${dir}
                    ${CMAKE_CURRENT_BINARY_DIR}/${dir} SYMBOLIC)
        endif()
    endforeach()
endif()

# --------------------------------------------------------------------- install
if(RPIHUB75_INSTALL)
    include(GNUInstallDirs)
    install(TARGETS ${LIB_CPU} ${LIB_GPU}
            LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
            ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR})
    install(FILES
            include/weighted_bcm.h include/hub75gpu.h include/hub75_runtime.h include/spsc.h
            include/pixels.h include/util.h include/rpihub75.h include/lists.h include/debug.h
            DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/rpihub75)
endif()
