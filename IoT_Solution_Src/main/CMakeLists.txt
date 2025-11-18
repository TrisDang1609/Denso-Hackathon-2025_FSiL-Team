idf_component_register(
    SRCS "keyboard_handler.c" "cdc_acm_vcp_example_main.cpp" "spiffs_storage.cpp" "csv_handler.cpp"
    INCLUDE_DIRS "."
    PRIV_REQUIRES usb spiffs esp_tinyusb
    )
