cmake_minimum_required (VERSION 3.22)
# On a Mac: one plug-in for Apple's own chips and for Intel, from macOS 11 on (other systems pay no heed to these two)
set (CMAKE_OSX_DEPLOYMENT_TARGET 11.0 CACHE STRING "The oldest macOS it runs on")
set (CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "The kinds of Mac it runs on")
project (NeoBeat VERSION 3.1.2 LANGUAGES C CXX)
if (APPLE)
    enable_language (OBJC OBJCXX)
endif()

# The tester's edition: one kit, five patterns of every genre, no other presets (Source/engine/Edition.h)
option (NEOBEAT_TESTER "The edition that goes to a tester" OFF)
if (NEOBEAT_TESTER)
    add_compile_definitions (NEOBEAT_TESTER=1)
endif()

set (CMAKE_CXX_STANDARD 17)
set (CMAKE_CXX_STANDARD_REQUIRED ON)
set_property (GLOBAL PROPERTY USE_FOLDERS ON)

# The shared code: Source/neobeat is the repository's 'shared' branch, pulled in with git subtree, and
# the same in NeoBeat, Batchcut and MidiJaQ. A file changed here alone stops the build, now and on
# every build after (Source/neobeat/README.md says how shared code is changed).
include (Source/neobeat/check-shared.cmake)
add_custom_target (check_shared ALL
    COMMAND ${CMAKE_COMMAND} -P ${CMAKE_CURRENT_SOURCE_DIR}/Source/neobeat/check-shared.cmake
    COMMENT "Checking the shared code against the shared branch"
    VERBATIM)

# the sources are UTF-8 (comments use a few symbols); MSVC otherwise reads them in the local code page
if (MSVC)
    add_compile_options (/utf-8 /Z7)                # /Z7: debug info in the objects (no shared PDB while compiling in parallel)
    add_link_options (/DEBUG /OPT:REF /OPT:ICF)     # a PDB beside each binary, for readable crash stacks; the code is unchanged
else()
    # a * b + c is worked out in two steps everywhere, as on Windows. On Apple's chips it would be one step in some places and two
    # in others, as the compiler sees fit, and the two kinds of Mac would not play the same.
    add_compile_options (-ffp-contract=off)
endif()

# ThreadSanitizer for the Linux test tools, in a build folder of its own (-DNEOBEAT_TSAN=ON): every
# access two threads make to the same memory without synchronising is reported (tools/PresetStress.cpp).
option (NEOBEAT_TSAN "Build with ThreadSanitizer (Linux test builds only)" OFF)
if (NEOBEAT_TSAN)
    add_compile_options (-fsanitize=thread -g -O1)
    add_link_options (-fsanitize=thread)
endif()

# JUCE: a local checkout (-DJUCE_DIR=...) or fetched at configure time.
if (DEFINED JUCE_DIR)
    add_subdirectory (${JUCE_DIR} ${CMAKE_BINARY_DIR}/JUCE)
else()
    include (FetchContent)
    FetchContent_Declare (JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.15
        GIT_SHALLOW ON)
    FetchContent_MakeAvailable (JUCE)
endif()

# NeoBeat 3.1 is a plugin of its own beside the installed NeoBeat (the user, 19 Dec): its own plugin code,
# bundle id and file names, so Ableton lists both and nothing is replaced. Sets saved with 3.1 open in 3.1; the
# presets folder is shared.
# The reverbs and delays a tab can be sent to. The Airwindows code is large, so it is compiled once here and
# every program that runs the workstation links to it.
add_library (neobeat_tabfx STATIC Source/engine/TabFx.cpp)
target_include_directories (neobeat_tabfx PRIVATE Source)
set_target_properties (neobeat_tabfx PROPERTIES POSITION_INDEPENDENT_CODE ON)

set (NEOBEAT_FORMATS VST3 Standalone)
if (APPLE)
    list (APPEND NEOBEAT_FORMATS AU)       # Logic and GarageBand take nothing else
endif()
juce_add_plugin (NeoBeat
    COMPANY_NAME "Marbelite"
    BUNDLE_ID "com.marbelite.neobeat31"
    PLUGIN_MANUFACTURER_CODE Mrbl
    PLUGIN_CODE Nb31
    FORMATS ${NEOBEAT_FORMATS}
    PRODUCT_NAME "NeoBeat 3.1"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument Drum)

