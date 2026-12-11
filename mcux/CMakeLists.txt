if(CONFIG_HID_RP)
    include(FetchContent)
    FetchContent_Declare      (hid-rp SOURCE_DIR "${CMAKE_CURRENT_LIST_DIR}/..")
    FetchContent_MakeAvailable(hid-rp)

    # make the library available to the application
    target_link_libraries(${MCUX_SDK_PROJECT_NAME} PRIVATE hid-rp)
endif()
