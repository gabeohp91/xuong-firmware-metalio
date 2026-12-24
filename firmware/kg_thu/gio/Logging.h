#pragma once
#define LOG_INF(t, ...) (printf("    [%s] ", t), printf(__VA_ARGS__), printf("\n"))
#define LOG_ERR LOG_INF
