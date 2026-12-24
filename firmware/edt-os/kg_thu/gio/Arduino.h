#pragma once
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
extern unsigned long gMs; inline unsigned long millis() { return gMs; } void delay(unsigned long ms);
extern "C" int setenv(const char*, const char*, int); inline void tzset_() { _tzset(); }
#define tzset _tzset
