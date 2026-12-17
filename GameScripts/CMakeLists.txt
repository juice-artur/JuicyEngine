cmake_minimum_required(VERSION 3.20)

add_library(GameScripts MODULE
    Source/ScriptRegistry.cpp
    Source/Scripts/Rotate.script.h
    Source/MakeScriptType.h
)

target_include_directories(GameScripts PRIVATE
    "${PROJECT_SOURCE_DIR}/JuicyEngine/Source"
)

target_link_libraries(GameScripts PRIVATE
    project_options
    project_warnings
)

set_target_properties(GameScripts PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/Bin"
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/Bin"
)

add_custom_command(TARGET GameScripts POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E touch "$<TARGET_FILE:GameScripts>.ready"
    VERBATIM
)