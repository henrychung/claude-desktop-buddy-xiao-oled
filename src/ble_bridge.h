#pragma once
#include <stddef.h>
#include <stdint.h>

// Nordic UART Service over an encrypted, bonded BLE link.

void bleInit(const char* deviceName);
bool bleConnected();
bool bleSecure();

// Six-digit pairing code to show, or -1 when not pairing.
int32_t blePasskey();

// Forget every paired computer.
void bleClearBonds();

// Next received byte, or -1.
int bleRead();

// Returns false if nobody is connected.
bool bleWrite(const char* data, size_t len);
