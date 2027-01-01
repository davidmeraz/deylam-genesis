add_library(genesis-references
    ../editor/projects/basedialog.cpp
    ../editor/projects/characterdialog.cpp
    ../editor/projects/hub.cpp
    ../editor/projects/projectcards.cpp
    ../editor/projects/projects.cpp
    ../editor/references/apikeyfield.cpp
    ../editor/references/atlasdialog.cpp
    ../editor/references/ideawriter.cpp
    ../editor/references/keyring.cpp
    ../editor/references/referenceboard.cpp
    ../editor/references/referencedialog.cpp
    ../editor/references/referencestudio.cpp
    ../editor/references/sunburst.cpp
)
target_include_directories(genesis-references PUBLIC ../editor)
target_link_libraries(genesis-references PUBLIC genesis Qt6::Widgets Qt6::Network PRIVATE Qt6::Concurrent)
find_package(PkgConfig QUIET)
if(PkgConfig_FOUND)
    pkg_check_modules(LIBSECRET QUIET IMPORTED_TARGET libsecret-1)
    if(TARGET PkgConfig::LIBSECRET)
        target_link_libraries(genesis-references PRIVATE PkgConfig::LIBSECRET)
        target_compile_definitions(genesis-references PRIVATE GENESIS_LIBSECRET)
    endif()
endif()

add_library(genesis-viewport STATIC
    ../editor/animation/clipshelf.cpp
    ../editor/animation/curveeditor.cpp
    ../editor/animation/layerpanel.cpp
    ../editor/animation/motionpanel.cpp
    ../editor/animation/motiontrack.cpp
    ../editor/animation/qualitydialog.cpp
    ../editor/animation/rigpanel.cpp
    ../editor/panels/anatomypanel.cpp
    ../editor/panels/atelierpanel.cpp
    ../editor/panels/celestialpanel.cpp
    ../editor/panels/comparisonpanel.cpp
    ../editor/panels/handpanel.cpp
    ../editor/panels/identitypanel.cpp
    ../editor/panels/intelligencepanel.cpp
    ../editor/panels/reachpanel.cpp
    ../editor/panels/strandpanel.cpp
    ../editor/panels/torsopanel.cpp
    ../editor/panels/volumeinspector.cpp
    ../editor/studio/live.cpp
    ../editor/viewport/compass.cpp
    ../editor/viewport/render.cpp
    ../editor/viewport/retopoview.cpp
    ../editor/viewport/rigview.cpp
    ../editor/viewport/strandview.cpp
    ../editor/viewport/stroke.cpp
    ../editor/viewport/view.cpp
)

target_include_directories(genesis-viewport PUBLIC ../editor)
target_link_libraries(genesis-viewport PUBLIC
    genesis-mcp Qt6::Svg Qt6::Widgets Qt6::Concurrent Vulkan::Vulkan
)

add_library(genesis-studio STATIC
    ../editor/studio/animationstudio.cpp
    ../editor/studio/motionmap.cpp
    ../editor/panels/brushpanel.cpp
    ../editor/panels/objectpanel.cpp
    ../editor/panels/topologypanel.cpp
    ../editor/studio/piecelibrary.cpp
    ../editor/studio/recovery.cpp
    ../editor/studio/studio.cpp
    ../editor/studio/studiocommands.cpp
    ../editor/studio/studiodocument.cpp
    ../editor/studio/studiolayout.cpp
    ../editor/studio/studiomenus.cpp
    ../editor/studio/studiorecovery.cpp
)
target_link_libraries(genesis-studio PUBLIC genesis-viewport genesis-link genesis-references)

add_executable(deylam-genesis ../editor/main.cpp)
target_link_libraries(deylam-genesis PRIVATE genesis-studio)

set(theme_files ${GENESIS_ROOT}/assets/hub-folder.svg ${GENESIS_ROOT}/assets/hub-chevron.svg ${GENESIS_ROOT}/assets/theme.qss ${GENESIS_ROOT}/assets/check.svg ${GENESIS_ROOT}/assets/genesis.svg ${GENESIS_ROOT}/assets/eye-open.svg ${GENESIS_ROOT}/assets/eye-closed.svg)
foreach(stage vert frag)
    set(src ${GENESIS_ROOT}/assets/shaders/scene.${stage})
    set(out ${CMAKE_CURRENT_BINARY_DIR}/scene.${stage}.spv)
    add_custom_command(OUTPUT ${out} COMMAND Vulkan::glslc ${src} -o ${out} DEPENDS ${src} ${GENESIS_ROOT}/assets/shaders/state.glsl ${GENESIS_ROOT}/assets/shaders/lineart.glsl ${GENESIS_ROOT}/assets/shaders/cloth.glsl)
    list(APPEND shaders ${out})
endforeach()
qt_add_resources(deylam-genesis shaders PREFIX "/" BASE ${CMAKE_CURRENT_BINARY_DIR} FILES ${shaders})
qt_add_resources(deylam-genesis theme PREFIX "/" BASE "${GENESIS_ROOT}" FILES ${theme_files})
