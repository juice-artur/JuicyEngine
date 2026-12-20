include(Utilities)

add_executable(JuicyEditor
    Source/main.cpp
    Source/Editor/EditorLayer.cpp
    Source/Editor/EditorLayer.h
)

target_precompile_headers(JuicyEditor PRIVATE
    "${CMAKE_SOURCE_DIR}/JuicyEngine/Source/jepch.h"
)

target_include_directories(JuicyEditor PRIVATE Source)

target_link_libraries(JuicyEditor PRIVATE
    JuicyEngine
    project_warnings
)

set_target_properties(JuicyEditor PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/Bin"
    VS_DEBUGGER_WORKING_DIRECTORY "$<TARGET_FILE_DIR:JuicyEditor>"
)

add_custom_command(TARGET JuicyEditor POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_SOURCE_DIR}/Sandbox/Assets"
            "$<TARGET_FILE_DIR:JuicyEditor>/Assets"
        VERBATIM
        COMMENT "Copying game assets to $<TARGET_FILE_DIR:JuicyEditor>/Assets"
)

juicy_copy_engine_assets(JuicyEditor)

if(WIN32 AND TARGET SDL3::SDL3)
    copy_runtime_dll(JuicyEditor SDL3::SDL3)
endif()