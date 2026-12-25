# Pocket Sensei main component: reuses the shared sources from ../../firmware/src
# in place (compiled with ESPHUB_APP=1). The Arduino/PlatformIO build in
# ../../firmware is untouched and keeps using the same files.
set(POCKET_SENSEI_SRC "${CMAKE_CURRENT_LIST_DIR}/../../firmware/src")

idf_component_register(
  SRCS "app_main.cpp"
       "${POCKET_SENSEI_SRC}/main.cpp"
       "${POCKET_SENSEI_SRC}/face.cpp"
       "${POCKET_SENSEI_SRC}/focus.cpp"
       "${POCKET_SENSEI_SRC}/pixel_canvas.cpp"
       "${POCKET_SENSEI_SRC}/desk_ui.cpp"
       "${POCKET_SENSEI_SRC}/reminders.cpp"
       "${POCKET_SENSEI_SRC}/camera_stream.cpp"
       "${POCKET_SENSEI_SRC}/net_worker.cpp"
       "${POCKET_SENSEI_SRC}/serial_out.cpp"
  INCLUDE_DIRS "."
  PRIV_INCLUDE_DIRS "${POCKET_SENSEI_SRC}"
  REQUIRES espressif__arduino-esp32 eh_agent
  # WiFi.h pulls in esp_wifi.h and network_provisioning/manager.h; arduino-esp32
  # keeps those components in its private requirements, so they are not passed
  # through to components that include WiFi.h.
  PRIV_REQUIRES u8g2 bblanchon__arduinojson esp_wifi nvs_flash espressif__network_provisioning
)

# ESPHUB_APP selects the EspHub code paths in the shared sources.
# POCKET_SENSEI_VERSION comes from version.txt (PROJECT_VER) and is what /api/status reports.
target_compile_definitions(${COMPONENT_LIB} PRIVATE
  ESPHUB_APP=1
  POCKET_SENSEI_VERSION="${PROJECT_VER}"
)
