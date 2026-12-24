#pragma once
enum { SNTP_SYNC_STATUS_RESET, SNTP_SYNC_STATUS_COMPLETED }; inline int gSntp = 0;
inline void sntp_set_sync_status(int v) { gSntp = v; } inline int sntp_get_sync_status() { return gSntp; } inline void configTzTime(const char*, const char*, const char*, const char*) {}
