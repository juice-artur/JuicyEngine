cmake_minimum_required(VERSION 3.20)

set(SOURCES
    Source/Editor/EditorLayer.cpp
    Source/Editor/EditorLayer.h
)

add_library(JuicyEditor STATIC)

target_precompile_headers(JuicyEditor PRIVATE "${CMAKE_SOURCE_DIR}/JuicyEngine/Source/jepch.h")

target_sources(JuicyEditor PRIVATE ${SOURCES})

source_group(TREE "${CMAKE_CURRENT_SOURCE_DIR}" FILES ${SOURCES})

target_link_libraries(JuicyEditor
        PUBLIC  JuicyEngine
        PRIVATE project_warnings
)

target_include_directories(JuicyEditor PUBLIC "Source")
