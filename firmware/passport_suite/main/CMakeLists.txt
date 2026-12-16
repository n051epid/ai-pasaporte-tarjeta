idf_component_register(SRCS "suite.cpp" "domain.cpp" "ui.cpp" "home_ui.cpp" "status_bar.cpp" "ui_font.cpp" "status_font.cpp" "lunar.cpp" "settings.cpp" "identity.cpp" "ble_model.cpp" "sim_main.cpp" "contact_banner.c"
  INCLUDE_DIRS "." REQUIRES suite_lvgl esp_partition esp_wifi esp_event esp_netif nvs_flash mbedtls esp_timer)
target_compile_features(${COMPONENT_LIB} PUBLIC cxx_std_20)
if(NOT DEFINED PASSPORT_APP_MASK)
  set(PASSPORT_APP_MASK 0xFFFFFFFFFFFFFFFF)
endif()
if(NOT DEFINED PASSPORT_APPS_ONLY_ATTRACTIONS)
  set(PASSPORT_APPS_ONLY_ATTRACTIONS 0)
endif()
foreach(_v PASSPORT_LITE_FONT PASSPORT_STUB_AUDIO PASSPORT_NO_WALKIE PASSPORT_SINGLE_PAGE)
  if(NOT DEFINED ${_v})
    set(${_v} ${PASSPORT_APPS_ONLY_ATTRACTIONS})
  endif()
endforeach()
target_compile_definitions(${COMPONENT_LIB} PRIVATE
  PASSPORT_APP_MASK=${PASSPORT_APP_MASK}
  PASSPORT_LITE_FONT=${PASSPORT_LITE_FONT}
  PASSPORT_STUB_AUDIO=${PASSPORT_STUB_AUDIO}
  PASSPORT_NO_WALKIE=${PASSPORT_NO_WALKIE}
  PASSPORT_SINGLE_PAGE=${PASSPORT_SINGLE_PAGE}
  PASSPORT_APPS_ONLY_ATTRACTIONS=${PASSPORT_APPS_ONLY_ATTRACTIONS})
target_compile_options(${COMPONENT_LIB} PRIVATE -Wall -Wextra -Werror)
target_add_binary_data(${COMPONENT_LIB} "${CMAKE_CURRENT_LIST_DIR}/contact_banner.rgb565" BINARY)
# SIM_ENGLISH=1 scripts/build_passport_suite.sh: the simulator runs in English and logs text left in Chinese.
if(PASSPORT_SIM_ENGLISH)
  target_compile_definitions(${COMPONENT_LIB} PRIVATE PASSPORT_SIM_ENGLISH=1)
endif()
