# Adapted from OpenMM2 (GPL-3.0-or-later, same author).
# Installation layout and packaging.
#
# Install components:
#   app    the game: openma executable, licences, runtime DLLs, fonts
#   tools  developer tools (matool)
#
# Layouts:
#   Windows  everything in one directory (openma.exe next to its DLLs);
#            licences as LICENSE.txt and licenses\*.txt
#   Linux    FHS: bin/, share/openma/fonts, share/doc/openma,
#            share/licenses/openma
#
# Packages:
#   cpack                    Linux: .tar.gz; Windows: portable .zip (with
#                            portable.txt, so settings stay next to the exe)
#   cpack --config CPackSourceConfig.cmake   source tarball (never includes local/)
#
# Not yet (they need OpenMA's own artwork and installer pages): the Windows
# NSIS installer, the Linux desktop file, metainfo and icons.

include(GNUInstallDirs)

set(OPENMA_APP_ID "io.github.lowlevelmetal.OpenMA")
set(OPENMA_PACKAGING_DIR "${PROJECT_SOURCE_DIR}/packaging")

if(WIN32)
    set(OPENMA_INSTALL_BINDIR ".")
    set(OPENMA_INSTALL_DOCDIR ".")
    set(OPENMA_INSTALL_LICENSEDIR "licenses")
else()
    set(OPENMA_INSTALL_BINDIR "${CMAKE_INSTALL_BINDIR}")
    set(OPENMA_INSTALL_DOCDIR "${CMAKE_INSTALL_DATAROOTDIR}/doc/openma")
    set(OPENMA_INSTALL_LICENSEDIR "${CMAKE_INSTALL_DATAROOTDIR}/licenses/openma")
endif()

# --- Programs ----------------------------------------------------------------
if(TARGET openma)
    install(TARGETS openma RUNTIME DESTINATION "${OPENMA_INSTALL_BINDIR}" COMPONENT app)
endif()
if(TARGET matool)
    install(TARGETS matool RUNTIME DESTINATION "${OPENMA_INSTALL_BINDIR}" COMPONENT tools)
endif()

# Bundled fonts (cmake/Fonts.cmake). The app looks in <exe dir>/fonts and
# then <exe dir>/../share/openma/fonts (app::bundledFontPath): next to the
# executable on Windows, under share/ on Linux.
if(DEFINED OPENMA_FONT_DIR AND IS_DIRECTORY "${OPENMA_FONT_DIR}")
    if(WIN32)
        set(_font_dest "${OPENMA_INSTALL_BINDIR}/fonts")
    else()
        set(_font_dest "${CMAKE_INSTALL_DATADIR}/openma/fonts")
    endif()
    install(DIRECTORY "${OPENMA_FONT_DIR}/" DESTINATION "${_font_dest}" COMPONENT app)
endif()

# MSVC runtime DLLs next to the executable, so no VC++ redistributable is needed.
if(MSVC)
    set(CMAKE_INSTALL_SYSTEM_RUNTIME_DESTINATION "${OPENMA_INSTALL_BINDIR}")
    set(CMAKE_INSTALL_SYSTEM_RUNTIME_COMPONENT app)
    set(CMAKE_INSTALL_UCRT_LIBRARIES OFF) # part of Windows 10+; Windows 7/8 need KB2999226
    include(InstallRequiredSystemLibraries)
endif()

# --- Documentation and licences ----------------------------------------------
if(WIN32)
    install(FILES "${PROJECT_SOURCE_DIR}/LICENSE" DESTINATION "${OPENMA_INSTALL_DOCDIR}" RENAME LICENSE.txt
            COMPONENT app)
    if(EXISTS "${PROJECT_SOURCE_DIR}/README.md")
        install(FILES "${PROJECT_SOURCE_DIR}/README.md" DESTINATION "${OPENMA_INSTALL_DOCDIR}" COMPONENT app)
    endif()
else()
    install(FILES "${PROJECT_SOURCE_DIR}/LICENSE" DESTINATION "${OPENMA_INSTALL_LICENSEDIR}" COMPONENT app)
    if(EXISTS "${PROJECT_SOURCE_DIR}/README.md")
        install(FILES "${PROJECT_SOURCE_DIR}/README.md" DESTINATION "${OPENMA_INSTALL_DOCDIR}" COMPONENT app)
    endif()
endif()

# Licences of bundled third-party code: every dependency fetched with
# FetchContent and linked into the binaries ships its licence text. Test-only
# dependencies are skipped. Dependencies found as system packages are not
# bundled, so they need no notice.
set(_openma_unbundled_deps googletest gtest)
if(NOT DEFINED FETCHCONTENT_BASE_DIR)
    set(FETCHCONTENT_BASE_DIR "${CMAKE_BINARY_DIR}/_deps")
endif()
file(GLOB _openma_dep_dirs LIST_DIRECTORIES true "${FETCHCONTENT_BASE_DIR}/*-src")
foreach(dep_dir IN LISTS _openma_dep_dirs)
    get_filename_component(dep "${dep_dir}" NAME)
    string(REGEX REPLACE "-src$" "" dep "${dep}")
    if(dep IN_LIST _openma_unbundled_deps)
        continue()
    endif()
    # Licence at the top of the repository, or one level down (miniupnp keeps
    # one per subproject).
    file(GLOB licenses LIST_DIRECTORIES false
         "${dep_dir}/LICENSE*" "${dep_dir}/LICENCE*" "${dep_dir}/COPYING*"
         "${dep_dir}/*/LICENSE" "${dep_dir}/*/LICENSE.txt" "${dep_dir}/*/LICENSE.md")
    list(SORT licenses)
    if(licenses)
        list(GET licenses 0 license)
        install(FILES "${license}" DESTINATION "${OPENMA_INSTALL_LICENSEDIR}" RENAME "${dep}.txt" COMPONENT app)
    endif()
