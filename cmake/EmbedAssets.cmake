# The assembler copies the original bytes directly; no generated megabytes of C literals.
set(embedded_source "${CMAKE_CURRENT_BINARY_DIR}/embedded_assets.S")
set(embedded_assembly "")
set(embedded_declarations "#pragma once\n\nnamespace abyss::assets {\n")
set(embedded_inputs "")

macro(embed_asset name relative_path)
    set(asset_path "${CMAKE_CURRENT_SOURCE_DIR}/assets/${relative_path}")
    file(SIZE "${asset_path}" asset_size)
    list(APPEND embedded_inputs "${asset_path}")
    string(APPEND embedded_assembly
        ".balign 16\n.globl ASSET(abyss_${name})\nASSET(abyss_${name}):\n.incbin \"${asset_path}\"\n")
    string(APPEND embedded_declarations
        "extern \"C\" const unsigned char abyss_${name}[${asset_size}];\n")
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

set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${embedded_inputs})
set_source_files_properties("${embedded_source}" PROPERTIES OBJECT_DEPENDS "${embedded_inputs}")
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
file(GENERATE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/embedded_assets.hpp"
    CONTENT "${embedded_declarations}}  // namespace abyss::assets\n")
