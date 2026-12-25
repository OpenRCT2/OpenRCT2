# Compile/link check for ICU: catches mixed ICU headers/libraries early
# (e.g. on macOS) instead of failing at full-game link time.

include(CheckCXXSourceCompiles)
include(CMakePushCheckState)

function(openrct2_check_icu_linkage)
    cmake_push_check_state(RESET)
    set(CMAKE_REQUIRED_LIBRARIES ICU::uc)
    set(CMAKE_TRY_COMPILE_TARGET_TYPE EXECUTABLE)
    unset(OPENRCT2_ICU_LINKS CACHE)
    check_cxx_source_compiles([=[
#include <unicode/unistr.h>

int main()
{
    icu::UnicodeString str = icu::UnicodeString::fromUTF8("OpenRCT2");
    str.toUpper();
    return str.length() > 0 ? 0 : 1;
}
]=] OPENRCT2_ICU_LINKS)
    cmake_pop_check_state()

    if(NOT OPENRCT2_ICU_LINKS)
        message(FATAL_ERROR
            "Failed to compile and link a test program against ICU (target ICU::uc). "
            "The ICU headers, libraries, or compiler/linker flags on this system appear to be incompatible or mixed between different ICU installations.\n"
            "  ICU_INCLUDE_DIRS: ${ICU_INCLUDE_DIRS}\n"
            "  ICU_LIBRARIES:    ${ICU_LIBRARIES}\n"
            "Remove any conflicting ICU flags from your environment or CMake cache and start a fresh build. "
            "On macOS, to use the system ICU instead of the bundled dependencies, configure a fresh build with -DMACOS_USE_DEPENDENCIES=OFF.")
    endif()
endfunction()
