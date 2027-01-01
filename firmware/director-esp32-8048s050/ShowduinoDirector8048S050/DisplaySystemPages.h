#ifndef SHOWDUINO_DISPLAY_SYSTEM_PAGES_H
#define SHOWDUINO_DISPLAY_SYSTEM_PAGES_H

#include "DisplayTypes.h"

/**
 * Copy + actions for full-screen system pages.
 * Visual language matches DirectorUnlockScreen / ShowduinoOsUi.
 * Commands are unchanged from the previous BMP-region map.
 */
struct SystemPageAction {
  const char *command;
  const char *label;
  bool danger;
};

struct SystemPageSpec {
  const char *kicker;
  const char *title;
  const char *subtitle;
  const char *body;
  const SystemPageAction *actions;
  uint8_t actionCount;
  bool dangerAccent;
};

inline const SystemPageSpec *displaySystemPageSpec(DisplayPageId id) {
  static const SystemPageAction kLinkActions[] = {
    {"UI:NET:RETRY", "RETRY LINK", false},
    {"SCREEN:DESKTOP", "HOME", false},
  };
  static const SystemPageAction kNoSdActions[] = {
    {"STORAGE:REPAIR", "REPAIR STORAGE", false},
    {"UI:SYSTEM:REBOOT", "REBOOT", true},
  };
  static const SystemPageAction kRebootActions[] = {
    {"SCREEN:DESKTOP", "HOME", false},
  };
  static const SystemPageAction kBackupActions[] = {
    {"STORAGE:BACKUP", "BACKUP NOW", false},
    {"SCREEN:DESKTOP", "HOME", false},
  };
  static const SystemPageAction kCompleteActions[] = {
    {"UI:COMPLETE:RUN", "RUN AGAIN", false},
    {"UI:COMPLETE:MENU", "RETURN HOME", false},
  };

  static const SystemPageSpec kLinkLost = {
    "///  COMMUNICATIONS",
    "SHOWDUINO CONNECTION LOST",
    "COMMS LINK DOWN",
    "The Director is not receiving the Communications S3 or P4 Show Engine. Physical outputs stay as last commanded by the P4. Reconnecting automatically. Use RETRY LINK if the fabric does not return.",
    kLinkActions, 2, true
  };
  static const SystemPageSpec kNoSd = {
    "///  STORAGE",
    "NO SD CARD",
    "LIBRARY UNAVAILABLE",
    "Production packages live on the Director SD card. Insert a card or repair the storage layout.",
    kNoSdActions, 2, true
  };
  static const SystemPageSpec kReboot = {
    "///  DIRECTOR SYSTEM",
    "SYSTEM REBOOT",
    "RESTARTING",
    "The Director is restarting. Stage keeps its last safe state. This panel does not command show playback.",
    kRebootActions, 1, false
  };
  static const SystemPageSpec kBackup = {
    "///  STORAGE",
    "BACKUP",
    "DIRECTOR ARCHIVE",
    "Create a local backup of Director storage. This does not copy Stage runtime state.",
    kBackupActions, 2, false
  };
  static const SystemPageSpec kComplete = {
    "///  PRODUCTION",
    "SHOW COMPLETE",
    "STAGE REPORTS FINISHED",
    "Playback finished on Stage. The production remains loaded. Run again or return home.",
    kCompleteActions, 2, false
  };

  switch (id) {
    case PAGE_CONNECTION_LOST: return &kLinkLost;
    case PAGE_NO_SD: return &kNoSd;
    case PAGE_REBOOT: return &kReboot;
    case PAGE_BACKUP: return &kBackup;
    case PAGE_COMPLETE: return &kComplete;
    default: return nullptr;
  }
}

#endif
