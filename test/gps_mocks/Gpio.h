#pragma once
#include <ctype.h>
#include "../mocks/Arduino.h"
#ifndef HIGH
#define HIGH 1
#define LOW 0
#define OUTPUT 1
#endif
inline void pinMode(int,int) {}
inline void digitalWrite(int,int) {}
inline int digitalRead(int) { return LOW; }
inline void yield() { delay(1); }
