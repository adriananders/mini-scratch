# Native Steam Deck (SteamOS 3.x / Arch Linux x86_64) GUI + Low-Latency Audio Toolchain
# - Runs natively inside SteamOS Gaming Mode (Gamescope XWayland @ 1280x800) & Desktop Mode (KDE)
# - Uses ALSA / PipeWire-ALSA (JUCE_ALSA=1) + USB RawMIDI/Sequencer + static hidapi-hidraw
# - Zero root / steamos-readonly bypass needed: installs cleanly into ~/.local/share/MiniScratch

add_compile_definitions(
    JUCE_ALSA=1
    JUCE_JACK=0
    JUCE_USE_XRANDR=1
    JUCE_USE_XINERAMA=1
    JUCE_USE_XSHM=1
    JUCE_USE_XCURSOR=1
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
)

if(MINISCRATCH_STEAMDECK)
    add_compile_definitions(MINISCRATCH_STEAMDECK=1)
endif()

# AMD Zen 2 (Van Gogh APU, x86-64-v2/v3 safe) or Raspberry Pi 64-bit ARMv8-A Release optimization
if(CMAKE_SYSTEM_PROCESSOR MATCHES "x86_64|AMD64")
    add_compile_options($<$<CONFIG:Release>:-O3> $<$<CONFIG:Release>:-msse4.2>)
elseif(CMAKE_SYSTEM_PROCESSOR MATCHES "aarch64|arm64")
    add_compile_options($<$<CONFIG:Release>:-O3>)
endif()

# Keep runtime shared-library dependencies minimal for stock SteamOS 3.5/3.6/3.7+ images
add_link_options(-Wl,--as-needed)
