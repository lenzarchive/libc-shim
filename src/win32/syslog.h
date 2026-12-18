#pragma once
#include <stdarg.h>
#define LOG_EMERG 0
#define LOG_ALERT 1
#define LOG_CRIT 2
#define LOG_ERR 3
#define LOG_WARNING 4
#define LOG_NOTICE 5
#define LOG_INFO 6
#define LOG_DEBUG 7
#define LOG_PID 1
#define LOG_CONS 2
#define LOG_NDELAY 8
#define LOG_USER 8
static inline void openlog(const char* i, int o, int f) {}
static inline void closelog(void) {}
static inline void syslog(int p, const char* f, ...) {}
static inline void vsyslog(int p, const char* f, va_list a) {}
