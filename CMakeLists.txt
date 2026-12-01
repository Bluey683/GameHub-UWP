cmake_minimum_required(VERSION 3.20)

project(GameHubUWP
    VERSION 0.1.0
    DESCRIPTION "GameHub Xbox UWP research project"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Prevent Windows.h min/max macros from breaking std::min/std::max.
add_compile_definitions(NOMINMAX)

add_library(gamehub_pe STATIC src/pe/PeImage.cpp)
target_include_directories(gamehub_pe PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)

include(CheckIncludeFileCXX)
set(GAMEHUB_CPPWINRT_DEFAULT OFF)
if(CMAKE_SYSTEM_NAME STREQUAL "WindowsStore")
    set(GAMEHUB_CPPWINRT_DEFAULT ON)
endif()
option(GAMEHUB_ENABLE_CPPWINRT
    "Enable the C++/WinRT adapter when building a Windows Store/UWP target"
    ${GAMEHUB_CPPWINRT_DEFAULT})
add_library(gamehub_winrt STATIC src/platform/winrt/WinRtPlatform.cpp)
target_include_directories(gamehub_winrt PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)

add_executable(gamehub-winrt-tests tests/WinRtPlatformTests.cpp)
target_link_libraries(gamehub-winrt-tests PRIVATE gamehub_winrt)
add_test(NAME gamehub-winrt-tests COMMAND gamehub-winrt-tests)
if(WIN32 AND GAMEHUB_ENABLE_CPPWINRT)
    check_include_file_cxx("winrt/base.h" GAMEHUB_HAS_CPPWINRT_BASE)
    check_include_file_cxx("winrt/Windows.Foundation.h" GAMEHUB_HAS_CPPWINRT_FOUNDATION)
    check_include_file_cxx("winrt/Windows.UI.Core.h" GAMEHUB_HAS_CPPWINRT_CORE)
    check_include_file_cxx("winrt/Windows.System.Threading.h" GAMEHUB_HAS_CPPWINRT_THREADING)
    check_include_file_cxx("winrt/Windows.Storage.h" GAMEHUB_HAS_CPPWINRT_STORAGE)
    if(GAMEHUB_HAS_CPPWINRT_BASE AND GAMEHUB_HAS_CPPWINRT_FOUNDATION AND
       GAMEHUB_HAS_CPPWINRT_CORE AND GAMEHUB_HAS_CPPWINRT_THREADING AND
       GAMEHUB_HAS_CPPWINRT_STORAGE)
        target_compile_definitions(gamehub_winrt PRIVATE GAMEHUB_HAS_CPPWINRT=1)
    else()
        message(WARNING "C++/WinRT requested but required headers are missing; WinRT adapter will report BackendUnavailable.")
    endif()
endif()

add_library(gamehub_wine_host STATIC
    src/runtime/wine/WineHost.cpp
    src/runtime/wine/WineVirtualMemory.cpp
    src/runtime/wine/WineThreading.cpp
    src/runtime/wine/WineFileDescriptors.cpp
    src/runtime/wine/WineModuleLoader.cpp
    src/runtime/wine/WineSockets.cpp
    src/runtime/wine/WineExceptionBoundary.cpp
    src/runtime/wine/WineSignalRouter.cpp
    src/runtime/wine/WineGuestProcess.cpp
    src/runtime/wine/WinePeImageLoader.cpp
    src/runtime/wine/WineCpuContext.cpp
    src/runtime/wine/WineApiSetResolver.cpp
    src/runtime/wine/WineGuestModuleRegistry.cpp
    src/runtime/wine/WineGuestImportResolver.cpp
    src/runtime/wine/WineGuestForwarderResolver.cpp
    src/runtime/wine/WineGuestModuleLoadCoordinator.cpp
    src/runtime/wine/WineGuestBootstrap.cpp
)
target_include_directories(gamehub_wine_host PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
if(WIN32)
    target_link_libraries(gamehub_wine_host PUBLIC ws2_32)
endif()

add_library(gamehub_jit STATIC
    src/runtime/jit/JitEngine.cpp
    src/runtime/jit/X86Decoder.cpp
    src/runtime/jit/X64Emitter.cpp
)
target_include_directories(gamehub_jit PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)

add_library(gamehub_wine_jit_bridge STATIC src/runtime/wine/WineJitBridge.cpp)
target_include_directories(gamehub_wine_jit_bridge PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(gamehub_wine_jit_bridge PUBLIC gamehub_wine_host gamehub_jit)

if(MSVC)
    target_compile_options(gamehub_pe PRIVATE /W4 /permissive- /EHsc)
    target_compile_options(gamehub_winrt PRIVATE /W4 /permissive- /EHsc)
    target_compile_options(gamehub_wine_host PRIVATE /W4 /permissive- /EHsc)
    target_compile_options(gamehub_jit PRIVATE /W4 /permissive- /EHsc)
    target_compile_options(gamehub_wine_jit_bridge PRIVATE /W4 /permissive- /EHsc)
else()
    target_compile_options(gamehub_pe PRIVATE -Wall -Wextra -Wpedantic -Wconversion)
    target_compile_options(gamehub_winrt PRIVATE -Wall -Wextra -Wpedantic -Wconversion)
    target_compile_options(gamehub_wine_host PRIVATE -Wall -Wextra -Wpedantic -Wconversion)
    target_compile_options(gamehub_jit PRIVATE -Wall -Wextra -Wpedantic -Wconversion)
    target_compile_options(gamehub_wine_jit_bridge PRIVATE -Wall -Wextra -Wpedantic -Wconversion)
endif()

add_executable(pe-inspect tools/pe-inspect/main.cpp)
target_link_libraries(pe-inspect PRIVATE gamehub_pe)

# Native Wine runtime bootstrap executable. It inspects PE files and reports
# launch readiness; it does not claim to execute guest code until the
# Xbox/UWP CPU and Win32 API backends are implemented.
add_executable(gamehub-wine tools/wine-runner/main.cpp)
target_link_libraries(gamehub-wine PRIVATE gamehub_pe gamehub_wine_host)

enable_testing()

add_library(gamehub_experience STATIC src/app/GameHubExperience.cpp src/app/GameHubController.cpp src/app/GameHubAppModel.cpp)
target_include_directories(gamehub_experience PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(gamehub_experience PUBLIC gamehub_winrt)
if(MSVC)
    target_compile_options(gamehub_experience PRIVATE /W4 /permissive- /EHsc)
else()
    target_compile_options(gamehub_experience PRIVATE -Wall -Wextra -Wpedantic -Wconversion)
endif()
add_executable(gamehub-experience-tests tests/GameHubExperienceTests.cpp)
target_link_libraries(gamehub-experience-tests PRIVATE gamehub_experience)
add_test(NAME gamehub-experience-tests COMMAND gamehub-experience-tests)
add_executable(gamehub-controller-tests tests/GameHubControllerTests.cpp)
target_link_libraries(gamehub-controller-tests PRIVATE gamehub_experience)
add_test(NAME gamehub-controller-tests COMMAND gamehub-controller-tests)
add_executable(gamehub-app-model-tests tests/GameHubAppModelTests.cpp)
target_link_libraries(gamehub-app-model-tests PRIVATE gamehub_experience)
add_test(NAME gamehub-app-model-tests COMMAND gamehub-app-model-tests)

add_test(NAME gamehub-wine-runner-version COMMAND gamehub-wine --version)
add_executable(gamehub-wine-host-tests tests/WineHostTests.cpp)
target_link_libraries(gamehub-wine-host-tests PRIVATE gamehub_wine_host)
add_test(NAME gamehub-wine-host-tests COMMAND gamehub-wine-host-tests)
add_executable(gamehub-wine-vm-tests tests/WineVirtualMemoryTests.cpp)
target_link_libraries(gamehub-wine-vm-tests PRIVATE gamehub_wine_host)
add_test(NAME gamehub-wine-vm-tests COMMAND gamehub-wine-vm-tests)
add_executable(gamehub-wine-threading-tests tests/WineThreadingTests.cpp)
target_link_libraries(gamehub-wine-threading-tests PRIVATE gamehub_wine_host)
add_test(NAME gamehub-wine-threading-tests COMMAND gamehub-wine-threading-tests)
add_executable(gamehub-wine-file-tests tests/WineFileDescriptorsTests.cpp)
target_link_libraries(gamehub-wine-file-tests PRIVATE gamehub_wine_host)
add_test(NAME gamehub-wine-file-tests COMMAND gamehub-wine-file-tests)
add_executable(gamehub-wine-module-tests tests/WineModuleLoaderTests.cpp)
target_link_libraries(gamehub-wine-module-tests PRIVATE gamehub_wine_host)
add_test(NAME gamehub-wine-module-tests COMMAND gamehub-wine-module-tests)
add_executable(gamehub-wine-socket-tests tests/WineSocketsTests.cpp)
target_link_libraries(gamehub-wine-socket-tests PRIVATE gamehub_wine_host)
add_test(NAME gamehub-wine-socket-tests COMMAND gamehub-wine-socket-tests)
add_executable(gamehub-wine-exception-tests tests/WineExceptionBoundaryTests.cpp)
target_link_libraries(gamehub-wine-exception-tests PRIVATE gamehub_wine_host)
add_test(NAME gamehub-wine-exception-tests COMMAND gamehub-wine-exception-tests)
add_executable(gamehub-wine-signal-tests tests/WineSignalRouterTests.cpp)
target_link_libraries(gamehub-wine-signal-tests PRIVATE gamehub_wine_host)
add_test(NAME gamehub-wine-signal-tests COMMAND gamehub-wine-signal-tests)
add_executable(gamehub-wine-pe-loader-tests tests/WinePeImageLoaderTests.cpp)
target_link_libraries(gamehub-wine-pe-loader-tests PRIVATE gamehub_wine_host gamehub_pe)
add_test(NAME gamehub-wine-pe-loader-tests COMMAND gamehub-wine-pe-loader-tests)

add_executable(gamehub-wine-cpu-context-tests tests/WineCpuContextTests.cpp)
target_link_libraries(gamehub-wine-cpu-context-tests PRIVATE gamehub_wine_host)
add_test(NAME gamehub-wine-cpu-context-tests COMMAND gamehub-wine-cpu-context-tests)

add_executable(gamehub-wine-jit-bridge-tests tests/WineJitBridgeTests.cpp)
target_link_libraries(gamehub-wine-jit-bridge-tests PRIVATE gamehub_wine_jit_bridge)
add_test(NAME gamehub-wine-jit-bridge-tests COMMAND gamehub-wine-jit-bridge-tests)

add_executable(gamehub-wine-api-set-tests tests/WineApiSetResolverTests.cpp)
target_link_libraries(gamehub-wine-api-set-tests PRIVATE gamehub_wine_host)
add_test(NAME gamehub-wine-api-set-tests COMMAND gamehub-wine-api-set-tests)
add_executable(gamehub-wine-module-registry-tests tests/WineGuestModuleRegistryTests.cpp)
target_link_libraries(gamehub-wine-module-registry-tests PRIVATE gamehub_wine_host)
add_test(NAME gamehub-wine-module-registry-tests COMMAND gamehub-wine-module-registry-tests)

add_executable(gamehub-wine-import-resolver-tests tests/WineGuestImportResolverTests.cpp)
target_link_libraries(gamehub-wine-import-resolver-tests PRIVATE gamehub_wine_host)
add_test(NAME gamehub-wine-import-resolver-tests COMMAND gamehub-wine-import-resolver-tests)

add_executable(gamehub-wine-forwarder-tests tests/WineGuestForwarderResolverTests.cpp)
target_link_libraries(gamehub-wine-forwarder-tests PRIVATE gamehub_wine_host)
add_test(NAME gamehub-wine-forwarder-tests COMMAND gamehub-wine-forwarder-tests)

add_executable(gamehub-wine-module-coordinator-tests tests/WineGuestModuleLoadCoordinatorTests.cpp)
target_link_libraries(gamehub-wine-module-coordinator-tests PRIVATE gamehub_wine_host)
add_test(NAME gamehub-wine-module-coordinator-tests COMMAND gamehub-wine-module-coordinator-tests)

add_executable(gamehub-wine-bootstrap-tests tests/WineGuestBootstrapTests.cpp)
target_link_libraries(gamehub-wine-bootstrap-tests PRIVATE gamehub_wine_host gamehub_pe)
add_test(NAME gamehub-wine-bootstrap-tests COMMAND gamehub-wine-bootstrap-tests)

add_executable(gamehub-wine-process-tests tests/WineGuestProcessTests.cpp)
target_link_libraries(gamehub-wine-process-tests PRIVATE gamehub_wine_host gamehub_pe)
target_link_libraries(gamehub_wine_host PUBLIC gamehub_pe)
add_test(NAME gamehub-wine-process-tests COMMAND gamehub-wine-process-tests)

add_executable(gamehub-jit-tests tests/JitEngineTests.cpp)
target_link_libraries(gamehub-jit-tests PRIVATE gamehub_jit)
add_test(NAME gamehub-jit-tests COMMAND gamehub-jit-tests)

add_executable(gamehub-x86-decoder-tests tests/X86DecoderTests.cpp)
target_link_libraries(gamehub-x86-decoder-tests PRIVATE gamehub_jit)
add_test(NAME gamehub-x86-decoder-tests COMMAND gamehub-x86-decoder-tests)

add_executable(gamehub-x64-emitter-tests tests/X64EmitterTests.cpp)
target_link_libraries(gamehub-x64-emitter-tests PRIVATE gamehub_jit)
add_test(NAME gamehub-x64-emitter-tests COMMAND gamehub-x64-emitter-tests)
