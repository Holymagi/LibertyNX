if(NOT COMMAND nx_generate_nacp)
    message(FATAL_ERROR "The `nx_generate_nacp` cmake command is not available. Please use an appropriate Nintendo Switch toolchain.")
endif()

if(NOT COMMAND nx_create_nro)
    message(FATAL_ERROR "The `nx_create_nro` cmake command is not available. Please use an appropriate Nintendo Switch toolchain.")
endif()

set(CMAKE_EXECUTABLE_SUFFIX ".elf")

function(re3_platform_target TARGET)
    cmake_parse_arguments(RPT "INSTALL" "" "" ${ARGN})

    get_target_property(TARGET_TYPE "${TARGET}" TYPE)
    if(TARGET_TYPE STREQUAL "EXECUTABLE")
        nx_generate_nacp(${TARGET}.nacp
            NAME "LibertyNX - GTA III"
            AUTHOR "${${PROJECT}_AUTHOR}"
            VERSION "0.1.0-${GIT_SHA1}"
        )

        # The icon is made from a picture that stays out of the repository.
        # Without it, or without PowerShell to scale it, the NRO gets the default icon of libnx.
        set(ICON_SOURCE "${PROJECT_SOURCE_DIR}/asset/gta3.jpg")
        set(ICON_ARGS)
        find_program(POWERSHELL_EXE NAMES powershell pwsh)
        if(EXISTS "${ICON_SOURCE}" AND POWERSHELL_EXE)
            set(ICON "${CMAKE_CURRENT_BINARY_DIR}/${TARGET}_icon.jpg")
            set(ICON_SCRIPT "${PROJECT_SOURCE_DIR}/cmake/nx/MakeIcon.ps1")
            add_custom_command(
                OUTPUT "${ICON}"
                COMMAND "${POWERSHELL_EXE}" -NoProfile -ExecutionPolicy Bypass -File "${ICON_SCRIPT}" "${ICON_SOURCE}" "${ICON}"
                DEPENDS "${ICON_SOURCE}" "${ICON_SCRIPT}"
                VERBATIM
            )
            set(ICON_ARGS ICON "${ICON}")
            message(STATUS "NRO icon: ${ICON_SOURCE}")
        else()
            message(STATUS "NRO icon: default of libnx")
        endif()

        nx_create_nro(${TARGET}
            NACP ${TARGET}.nacp
            ${ICON_ARGS}
        )

        # crash addresses are looked up in this list
        add_custom_command(TARGET ${TARGET} POST_BUILD
            COMMAND "${CMAKE_NM}" -CSn "$<TARGET_FILE:${TARGET}>" > "$<TARGET_FILE:${TARGET}>.symbols.txt"
            BYPRODUCTS "${CMAKE_CURRENT_BINARY_DIR}/${TARGET}.elf.symbols.txt"
            VERBATIM
        )

        set(NRO "${CMAKE_CURRENT_BINARY_DIR}/${TARGET}.nro")
        add_custom_command(
            OUTPUT "${NRO}.sha256"
            COMMAND "${CMAKE_COMMAND}" "-DFILE=${NRO}" -P "${PROJECT_SOURCE_DIR}/cmake/nx/WriteSha256.cmake"
            DEPENDS "${NRO}"
            VERBATIM
        )
        add_custom_target(${TARGET}_sha256 ALL DEPENDS "${NRO}.sha256")
        add_dependencies(${TARGET}_sha256 ${TARGET}_nro)

        if(${PROJECT}_INSTALL AND RPT_INSTALL)
            get_target_property(TARGET_OUTPUT_NAME ${TARGET} OUTPUT_NAME)
            if(NOT TARGET_OUTPUT_NAME)
                set(TARGET_OUTPUT_NAME "${TARGET}")
            endif()

            install(FILES "${CMAKE_CURRENT_BINARY_DIR}/${TARGET_OUTPUT_NAME}.nro"
                DESTINATION "."
            )
        endif()
    endif()
endfunction()
