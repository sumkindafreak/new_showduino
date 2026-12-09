#ifndef SHOWDUINO_S3_COMMS_BOARD_CONFIG_H
#define SHOWDUINO_S3_COMMS_BOARD_CONFIG_H

#include <Arduino.h>
#include "../../../protocol/showduino_log.h"
#include "../../../protocol/showduino_protocol_version.h"
#include "../../../protocol/showduino_desk_packet.h"
#include "../../../protocol/showduino_node_packet.h"
#include "../../../protocol/showduino_validation.h"
#include "../../../protocol/showduino_web_tunnel.h"
#include "../../../protocol/showduino_version.h"
#include "../../../protocol/showduino_radio.h"
#include "../../../protocol/showduino_gateway_wire.h"

/*
 * Showduino ESP32-S3 Comms Controller
 *
 * Target: standard ESP32-S3 Dev Module (Arduino: ESP32S3 Dev Module).
 * Do not assume SuperMini, XIAO, Waveshare S3, or other vendor boards.
 *
 * Current product path:
 *   Director ESP32-S3 --ESP-NOW--> this board --UART--> ESP32-P4 Stage Engine
 *
 * Hardware: ESP32-S3-DevKitC-1 style with OPI PSRAM (N8R8 / 8 MB PSRAM).
 * Arduino: PSRAM = OPI PSRAM. Do not compile with PSRAM disabled.
 *
 * This board is a communications processor only. It must not become the
 * Stage Engine. It must not host show state, audio, pixels, SD, or plugins.
 * It may serve the browser WebUI from PROGMEM and proxy /api GETs to the P4.
 *
 * FUTURE / RESERVED / NOT IMPLEMENTED on this firmware:
 *   - Bluetooth LE
 *   - Bluetooth Classic
 *   - Ethernet / E1.31
 *   - OTA for any component other than this Comms Controller
 * Comms self-OTA (Phase 2A) writes the inactive OTA slot only.
 * SoftAP WebUI + UART web tunnel + optional venue STA gateway ARE implemented.
 * System-wide OTA does not exist. Do not initialise Bluetooth libraries here.
 */

/* Once a version has been physically installed or accepted as a distributed
 * build, never replace that same version string with a different binary.
 * 0.5.2 remains the prior embedded-Studio build; browser-control hardening
 * is 0.5.3. */
#define SHOWDUINO_COMMS_FIRMWARE_VERSION "0.5.7"

#ifndef SHOWDUINO_OTA_TEST_FAIL_HEALTH
#define SHOWDUINO_OTA_TEST_FAIL_HEALTH 0
#endif
#ifndef SHOWDUINO_OTA_ALLOW_FORCE
#define SHOWDUINO_OTA_ALLOW_FORCE 0
#endif

#ifndef SHOWDUINO_WEBUI_ENABLED
#define SHOWDUINO_WEBUI_ENABLED 1
#endif
#define SHOWDUINO_WEBUI_AP_SSID "Showduino"
#define SHOWDUINO_WEBUI_MDNS "showduino"

/* Venue credentials live in LocalSecrets.h (gitignored). Bench default only
 * applies when that file is absent â€” change before any public venue. */
#if __has_include("LocalSecrets.h")
#include "LocalSecrets.h"
#endif
#ifndef SHOWDUINO_WEBUI_AP_PASSWORD
#define SHOWDUINO_WEBUI_AP_PASSWORD "showduino"
#endif
#ifndef SHOWDUINO_WEBUI_ALLOW_EMERGENCY_CLEAR
#define SHOWDUINO_WEBUI_ALLOW_EMERGENCY_CLEAR 1
#endif
/* SHOWDUINO_WEBUI_CONTROL_TOKEN â€” optional; define in LocalSecrets.h */
#define USB_DEBUG_BAUD 115200

