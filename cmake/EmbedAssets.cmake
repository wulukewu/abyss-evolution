# Copy the original bytes with the platform assembler or Windows resource compiler.
set(embedded_assembly "")
set(embedded_resources "#pragma code_page(65001)\n")
set(embedded_declarations "#pragma once\n\n#include <span>\n\nnamespace abyss::assets {\n")
set(embedded_inputs "")
set(embedded_id 100)
if(WIN32)
    string(APPEND embedded_declarations "std::span<const unsigned char> embedded_resource(int id);\n")
endif()

macro(embed_asset name relative_path)
    set(asset_path "${CMAKE_CURRENT_SOURCE_DIR}/assets/${relative_path}")
    file(SIZE "${asset_path}" asset_size)
    if(asset_size GREATER 2147483647)
        message(FATAL_ERROR "Asset exceeds the raylib memory loader size limit: ${asset_path}")
    endif()
    list(APPEND embedded_inputs "${asset_path}")
    if(WIN32)
        math(EXPR embedded_id "${embedded_id} + 1")
        string(APPEND embedded_resources "${embedded_id} RCDATA \"${asset_path}\"\n")
        set(asset_bytes "embedded_resource(${embedded_id})")
    else()
        string(APPEND embedded_assembly
            ".balign 16\n.globl ASSET(abyss_bytes_${name})\nASSET(abyss_bytes_${name}):\n.incbin \"${asset_path}\"\n")
        string(APPEND embedded_declarations
            "extern \"C\" const unsigned char abyss_bytes_${name}[${asset_size}];\n")
        set(asset_bytes "abyss_bytes_${name}")
    endif()
    string(APPEND embedded_declarations
        "inline std::span<const unsigned char> abyss_${name}() { return ${asset_bytes}; }\n")
endmacro()

embed_asset(font fonts/Inter.ttf)
embed_asset(font_license fonts/OFL.txt)
embed_asset(aquaria audio/aquaria.wav)
embed_asset(dark_fog audio/dark-fog.mp3)
embed_asset(caverns audio/caverns.ogg)
embed_asset(last_one audio/last-one.ogg)
embed_asset(pop audio/pop.ogg)
embed_asset(low_thud audio/low-thud.ogg)
embed_asset(shine audio/shine.ogg)
embed_asset(roar audio/roar.wav)
embed_asset(burst audio/burst.ogg)
embed_asset(birth audio/birth.wav)
embed_asset(win audio/win.ogg)
embed_asset(lose audio/lose.ogg)
embed_asset(creature_art art/creatures.bin)
embed_asset(prop_art art/props.bin)
# Artwork textures cut from the original images by tools/art/texture.py (names match creatures.bin / props.bin).
foreach(texture player shoal shrimp puffer shallow_hunter lanternfish jellyfish squid barracuda angler gulper octopus
        leviathan coral_a coral_b kelp vent pillar_a pillar_b pillar_c seabed far_ridge)
    embed_asset(tex_${texture} art/textures/${texture}.png)
endforeach()
embed_asset(window_icon icon/abyss-256.png)
if(APPLE)
    # Dock icon for the unbundled macOS executable (set at run time, see src/macos_dock_icon.mm).
    embed_asset(dock_icon icon/abyss-512.png)
endif()

if(WIN32)
    # Executable icon shown by Explorer and the taskbar (the window icon is set at run time).
    set(app_icon "${CMAKE_CURRENT_SOURCE_DIR}/assets/icon/abyss.ico")
    list(APPEND embedded_inputs "${app_icon}")
    string(APPEND embedded_resources "1 ICON \"${app_icon}\"\n")
endif()

set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${embedded_inputs})
if(WIN32)
    set(embedded_source "${CMAKE_CURRENT_BINARY_DIR}/embedded_assets.rc")
    file(GENERATE OUTPUT "${embedded_source}" CONTENT "${embedded_resources}")
else()
    set(embedded_source "${CMAKE_CURRENT_BINARY_DIR}/embedded_assets.S")
    file(GENERATE OUTPUT "${embedded_source}" CONTENT
"#ifdef __APPLE__
#define ASSET(name) _##name
.section __TEXT,__const
#else
#define ASSET(name) name
.section .rodata
#endif
${embedded_assembly}
#ifndef __APPLE__
.section .note.GNU-stack,\"\",%progbits
#endif
")
endif()
set_source_files_properties("${embedded_source}" PROPERTIES OBJECT_DEPENDS "${embedded_inputs}")
file(GENERATE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/embedded_assets.hpp"
    CONTENT "${embedded_declarations}}  // namespace abyss::assets\n")
