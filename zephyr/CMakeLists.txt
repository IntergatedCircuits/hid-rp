if(CONFIG_HID_RP)
    include(FetchContent)
    FetchContent_Declare      (hid-rp SOURCE_DIR "${CMAKE_CURRENT_LIST_DIR}/..")
    FetchContent_MakeAvailable(hid-rp)

    # make the library available to the application and every Zephyr library
    zephyr_link_libraries(hid-rp)
endif()
