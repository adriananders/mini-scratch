# iOS / iPadOS Universal App + AUv3 configuration (Local Xcode build & device deploy)
if(NOT CMAKE_OSX_DEPLOYMENT_TARGET)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "15.5" CACHE STRING "Minimum iOS deployment target")
endif()

function(miniscratch_configure_ios_target target_name)
    # Apply standard Xcode signing properties; users pick their Personal Team in Xcode
    # or pass -DMINISCRATCH_IOS_TEAM_ID=XXXXXXXXXX to CMake.
    set(_ios_targets "${target_name}_Standalone" "${target_name}_AUv3")
    foreach(_t IN LISTS _ios_targets)
        if(TARGET ${_t})
            set_target_properties(${_t} PROPERTIES
                XCODE_ATTRIBUTE_TARGETED_DEVICE_FAMILY "1,2" # iPhone + iPad Universal
                XCODE_ATTRIBUTE_CODE_SIGN_STYLE "Automatic"
                XCODE_ATTRIBUTE_SUPPORTS_MACCATALYST "NO"
                XCODE_ATTRIBUTE_ENABLE_BITCODE "NO"
                XCODE_ATTRIBUTE_IPHONEOS_DEPLOYMENT_TARGET "${CMAKE_OSX_DEPLOYMENT_TARGET}"
            )
            if(DEFINED MINISCRATCH_IOS_TEAM_ID AND NOT "${MINISCRATCH_IOS_TEAM_ID}" STREQUAL "")
                set_target_properties(${_t} PROPERTIES
                    XCODE_ATTRIBUTE_DEVELOPMENT_TEAM "${MINISCRATCH_IOS_TEAM_ID}"
                )
            endif()
        endif()
    endforeach()
endfunction()