# The glass box's pictures and the two typefaces (tools/glass makes the pictures; the typefaces are under the SIL Open
# Font License, whose text is beside them). In a library of their own, so they are compiled once.
file (GLOB NEOBEAT_GLASS_FILES CONFIGURE_DEPENDS Resources/glass/*.jpg Resources/glass/*.png Resources/glass/*.ttf)
juce_add_binary_data (NeoBeatGlass HEADER_NAME GlassData.h NAMESPACE glassdata SOURCES ${NEOBEAT_GLASS_FILES})
set_target_properties (NeoBeatGlass PROPERTIES POSITION_INDEPENDENT_CODE ON)

set (NEOBEAT_UI_SOURCES
    Source/ui/Look.cpp
    Source/ui/Glass.cpp
    Source/ui/Blocks.cpp
    Source/ui/Shell.cpp
    Source/ui/KitRoom.cpp
    Source/ui/Inspector.cpp
    Source/ui/MatrixRoom.cpp
    Source/ui/GridKeyMap.cpp
    Source/ui/Windows.cpp
    Source/ui/Panels.cpp
    Source/ui/JackRoom.cpp
    Source/ui/StereoRoom.cpp Source/ui/DesignRoom.cpp
    Source/ui/Browser.cpp
    Source/ui/BandsWindow.cpp
    Source/ui/ToneWindow.cpp
    Source/ui/ChainsWindow.cpp
    Source/ui/Frame.cpp
    Source/neobeat/shared/rooms/BandsRoomUi.cpp
    Source/neobeat/shared/rooms/PresetBar.cpp)

target_sources (NeoBeat PRIVATE
    Source/plugin/PluginProcessor.cpp
    Source/plugin/PresetDesigner.cpp
    Source/plugin/PluginEditor.cpp
    ${NEOBEAT_UI_SOURCES})

target_compile_definitions (NeoBeat PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0)

target_link_libraries (NeoBeat
    PRIVATE
        neobeat_tabfx NeoBeatGlass juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags)

# Framework-free tools: the offline renderer and the sequencer test run the
# exact engine the plugin uses.
# ---- the two effects on their own: one processor compiled twice (NB_FX_KIND 0 Friction Stretch, 1 Bounce Delay)
function (neobeat_add_fx target kind product code bundle)
    juce_add_plugin (${target}
        COMPANY_NAME "Marbelite"
        BUNDLE_ID "${bundle}"
        PLUGIN_MANUFACTURER_CODE Mrbl
        PLUGIN_CODE ${code}
        FORMATS VST3 Standalone
        PRODUCT_NAME "${product}"
        IS_SYNTH FALSE
        NEEDS_MIDI_INPUT TRUE
        NEEDS_MIDI_OUTPUT FALSE
        IS_MIDI_EFFECT FALSE
        EDITOR_WANTS_KEYBOARD_FOCUS FALSE
        COPY_PLUGIN_AFTER_BUILD FALSE
        VST3_CATEGORIES Fx Delay)
    target_sources (${target} PRIVATE Source/fx/FxProcessor.cpp Source/fx/FxEditor.cpp)
    target_include_directories (${target} PRIVATE Source)
    target_compile_definitions (${target} PUBLIC
        NB_FX_KIND=${kind}
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0
        JUCE_REPORT_APP_USAGE=0)
    target_link_libraries (${target}
        PRIVATE juce::juce_audio_utils juce::juce_dsp
        PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags)
endfunction()
neobeat_add_fx (NeoBeatFriction 0 "Friction Stretch" Nbfs "com.marbelite.frictionstretch")
neobeat_add_fx (NeoBeatBounce 1 "Bounce Delay" Nbbd "com.marbelite.bouncedelay")

add_executable (neobeat_cli tools/neobeat_cli.cpp)
add_executable (test_fx tools/test_fx.cpp)
add_executable (test_sequencer tools/test_sequencer.cpp)
add_executable (test_workstation tools/test_workstation.cpp)
add_executable (test_jack tools/test_jack.cpp)
add_executable (test_livefx tools/test_livefx.cpp)
add_executable (test_room tools/test_room.cpp)
target_include_directories (test_room PRIVATE Source)
add_executable (test_analysis tools/test_analysis.cpp)
add_executable (test_chain tools/test_chain.cpp)
add_executable (test_tabfx tools/test_tabfx.cpp)
add_executable (test_design tools/test_design.cpp)
find_package (Threads REQUIRED)
target_link_libraries (test_workstation PRIVATE neobeat_tabfx Threads::Threads)
target_link_libraries (test_jack PRIVATE neobeat_tabfx Threads::Threads)
target_link_libraries (test_chain PRIVATE neobeat_tabfx Threads::Threads)
target_link_libraries (test_tabfx PRIVATE neobeat_tabfx Threads::Threads)
# The workstation test is one long main() with dozens of project copies in it, and MSVC gives each block its
# own stack space: 8 MB for its main thread (the engine's own threads keep Windows' 1 MB, as in the plugin).
# The sound-engine test is the same kind: its main() needs about 1.2 MB laid out that way (gcc with
# -fstack-reuse=none), past Windows' 1 MB, and it stopped before its first line on the Windows runner.
if (MSVC)
    target_link_options (test_workstation PRIVATE /STACK:8388608)
    target_link_options (test_chain PRIVATE /STACK:8388608)
    target_link_options (test_tabfx PRIVATE /STACK:8388608)
endif()
target_include_directories (test_fx PRIVATE Source)
target_link_libraries (test_fx PRIVATE Threads::Threads)

# Linux and the Mac: render the editor to a PNG (UI check without a display server), and the other tools that run the whole plug-in.
if (UNIX AND NEOBEAT_SNAPSHOT)
    juce_add_console_app (NeoBeatSnapshot PRODUCT_NAME "NeoBeatSnapshot")
    target_sources (NeoBeatSnapshot PRIVATE tools/Snapshot.cpp Source/plugin/PluginProcessor.cpp Source/plugin/PresetDesigner.cpp Source/plugin/PluginEditor.cpp ${NEOBEAT_UI_SOURCES})
    target_compile_definitions (NeoBeatSnapshot PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries (NeoBeatSnapshot PRIVATE neobeat_tabfx NeoBeatGlass juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags)
    foreach (fx "Friction;0" "Bounce;1")
        list (GET fx 0 fxName)
        list (GET fx 1 fxKind)
        juce_add_console_app (Fx${fxName}HostTest PRODUCT_NAME "Fx${fxName}HostTest")
        target_sources (Fx${fxName}HostTest PRIVATE tools/FxHostTest.cpp Source/fx/FxProcessor.cpp Source/fx/FxEditor.cpp)
        target_include_directories (Fx${fxName}HostTest PRIVATE Source)
        target_compile_definitions (Fx${fxName}HostTest PRIVATE NB_FX_KIND=${fxKind} JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1)
        target_link_libraries (Fx${fxName}HostTest PRIVATE juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags)
    endforeach()
    juce_add_console_app (NeoBeatHostTest PRODUCT_NAME "NeoBeatHostTest")
    target_sources (NeoBeatHostTest PRIVATE tools/HostTest.cpp Source/plugin/PluginProcessor.cpp Source/plugin/PresetDesigner.cpp Source/plugin/PluginEditor.cpp ${NEOBEAT_UI_SOURCES})
    target_compile_definitions (NeoBeatHostTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries (NeoBeatHostTest PRIVATE neobeat_tabfx NeoBeatGlass juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags)
    # every factory preset rendered through the whole plugin, so two builds can be compared (tools/compare_renders.py)
    juce_add_console_app (NeoBeatRender PRODUCT_NAME "NeoBeatRender")
    target_sources (NeoBeatRender PRIVATE tools/RenderPresets.cpp Source/plugin/PluginProcessor.cpp Source/plugin/PresetDesigner.cpp Source/plugin/PluginEditor.cpp ${NEOBEAT_UI_SOURCES})
    target_compile_definitions (NeoBeatRender PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries (NeoBeatRender PRIVATE neobeat_tabfx NeoBeatGlass juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags)
    # presets loaded as fast as the mouse sweeps the list while NeoBeat plays on its own audio thread (fix 8)
    juce_add_console_app (NeoBeatStress PRODUCT_NAME "NeoBeatStress")
    target_sources (NeoBeatStress PRIVATE tools/PresetStress.cpp Source/plugin/PluginProcessor.cpp Source/plugin/PresetDesigner.cpp Source/plugin/PluginEditor.cpp ${NEOBEAT_UI_SOURCES})
    target_compile_definitions (NeoBeatStress PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries (NeoBeatStress PRIVATE neobeat_tabfx NeoBeatGlass juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags)
    # goes through the window as a hand would, for the manual: its steps are tried and its pictures taken (docs/manual)
    juce_add_console_app (NeoBeatWalk PRODUCT_NAME "NeoBeatWalk")
    target_sources (NeoBeatWalk PRIVATE tools/Walk.cpp Source/plugin/PluginProcessor.cpp Source/plugin/PresetDesigner.cpp Source/plugin/PluginEditor.cpp ${NEOBEAT_UI_SOURCES})
    target_compile_definitions (NeoBeatWalk PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries (NeoBeatWalk PRIVATE neobeat_tabfx NeoBeatGlass juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags)
    # Preset Design from the command line: a folder and a vibe in, candidates played and measured (step 9)
    juce_add_console_app (NeoBeatDesign PRODUCT_NAME "NeoBeatDesign")
    target_sources (NeoBeatDesign PRIVATE tools/DesignPresets.cpp Source/plugin/PluginProcessor.cpp Source/plugin/PresetDesigner.cpp Source/plugin/PluginEditor.cpp ${NEOBEAT_UI_SOURCES})
    target_compile_definitions (NeoBeatDesign PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries (NeoBeatDesign PRIVATE neobeat_tabfx NeoBeatGlass juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags)
endif()

# every target here waits for the shared-code check
get_property (_neobeat_targets DIRECTORY PROPERTY BUILDSYSTEM_TARGETS)
foreach (t IN LISTS _neobeat_targets)
    get_target_property (_neobeat_type ${t} TYPE)
    if (NOT t STREQUAL "check_shared" AND NOT _neobeat_type STREQUAL "INTERFACE_LIBRARY")
        add_dependencies (${t} check_shared)
    endif()
endforeach()
