#ifndef SHOWDUINO_STORAGE_TYPES_H
#define SHOWDUINO_STORAGE_TYPES_H

#include <Arduino.h>
#include "StorageConfig.h"

enum class LogLevel : uint8_t {
  Debug = 0,
  Info,
  Event,
  Warning,
  Error,
  Critical
};

enum class LogCategory : uint8_t {
  System = 0,
  Storage,
  Communication,
  Device,
  Show,
  Cue,
  UserAction,
  WarningCat,
  Emergency,
  Crash,
  Update
};

enum class SaveLogMode : uint8_t {
  Off = 0,
  ErrorsOnly,
  ShowEvents,
  Normal,
  Detailed,
  DebugMode
};

enum class CommsLogMode : uint8_t {
  CommandsOnly = 0,
  CommandsAndAcks,
  ErrorsOnly,
  FullPacketDebug
};

enum class SaveUiState : uint8_t {
  Saved = 0,
  Saving,
  Unsaved,
  SaveError
};

enum class StorageBootStage : uint8_t {
  Idle = 0,
  InitSpi,
  MountCard,
  DetectCard,
  ReadSize,
  FreeSpace,
  ValidateFolders,
  CreateFolders,
  ValidateConfig,
  RecoverWrites,
  LoadDirectorConfig,
  LoadAssetManifest,
  LoadDevices,
  LoadShowIndex,
  StartLogging,
  Ready,
  RecoveryMode,
  Failed
};

struct StorageStatus {
  bool mounted;
  bool writable;
  bool folderStructureValid;
  bool recoveryRequired;
  bool lowSpace;
  bool criticalSpace;
  bool loggingEnabled;
  bool recoveryMode;

  uint64_t totalBytes;
  uint64_t usedBytes;
  uint64_t freeBytes;

  uint32_t fileCount;
  uint32_t logFileCount;

  char cardType[16];
  char lastError[128];
  char activeSystemLog[STORAGE_MAX_PATH_LEN];
  char bootMessage[96];
  StorageBootStage stage;
  SaveUiState saveState;
  SaveLogMode saveLogMode;
  CommsLogMode commsLogMode;
  unsigned long lastSuccessfulSaveMs;
};

/*
 * Settings ownership (single owner per setting; other devices display the
 * owner's reported value, never mirror it):
 *  - Director owns everything in this struct, stored on the Director SD
 *    card at /showduino/system/director.json. Only the Director writes it.
 *  - P4 owns show/emergency/node/system-audio settings (incl. system
 *    volume in P4 NVS). There is deliberately NO Director volume copy.
 *  - Comms owns its Wi-Fi/OTA state in its own NVS.
 *  - Emergency clear has no PIN: the control is the two-stage Director
 *    confirmation arbitrated by the P4 latch. Do not re-add a PIN flag
 *    unless a real PIN system is built with it.
 * Removed 2026-12-29 (persisted but never consumed): volume, directorName,
 * lastPage, autoConnect, logLevel, emergencyResetRequiresPin,
 * maxLogAgeDays, maxLogStorageMb, confirmBeforeStart/Stop,
 * autoOpenLiveAfterLoad. Old director.json files still load: unknown keys
 * are ignored and dead keys drop on the next save.
 */
struct DirectorConfig {
  uint16_t schemaVersion;
  char directorId[24];
  uint8_t brightness;
  char lastShow[64];
  bool autoSave;
  uint16_t saveIntervalSeconds;
  uint8_t screenTimeoutMinutes;
  SaveLogMode saveLogMode;
  CommsLogMode commsLogMode;
  bool ambientLedsEnabled;
  uint8_t ambientBrightness;
  uint8_t uiAnimationMode;      /* 0=off 1=reduced 2=on */
};

struct ShowDefinition {
  uint16_t schemaVersion;
  char id[64];
  char name[64];
  char description[128];
  char author[48];
  char version[16];
  uint32_t durationSeconds;
  uint16_t cueCount;
  char created[32];
  char modified[32];
  uint16_t startCue;
  bool stageControllerRequired;
};

struct DeviceRecord {
  char id[32];
  char name[48];
  char type[32];
  char mac[24];
  uint16_t protocolVersion;
  bool paired;
  bool trusted;
  char lastSeen[32];
  char firmware[16];
  char capabilities[96];
};

typedef void (*StorageStatusCallback)(const StorageStatus &status);

#endif
