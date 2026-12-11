# PortAudio (required)
if(WIN32)
    # getenv() and _open() in the persistence provider, which the CRT deprecates for its _s variants
    target_compile_definitions(wled_client PRIVATE _CRT_SECURE_NO_WARNINGS)
    # Windows has no pkg-config or system PortAudio, so build it from source as a static library.
    include(FetchContent)
    FetchContent_Declare(
        portaudio
        GIT_REPOSITORY https://github.com/PortAudio/portaudio.git
        GIT_TAG        v19.7.0
        GIT_SHALLOW    TRUE
    )
    set(PA_BUILD_SHARED OFF CACHE BOOL "" FORCE)
    # v19.7.0 declares cmake_minimum_required(VERSION 3.1), which CMake 4 rejects
    set(CMAKE_POLICY_VERSION_MINIMUM 3.5)
    FetchContent_MakeAvailable(portaudio)
    unset(CMAKE_POLICY_VERSION_MINIMUM)
    set(PORTAUDIO_FOUND TRUE)
    set(PORTAUDIO_LINK_LIBRARIES portaudio_static)
else()
    find_package(PkgConfig QUIET)
    if(PkgConfig_FOUND)
        pkg_check_modules(PORTAUDIO portaudio-2.0)
    endif()
endif()

if(PORTAUDIO_FOUND AND SENDSPIN_ENABLE_PLAYER AND SENDSPIN_ENABLE_CONTROLLER AND SENDSPIN_ENABLE_METADATA)
    message(STATUS "PortAudio found and required features enabled -- wled_client will be built")
    add_executable(wled_client main.cpp show_player.cpp ${CMAKE_CURRENT_SOURCE_DIR}/../common/file_persistence_provider.cpp)
    target_link_libraries(wled_client PRIVATE sendspin)
    target_compile_features(wled_client PRIVATE cxx_std_20)
    target_include_directories(wled_client PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../common)

    # mDNS service advertisement via dns_sd.h (optional)
    # macOS: built-in (no extra link flags needed; dns_sd is in libSystem)
    # Linux: requires libavahi-compat-libdnssd-dev (provides dns_sd.h + libdns_sd)
    if(APPLE)
        target_compile_definitions(wled_client PRIVATE SENDSPIN_HAS_MDNS=1)
        message(STATUS "mDNS advertisement enabled (Bonjour built-in)")
    else()
        find_path(WLED_CLIENT_DNS_SD_INCLUDE_DIR dns_sd.h)
        find_library(WLED_CLIENT_DNS_SD_LIBRARY dns_sd)
        if(WLED_CLIENT_DNS_SD_INCLUDE_DIR AND WLED_CLIENT_DNS_SD_LIBRARY)
            target_include_directories(wled_client PRIVATE ${WLED_CLIENT_DNS_SD_INCLUDE_DIR})
            target_link_libraries(wled_client PRIVATE ${WLED_CLIENT_DNS_SD_LIBRARY})
            target_compile_definitions(wled_client PRIVATE SENDSPIN_HAS_MDNS=1)
            message(STATUS "mDNS advertisement enabled (${WLED_CLIENT_DNS_SD_LIBRARY})")
        else()
            message(STATUS "mDNS advertisement disabled. Install libavahi-compat-libdnssd-dev "
                        "(Debian/Ubuntu) to enable; clients can still connect via -u ws://...")
        endif()
    endif()
    target_sources(wled_client PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../common/portaudio_sink.cpp)
    target_include_directories(wled_client PRIVATE ${PORTAUDIO_INCLUDE_DIRS})
    target_link_directories(wled_client PRIVATE ${PORTAUDIO_LIBRARY_DIRS})
    target_link_libraries(wled_client PRIVATE ${PORTAUDIO_LINK_LIBRARIES})
    # json parser
    cmake_minimum_required(VERSION 3.24)
    include(FetchContent)

    FetchContent_Declare(
        json
        URL https://github.com/nlohmann/json/releases/download/v3.12.0/json.tar.xz
        URL_HASH SHA256=42f6e95cad6ec532fd372391373363b62a14af6d771056dbfc86160e6dfff7aa
    )
    FetchContent_MakeAvailable(json)

    target_link_libraries(wled_client PRIVATE nlohmann_json::nlohmann_json)

else()
    message(STATUS "PortAudio not found or required features not enabled - wled_client will not be built")
endif()

