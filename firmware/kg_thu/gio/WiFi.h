#pragma once
#define WL_CONNECTED 3
struct W { int status() { return WL_CONNECTED; } }; inline W WiFi;
