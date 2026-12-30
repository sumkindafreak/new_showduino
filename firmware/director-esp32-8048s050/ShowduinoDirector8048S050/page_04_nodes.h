#ifndef PAGE_04_NODES_H
#define PAGE_04_NODES_H

#include <lvgl.h>
#include <stdint.h>
#include <stdbool.h>
#include "../../../protocol/showduino_lamp_director_desk.h"
#include "../../../protocol/showduino_emergency_director_desk.h"

/**
 * Page 04 - Nodes
 *
 * Fabric inventory. Touch a role card to expand a settings sheet for that
 * node. Planned specialist roles stay visible when absent. Live Audio / Lamp
 * / Pixel state comes from P4 wire reports. The Director only displays and
 * submits operator requests.
 */

#ifdef __cplusplus
extern "C" {
#endif

#define PAGE04_CMD_BACK            "PAGE04:BACK"
#define PAGE04_CMD_CLOSE           "PAGE04:CLOSE"
#define PAGE04_CMD_AUDIO           "PAGE04:AUDIO"
#define PAGE04_CMD_LAMP            "PAGE04:LAMP"
#define PAGE04_CMD_STATUS          "PAGE04:STATUS"
#define PAGE04_CMD_AUDIO_TEST      "PAGE04:AUDIO:TEST"
#define PAGE04_CMD_AUDIO_STOP      "PAGE04:AUDIO:STOP"
#define PAGE04_CMD_LAMP_IGNITE     "PAGE04:LAMP:IGNITE"
#define PAGE04_CMD_LAMP_EXTINGUISH "PAGE04:LAMP:EXTINGUISH"
#define PAGE04_CMD_LAMP_FLARE      "PAGE04:LAMP:FLARE"
#define PAGE04_CMD_LAMP_STATUS     "PAGE04:LAMP:STATUS"
#define PAGE04_CMD_MOSFET_OPEN     "PAGE04:MOSFET:OPEN"
#define PAGE04_CMD_MOSFET_ALL_OFF  "PAGE04:MOSFET:ALL:OFF"
#define PAGE04_CMD_MOSFET_STATUS   "PAGE04:MOSFET:STATUS"
#define PAGE04_CMD_MOSFET_IDENTIFY "PAGE04:MOSFET:IDENTIFY"
#define PAGE04_CMD_EMERGENCY       "PAGE04:EMERGENCY"
#define PAGE04_CMD_EMERGENCY_STATUS "PAGE04:EMERGENCY:STATUS"
#define PAGE04_CMD_PAIR_SETUP       "PAGE04:PAIR:SETUP"
#define PAGE04_CMD_PAIR_ADOPT_ALL   "PAGE04:PAIR:ADOPT_ALL"
#define PAGE04_CMD_PAIR_IDENTIFY    "PAGE04:PAIR:IDENTIFY"

typedef enum Page04Role {
  PAGE04_ROLE_AUDIO = 0,
  PAGE04_ROLE_LAMP,
  PAGE04_ROLE_MOSFET,
  PAGE04_ROLE_NEOPIXEL,
  PAGE04_ROLE_DMX,
  PAGE04_ROLE_STAGE,
  PAGE04_ROLE_COUNT
} Page04Role;

typedef void (*page04_command_fn)(const char *command);

void page_04_nodes_create(lv_obj_t *parent, page04_command_fn command_cb);
void page_04_nodes_destroy(void);
bool page_04_nodes_is_active(void);
void page_04_nodes_apply_theme(void);

void page_04_nodes_set_summary(const char *text);
void page_04_nodes_set_card(Page04Role role, bool present,
                            const char *status, const char *detail,
                            uint32_t status_color);
void page_04_nodes_set_lock(bool emergency);
void page_04_nodes_close_sheet(void);
bool page_04_nodes_sheet_open(void);
void page_04_nodes_set_lamp_sheet(const ShowduinoLampDirectorSheet *model);
void page_04_nodes_set_emergency_sheet(const ShowduinoEmergencyDirectorSheet *model);
void page_04_nodes_set_emergency_strip(const char *text, uint32_t color, bool fault);
/* Paired-system Stage 1: plain unknown-sender / Setup Mode status. */
void page_04_nodes_set_pair_status(const char *text, uint32_t color);

#ifdef __cplusplus
}
#endif

#endif
