#ifndef SHOWDUINO_AUDIO_COMMAND_H
#define SHOWDUINO_AUDIO_COMMAND_H

#include <Arduino.h>
#include "../../../protocol/showduino_audio_node.h"

void audioCommandBegin(uint8_t volume);
/* commandAccepted (optional) reports whether the command was actually
 * applied — gate rejections and silent no-ops set it false so the EXEC
 * receipt can tell the truth after execution (audit N-11). */
void audioCommandApply(const char *command, uint32_t sequence, ShowduinoCmdOrigin origin,
                       bool *assetStarted = nullptr, bool *commandAccepted = nullptr);
void audioCommandApply(const char *command, uint32_t sequence, bool fromShow);
void audioCommandLocalTestToggle();
void audioCommandLocalStop();
void audioCommandLocalPrev();
void audioCommandLocalNext();
void audioCommandNudgeVolume(int delta);
void audioCommandAnnounce();
void audioCommandService();
uint8_t audioCommandVolume();
bool audioCommandDucking();
uint32_t audioCommandLastStartLatencyMs();

#endif
