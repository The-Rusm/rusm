cmake_minimum_required(VERSION 3.15)
project(rusm C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_INTERPROCEDURAL_OPTIMIZATION TRUE)
include(GNUInstallDirs)
include(ExternalProject)

find_program(GO_EXECUTABLE go REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(JSONC REQUIRED json-c)

# Пути для Go
set(GO_SRC_DIR "${CMAKE_CURRENT_SOURCE_DIR}/src")
set(GO_LIB_DIR "${CMAKE_CURRENT_BINARY_DIR}/go_lib")
set(GO_STATIC_LIB "${GO_LIB_DIR}/librusm_resolver.a")

file(MAKE_DIRECTORY ${GO_LIB_DIR})

ExternalProject_Add(go_resolver_lib
    SOURCE_DIR "${GO_SRC_DIR}"
    CONFIGURE_COMMAND ${CMAKE_COMMAND} -E chdir "<SOURCE_DIR>" ${GO_EXECUTABLE} get github.com/chai2010/gettext-go
    BUILD_COMMAND ${CMAKE_COMMAND} -E chdir "<SOURCE_DIR>" ${GO_EXECUTABLE} build -buildmode=c-archive -o "${GO_STATIC_LIB}" main.go
    INSTALL_COMMAND ""
    BUILD_BYPRODUCTS "${GO_STATIC_LIB}"
)

add_executable(rusm 
    src/main.c
    src/cross.c
    src/cross.h
    src/translator.c
    src/translator.h
    src/build.c
    src/build.h
)

find_package(Threads REQUIRED)
target_link_libraries(rusm PRIVATE Threads::Threads)

add_library(rusm_resolver STATIC IMPORTED GLOBAL)
set_target_properties(rusm_resolver PROPERTIES
    IMPORTED_LOCATION "${GO_STATIC_LIB}"
)
add_dependencies(rusm_resolver go_resolver_lib)

target_link_libraries(rusm PRIVATE rusm_resolver ${JSONC_LIBRARIES})
target_include_directories(rusm PRIVATE ${JSONC_INCLUDE_DIRS})

if(NOT WIN32)
    find_package(Gettext REQUIRED)
    if(GETTEXT_FOUND)
        set(LANGUAGES ru)
        foreach(LANG ${LANGUAGES})
            set(PO_FILE "${CMAKE_CURRENT_SOURCE_DIR}/po/${LANG}.po")
            set(MO_DIR "${CMAKE_CURRENT_BINARY_DIR}/locale/${LANG}/LC_MESSAGES")
            set(MO_FILE "${MO_DIR}/rusm.mo")
            file(MAKE_DIRECTORY ${MO_DIR})
            add_custom_command(
                OUTPUT ${MO_FILE}
                COMMAND ${GETTEXT_MSGFMT_EXECUTABLE} -o ${MO_FILE} ${PO_FILE}
                DEPENDS ${PO_FILE}
            )
            list(APPEND MO_FILES ${MO_FILE})

            install(FILES ${MO_FILES} DESTINATION "${CMAKE_INSTALL_DATADIR}/locale/${LANG}/LC_MESSAGES")
        endforeach()
        add_custom_target(translations ALL DEPENDS ${MO_FILES})
        add_dependencies(rusm translations)
        target_compile_definitions(rusm PRIVATE LOCALEDIR="${CMAKE_INSTALL_FULL_DATADIR}/locale")
    endif()
endif()


install(TARGETS rusm RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