endforeach()

# Code adapted from projects that are not fetched dependencies installs its
# notice here from packaging/licenses/: the Bink decoder translated from
# FFmpeg (src/video).
if(TARGET ma_video)
    install(FILES "${OPENMA_PACKAGING_DIR}/licenses/ffmpeg.txt"
            DESTINATION "${OPENMA_INSTALL_LICENSEDIR}" COMPONENT app)
endif()
# A MinGW-w64 build links the MinGW-w64 runtime (winpthreads among it) into
# the programs: the notices it asks binaries to carry (upstream's
# COPYING.MinGW-w64-runtime.txt). GCC's own runtime needs none (the GCC
# Runtime Library Exception); MSVC builds ship Microsoft's runtime DLLs.
if(MINGW)
    install(FILES "${OPENMA_PACKAGING_DIR}/licenses/mingw-w64-runtime.txt"
            DESTINATION "${OPENMA_INSTALL_LICENSEDIR}" COMPONENT app)
endif()

# --- Product name -----------------------------------------------------------------
# A build of a fork can name its packages differently: their file names start
# with OPENMA_PACKAGE_PREFIX.
set(OPENMA_PACKAGE_PREFIX "OpenMA" CACHE STRING "The packages' file name prefix")

# --- CPack: archives -----------------------------------------------------------
set(CPACK_PACKAGE_NAME "OpenMA")
set(CPACK_PACKAGE_VENDOR "OpenMA contributors")
set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "${PROJECT_DESCRIPTION}")
set(CPACK_PACKAGE_HOMEPAGE_URL "${PROJECT_HOMEPAGE_URL}")
set(CPACK_PACKAGE_INSTALL_DIRECTORY "OpenMA")
set(CPACK_RESOURCE_FILE_LICENSE "${PROJECT_SOURCE_DIR}/LICENSE")
set(CPACK_PACKAGE_CHECKSUM SHA256)
set(CPACK_STRIP_FILES ON)
# Ship only our components (one archive): dependencies such as ENet have their
# own install() rules for headers and static libraries, which must not end up
# in the package. CPACK_COMPONENTS_ALL alone does not filter a monolithic
# archive, so list the components to install explicitly.
set(CPACK_COMPONENTS_ALL app tools)
set(CPACK_ARCHIVE_COMPONENT_INSTALL OFF)
set(CPACK_INSTALL_CMAKE_PROJECTS
    "${PROJECT_BINARY_DIR};${PROJECT_NAME};app;/"
    "${PROJECT_BINARY_DIR};${PROJECT_NAME};tools;/")
set(CPACK_VERBATIM_VARIABLES ON)

if(CMAKE_SIZEOF_VOID_P EQUAL 8)
    set(_openma_arch x86_64)
else()
    set(_openma_arch x86)
endif()
if(CMAKE_SYSTEM_PROCESSOR MATCHES "^(aarch64|arm64|ARM64)$")
    set(_openma_arch arm64)
endif()

if(WIN32)
    set(CPACK_GENERATOR ZIP)
    set(CPACK_PACKAGE_FILE_NAME "${OPENMA_PACKAGE_PREFIX}-${PROJECT_VERSION}-windows-${_openma_arch}-portable")
    # Mark the archive as a portable install (see core/Paths.h).
    set(CPACK_PRE_BUILD_SCRIPTS "${OPENMA_PACKAGING_DIR}/windows/CPackPortable.cmake")
    set(CPACK_OPENMA_PORTABLE_TXT "${OPENMA_PACKAGING_DIR}/windows/portable.txt")
else()
    set(CPACK_GENERATOR TGZ)
    set(CPACK_PACKAGE_FILE_NAME "${OPENMA_PACKAGE_PREFIX}-${PROJECT_VERSION}-linux-${_openma_arch}")
endif()

# Source package: the repository minus build output and local game data.
set(CPACK_SOURCE_GENERATOR TGZ)
set(CPACK_SOURCE_PACKAGE_FILE_NAME "OpenMA-${PROJECT_VERSION}-source")
set(CPACK_SOURCE_IGNORE_FILES
    "/\\.git/" "/\\.cache/" "/\\.vscode/" "/\\.idea/"
    "/build[^/]*/" "/out/" "/install/" "/local/"
    "\\.[Ii][Ss][Oo]$" "\\.[Xx][Ii][Ss][Oo]$" "\\.[Xx][Bb][Ee]$" "\\.[Mm][Gg][Ff]$" "\\.d1[Bb]ank$"
    "\\.[Xx][Pp][Rr]$" "\\.[Xx][Ww][Bb]$" "\\.[Xx][Ss][Bb]$" "\\.[Bb][Ii][Kk]$" "\\.sav$"
    "/CMakeUserPresets\\.json$" "/compile_commands\\.json$" "~$" "\\.swp$")

include(CPack)
