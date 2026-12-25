// PC 화면 그리기(env:render)용 최소 Arduino 흉내. LovyanGFX의 arduino_default 플랫폼과 src/display가 부르는 것만.
// 핀은 아무 일도 안 하고, 시각은 시험이 정함 (stub_ms)
#pragma once
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define memcpy_P memcpy
#define memcmp_P memcmp

#define HIGH 1
#define LOW 0
#define INPUT 0
#define OUTPUT 1
#define INPUT_PULLUP 2
#define MSBFIRST 1

extern uint32_t stub_ms;
// LovyanGFX의 .c 파일도 포함하므로 C에서도 되는 꼴로
static inline unsigned long millis(void) { return stub_ms; }
static inline unsigned long micros(void) { return stub_ms * 1000ul; }
static inline void delay(unsigned long ms) { (void)ms; }
static inline void delayMicroseconds(unsigned int us) { (void)us; }
static inline void pinMode(int pin, int mode) { (void)pin; (void)mode; }
static inline void digitalWrite(int pin, int v) { (void)pin; (void)v; }
static inline void yield(void) {}
static inline int digitalRead(int pin) { (void)pin; return 0; }