#define SHOWDUINO_COMMS_UART_BAUD      115200
#define SHOWDUINO_COMMS_UART_CONFIG    SERIAL_8N1
#define SHOWDUINO_COMMS_UART_RX_BUFFER 32768
/* SUS-10: LINE_MAX (180) is deliberately below the P4's CMD_MAX (240)
   and far above the 63-char wire-command cap enforced by the .shdo
   compiler (SHDO_COMMAND_TOO_LONG) — no legitimate command can be
   clipped by either limit. Over-long lines are dropped and counted
   (CommsUart.cpp sDropped), never truncated or overflowed. */
#define SHOWDUINO_COMMS_LINE_MAX       180
#define SHOWDUINO_COMMS_LINK_TIMEOUT_MS 8000UL
#define SHOWDUINO_COMMS_PING_TIMEOUT_MS 2000UL

/*
 * Dedicated P4 UART on UART1 â€” not UART0, not native USB.
 *
 * Selected pins (ESP32-S3 DevKitC-1 / WROOM-1 header convention):
 *   RX = GPIO18   (this board receives P4 TX)
 *   TX = GPIO17   (this board transmits to P4 RX)
 *
 * Why these GPIOs are safe on a standard ESP32-S3 Dev Module:
 *   - Espressif UART1 example default is TX=17 / RX=18.
 *   - Broken out on DevKitC-1 style headers.
 *   - Not GPIO19/20 (USB D-/D+). Native USB CDC stays available.
 *   - Not GPIO43/44 (U0TXD/U0RXD). UART0 debug/programming is untouched.
 *   - Not strapping pins GPIO0, GPIO3, GPIO45, GPIO46.
 *   - Not typical WROOM-1 flash/PSRAM balls GPIO26â€“37.
 *   - Not JTAG MTDI/MTCK/MTMS/MTDO (GPIO39â€“42) as a required debug path.
 *
 * Do not assume these numbers match the P4. They do not.
 * P4 remains RX=GPIO4 TX=GPIO5.
 *
 * Physical wiring:
 *   S3 GPIO17 TX  ->  P4 GPIO4 RX
 *   S3 GPIO18 RX  <-  P4 GPIO5 TX
 *   S3 GND        --  P4 GND
 */
#ifndef SHOWDUINO_COMMS_UART_RX_PIN
#define SHOWDUINO_COMMS_UART_RX_PIN    18
#endif
#ifndef SHOWDUINO_COMMS_UART_TX_PIN
#define SHOWDUINO_COMMS_UART_TX_PIN    17
#endif

#include "../../../protocol/showduino_radio.h"

/*
 * Onboard addressable RGB â€” COMMS STATUS only.
 *
 * Current Showduino Comms S3 is ESP32-S3-DevKitC-1 v1.0 style hardware:
 *   RGB on GPIO48 (WS2812).
 * Espressif DevKitC-1 v1.1 moved the same LED to GPIO38.
 * Keep the pin here so the status service does not hard-code 48.
 *
 * This LED is not a show effect, not production-owned, and not the
 * future Show Pixel Engine.
 */
#ifndef SHOWDUINO_COMMS_RGB_PIN
#define SHOWDUINO_COMMS_RGB_PIN 48
#endif
#ifndef SHOWDUINO_COMMS_RGB_COUNT
#define SHOWDUINO_COMMS_RGB_COUNT 1
#endif
#ifndef SHOWDUINO_COMMS_RGB_BRIGHTNESS
#define SHOWDUINO_COMMS_RGB_BRIGHTNESS 200                                                                   
#endif
#ifndef SHOWDUINO_COMMS_RGB_GRACE_MS
#define SHOWDUINO_COMMS_RGB_GRACE_MS 2500UL
#endif
#ifndef SHOWDUINO_COMMS_RGB_SYNC_MS
#define SHOWDUINO_COMMS_RGB_SYNC_MS 1500UL
#endif

#endif /* SHOWDUINO_S3_COMMS_BOARD_CONFIG_H */
