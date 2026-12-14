# Third-party dependencies, pinned to exact versions.
include(FetchContent)

set(FETCHCONTENT_QUIET OFF)

FetchContent_Declare(juce
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 9.0.7
    GIT_SHALLOW TRUE)

FetchContent_Declare(Catch2
    GIT_REPOSITORY https://github.com/catchorg/Catch2.git
    GIT_TAG v3.16.1
    GIT_SHALLOW TRUE)

# JSON parser for pickup profiles (official release archive, header-only)
FetchContent_Declare(json
    URL https://github.com/nlohmann/json/releases/download/v3.12.0/json.tar.xz
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE)

# Neural Amp Modeler runtime (MIT). Its submodules are fetched at the commits tag v0.6.2 pins.
FetchContent_Declare(nam
    GIT_REPOSITORY https://github.com/sdatkinson/NeuralAmpModelerCore.git
    GIT_TAG v0.6.2
    GIT_SHALLOW TRUE
    GIT_SUBMODULES ""
    SOURCE_SUBDIR do-not-build)

FetchContent_Declare(eigen
    URL https://gitlab.com/libeigen/eigen/-/archive/bc3b39870ecb690a623a3f49149a358b95c5781d/eigen-bc3b39870ecb690a623a3f49149a358b95c5781d.tar.gz
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    SOURCE_SUBDIR do-not-build)

FetchContent_Declare(audiodsptools
    GIT_REPOSITORY https://github.com/sdatkinson/AudioDSPTools.git
    GIT_TAG 0827c6c2fc0deced568536142ea86f189e0b98a1
    GIT_SUBMODULES ""
    SOURCE_SUBDIR do-not-build)

# Zero-latency partitioned convolution (MIT)
FetchContent_Declare(fftconvolver
    GIT_REPOSITORY https://github.com/HiFi-LoFi/FFTConvolver.git
    GIT_TAG f2cdeb04c42141d2caec19ca4f137398b2a76b85
    SOURCE_SUBDIR do-not-build)

if(NOT STRATA_LAB_ONLY)
    FetchContent_MakeAvailable(juce Catch2)
endif()
FetchContent_MakeAvailable(json nam eigen audiodsptools fftconvolver)

# NAM core as a static library. Its own CMakeLists builds command-line tools, so it is not used.
file(GLOB STRATA_NAM_SOURCES "${nam_SOURCE_DIR}/NAM/*.cpp" "${nam_SOURCE_DIR}/NAM/*/*.cpp")
add_library(strata_nam STATIC ${STRATA_NAM_SOURCES})
target_include_directories(strata_nam SYSTEM PUBLIC
    "${nam_SOURCE_DIR}"
    "${eigen_SOURCE_DIR}"
    "${json_SOURCE_DIR}/include"
    "${json_SOURCE_DIR}/include/nlohmann"
    "${audiodsptools_SOURCE_DIR}")
target_compile_definitions(strata_nam PUBLIC NAM_ENABLE_A2_FAST NAM_SAMPLE_FLOAT)
target_compile_features(strata_nam PUBLIC cxx_std_20)
if (MSVC)
    target_compile_definitions(strata_nam PUBLIC NOMINMAX WIN32_LEAN_AND_MEAN _USE_MATH_DEFINES)
    target_compile_options(strata_nam PRIVATE /bigobj /W0)
else()
    target_compile_options(strata_nam PRIVATE -w)
endif()

add_library(strata_fftconv STATIC
    "${fftconvolver_SOURCE_DIR}/AudioFFT.cpp"
    "${fftconvolver_SOURCE_DIR}/FFTConvolver.cpp"
    "${fftconvolver_SOURCE_DIR}/TwoStageFFTConvolver.cpp"
    "${fftconvolver_SOURCE_DIR}/Utilities.cpp")
target_include_directories(strata_fftconv SYSTEM PUBLIC "${fftconvolver_SOURCE_DIR}")
if (MSVC)
    target_compile_options(strata_fftconv PRIVATE /W0)
else()
    target_compile_options(strata_fftconv PRIVATE -w)
endif()

# The static libraries end up in the VST3 shared object; Linux needs position-independent code for that.
set_target_properties(strata_nam strata_fftconv PROPERTIES POSITION_INDEPENDENT_CODE ON)
