set(TINYGLTF_BUILD_LOADER_EXAMPLE OFF CACHE BOOL "" FORCE)
set(TINYGLTF_INSTALL OFF CACHE BOOL "" FORCE)

add_subdirectory(tinygltf)
add_subdirectory(SDL)
add_subdirectory(spdlog)
add_subdirectory(glm)
add_subdirectory(stb)
add_subdirectory(ImGuizmo)
add_subdirectory(entt)
add_subdirectory(json)

find_package(Vulkan REQUIRED)

set(IMGUI_SOURCES
    imgui-docking/imgui.cpp
    imgui-docking/imgui_draw.cpp
    imgui-docking/imgui_widgets.cpp
    imgui-docking/imgui_tables.cpp
    imgui-docking/imgui_demo.cpp
    imgui-docking/misc/cpp/imgui_stdlib.cpp
    imgui-docking/backends/imgui_impl_sdl3.cpp
    imgui-docking/backends/imgui_impl_vulkan.cpp
)

add_library(imgui STATIC ${IMGUI_SOURCES})

target_include_directories(imgui PUBLIC 
    ${CMAKE_CURRENT_SOURCE_DIR}/imgui-docking
    ${CMAKE_CURRENT_SOURCE_DIR}/imgui-docking/backends
)

target_link_libraries(imgui PUBLIC Vulkan::Vulkan SDL3::SDL3)
target_link_libraries(imguizmo PUBLIC imgui)


add_library(vendor INTERFACE)

target_include_directories(vendor SYSTEM INTERFACE
        ${CMAKE_CURRENT_SOURCE_DIR}/tinygltf
)

target_link_libraries(vendor INTERFACE 
    glm::glm
    SDL3::SDL3 
    spdlog::spdlog
    Vulkan::Vulkan
    stb
    imgui
    imguizmo
    EnTT::EnTT
    nlohmann_json::nlohmann_json
)
