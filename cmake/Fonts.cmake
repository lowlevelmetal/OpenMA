# Adapted from OpenMM2 (GPL-3.0-or-later, same author).
# The font of OpenMA's own user interface (Dear ImGui: setup screen,
# settings page): Liberation Sans (SIL OFL 1.1). The game's text uses the
# font on the disc, so no stand-in for it is bundled.
#
# Downloads are verified by hash and tried from each mirror listed. A failed
# download is not fatal: ImGui then uses its built-in font.

set(OPENMA_FONT_CACHE "${CMAKE_BINARY_DIR}/_fonts" CACHE PATH "Download cache for bundled fonts")

# openma_fetch_archive(<name> <sha256> <url>...) -> sets <name>_DIR on success
function(openma_fetch_archive name sha256)
    set(dir "${OPENMA_FONT_CACHE}/${name}")
    if(EXISTS "${dir}/.complete")
        set(${name}_DIR "${dir}" PARENT_SCOPE)
        return()
    endif()
    set(archive "${OPENMA_FONT_CACHE}/${name}.download")
    foreach(url IN LISTS ARGN)
        # The hash is checked after the download: with EXPECTED_HASH a failed
        # download is a CMake error ("cannot compute hash on failed download"),
        # which ends the configure before the other mirrors are tried.
        file(DOWNLOAD "${url}" "${archive}" STATUS status TIMEOUT 120 INACTIVITY_TIMEOUT 30)
        list(GET status 0 code)
        if(code EQUAL 0)
            file(SHA256 "${archive}" actual)
            if(actual STREQUAL sha256)
                file(REMOVE_RECURSE "${dir}")
                file(ARCHIVE_EXTRACT INPUT "${archive}" DESTINATION "${dir}")
                file(REMOVE "${archive}")
                file(TOUCH "${dir}/.complete")
                set(${name}_DIR "${dir}" PARENT_SCOPE)
                return()
            endif()
            set(status "SHA256 ${actual}, expected ${sha256}")
        endif()
        message(STATUS "Font download failed from ${url}: ${status}")
    endforeach()
    file(REMOVE "${archive}")
    message(WARNING "Could not download ${name}; the user interface falls back to ImGui's built-in font.")
endfunction()

openma_fetch_archive(liberation 7191c669bf38899f73a2094ed00f7b800553364f90e2637010a69c0e268f25d0
    https://github.com/liberationfonts/liberation-fonts/files/7261482/liberation-fonts-ttf-2.1.5.tar.gz)

set(OPENMA_FONT_FILES)
if(liberation_DIR)
    set(_lib "${liberation_DIR}/liberation-fonts-ttf-2.1.5")
    list(APPEND OPENMA_FONT_FILES
        "${_lib}/LiberationSans-Regular.ttf=LiberationSans-Regular.ttf"
        "${_lib}/LICENSE=LiberationSans-LICENSE.txt")
endif()

# Fonts live in <bin>/fonts next to the executables, in the build tree and
# when installed (see cmake/Packaging.cmake).
# Multi-config generators (Visual Studio, Ninja Multi-Config) put executables
# in <bin>/<config>/, so the fonts are copied there too.
set(OPENMA_FONT_DIR "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/fonts")
set(_font_dirs "${OPENMA_FONT_DIR}")
foreach(config IN LISTS CMAKE_CONFIGURATION_TYPES)
    list(APPEND _font_dirs "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/${config}/fonts")
endforeach()
foreach(dir IN LISTS _font_dirs)
    file(MAKE_DIRECTORY "${dir}")
    foreach(entry IN LISTS OPENMA_FONT_FILES)
        string(REPLACE "=" ";" pair "${entry}")
        list(GET pair 0 src)
        list(GET pair 1 dst)
        configure_file("${src}" "${dir}/${dst}" COPYONLY)
    endforeach()
endforeach()
