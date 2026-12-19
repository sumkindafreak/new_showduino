#pragma once
#include <Arduino.h>
// Optional, read-only outbound cloud client. The worker never touches the UART.
void hauntSyncBegin();
void hauntSyncLoop();
bool hauntSyncUsbCommand(const String &line);
