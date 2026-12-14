function(copy_runtime_dll TARGET DLL_TARGET)
    add_custom_command(TARGET ${TARGET} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
            $<TARGET_FILE:${DLL_TARGET}>
            $<TARGET_FILE_DIR:${TARGET}>
    )
endfunction()

get_filename_component(JUICY_ENGINE_ASSETS_DIR
    "${CMAKE_CURRENT_LIST_DIR}/../JuicyEngine/Assets" ABSOLUTE)

function(juicy_copy_engine_assets TARGET)
    if(NOT TARGET ${TARGET})
        message(FATAL_ERROR "juicy_copy_engine_assets: unknown target '${TARGET}'")
    endif()
    if(NOT EXISTS "${JUICY_ENGINE_ASSETS_DIR}")
        message(FATAL_ERROR "Engine assets not found: ${JUICY_ENGINE_ASSETS_DIR}")
    endif()

    add_custom_command(TARGET ${TARGET} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${JUICY_ENGINE_ASSETS_DIR}"
            "$<TARGET_FILE_DIR:${TARGET}>/Assets"
        VERBATIM
        COMMENT "Copying JuicyEngine assets to $<TARGET_FILE_DIR:${TARGET}>/Assets"
    )
endfunction()

