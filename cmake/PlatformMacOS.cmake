# macOS platform configuration (Standalone + VST3 + AU)
if(NOT CMAKE_OSX_DEPLOYMENT_TARGET)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "13.0" CACHE STRING "Minimum macOS deployment target")
endif()

# Allow local ad-hoc signing for easy dev testing; production signing overrides via .env
set(CMAKE_XCODE_ATTRIBUTE_CODE_SIGNING_ALLOWED YES)
