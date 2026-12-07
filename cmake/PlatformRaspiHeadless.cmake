# Linux / Raspberry Pi Headless configuration (Zero X11 / Wayland / GUI)
add_compile_definitions(
    JUCE_ALSA=1
    JUCE_JACK=0
    JUCE_USE_XRANDR=0
    JUCE_USE_XINERAMA=0
    JUCE_USE_XSHM=0
    JUCE_USE_XCURSOR=0
)

# ARM Cortex-A53/A72/A76 Raspberry Pi NEON & fast math optimization in Release builds
if(CMAKE_SYSTEM_PROCESSOR MATCHES "aarch64|arm64")
    add_compile_options($<$<CONFIG:Release>:-O3>)
elseif(CMAKE_SYSTEM_PROCESSOR MATCHES "^arm")
    add_compile_options($<$<CONFIG:Release>:-O3> $<$<CONFIG:Release>:-mfpu=neon>)
endif()
