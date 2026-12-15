set(LIVE "${CMAKE_CURRENT_LIST_DIR}/../../passport_connectivity/main")
set(SUITE "${CMAKE_CURRENT_LIST_DIR}/../../passport_suite/main")
if(PASSPORT_APPS_ONLY_ATTRACTIONS)
  set(LIVE_AUDIO "audio_pipe_stub.cpp")
  set(UI_FONT "${SUITE}/ui_font_attractions.cpp")
else()
  set(LIVE_AUDIO "${LIVE}/audio_pipe.cpp")
  set(UI_FONT "${SUITE}/ui_font.cpp")
endif()
idf_component_register(SRCS "board.cpp" "codec_memory.cpp" "${LIVE}/main.cpp" "${LIVE}/live_services.cpp" "${LIVE_AUDIO}" "${LIVE}/ble_dictation.cpp" "${LIVE}/ppp_link.cpp" "${SUITE}/suite.cpp" "${SUITE}/domain.cpp" "${SUITE}/settings.cpp" "${SUITE}/ui.cpp" "${UI_FONT}" "${SUITE}/status_font.cpp" "${SUITE}/lunar.cpp"
 INCLUDE_DIRS "." "${LIVE}" "${SUITE}"
 PRIV_REQUIRES esp_partition esp_app_format tcp_transport esp-tls
 REQUIRES suite_lvgl esp_wifi esp_event esp_netif nvs_flash mbedtls esp_timer esp_http_server esp_http_client bt espressif__cjson espressif__esp_audio_codec espressif__esp_codec_dev espressif__esp-dsp espressif__esp-sr esp_partition esp_driver_usb_serial_jtag esp_driver_uart esp_driver_i2s esp_driver_i2c esp_driver_spi esp_adc esp_lcd esp_driver_gpio esp_driver_ledc)
target_compile_features(${COMPONENT_LIB} PUBLIC cxx_std_20)
target_sources(${COMPONENT_LIB} PRIVATE "${LIVE}/menu_service.cpp")
target_add_binary_data(${COMPONENT_LIB} "${CMAKE_CURRENT_LIST_DIR}/../../../scripts/passport_menu.js" TEXT)
target_sources(${COMPONENT_LIB} PRIVATE "tool_tasks.cpp" "wifi_portal.cpp" "native_services.cpp" "macro_services.cpp" "crash_trace.cpp" "nothrow_alloc.cpp" "pcm_playback.cpp" "ble_companion.cpp" "ble_slides.cpp" "${SUITE}/home_ui.cpp" "${SUITE}/status_bar.cpp" "${SUITE}/identity.cpp" "${SUITE}/contact_banner.c")
target_link_libraries(${COMPONENT_LIB} INTERFACE "-Wl,--wrap=esp_panic_handler")
# codec_memory.cpp replaces esp_audio_codec's weak allocators; nothing else references it, so pull it in.
target_link_libraries(${COMPONENT_LIB} INTERFACE "-Wl,-u,media_lib_module_malloc")
target_compile_options(${COMPONENT_LIB} PRIVATE -Wall -Wextra -Werror)
# The pages' drawing code, like LVGL itself (suite_lvgl), is built for speed.
set_source_files_properties("${SUITE}/ui.cpp" "${SUITE}/home_ui.cpp" "${SUITE}/status_bar.cpp" PROPERTIES COMPILE_OPTIONS "-O2;-Wno-format-truncation")  # -O2 sees more snprintf cuts; they are meant
# Compile-time app selection: build_passport_suite.sh passes these from -D flags.
# Default keeps the full catalogue; attractions is the first app installed on its own.
if(NOT DEFINED PASSPORT_APP_ATTRACTIONS)
  set(PASSPORT_APP_ATTRACTIONS 1)
endif()
if(NOT DEFINED PASSPORT_APPS_ONLY_ATTRACTIONS)
  set(PASSPORT_APPS_ONLY_ATTRACTIONS 0)
endif()
target_compile_definitions(${COMPONENT_LIB} PRIVATE PASSPORT_DEVICE=1
  PASSPORT_APP_ATTRACTIONS=${PASSPORT_APP_ATTRACTIONS}
  PASSPORT_APPS_ONLY_ATTRACTIONS=${PASSPORT_APPS_ONLY_ATTRACTIONS})
target_add_binary_data(${COMPONENT_LIB} "${SUITE}/contact_banner.rgb565" BINARY)
# The fixed-point echo loop must share one C3 core with Opus in real time.
set_source_files_properties("${LIVE}/audio_pipe.cpp" PROPERTIES COMPILE_OPTIONS "-O2")
