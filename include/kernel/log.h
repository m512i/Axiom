#ifndef _AXIOM_LOG_H
#define _AXIOM_LOG_H

#include <types.h>

#define LOG_LEVEL_DEBUG     0
#define LOG_LEVEL_INFO      1
#define LOG_LEVEL_OK        2
#define LOG_LEVEL_WARN      3
#define LOG_LEVEL_ERROR     4
#define LOG_LEVEL_PANIC     5

#ifndef LOG_MIN_LEVEL
#define LOG_MIN_LEVEL       LOG_LEVEL_DEBUG
#endif

void klog(int level, const char *subsystem, const char *fmt, ...);

#define LOG_DEBUG(sub, fmt, ...) \
    do { if (LOG_LEVEL_DEBUG >= LOG_MIN_LEVEL) klog(LOG_LEVEL_DEBUG, sub, fmt, ##__VA_ARGS__); } while(0)

#define LOG_INFO(sub, fmt, ...) \
    do { if (LOG_LEVEL_INFO >= LOG_MIN_LEVEL) klog(LOG_LEVEL_INFO, sub, fmt, ##__VA_ARGS__); } while(0)

#define LOG_OK(sub, fmt, ...) \
    do { if (LOG_LEVEL_OK >= LOG_MIN_LEVEL) klog(LOG_LEVEL_OK, sub, fmt, ##__VA_ARGS__); } while(0)

#define LOG_WARN(sub, fmt, ...) \
    do { if (LOG_LEVEL_WARN >= LOG_MIN_LEVEL) klog(LOG_LEVEL_WARN, sub, fmt, ##__VA_ARGS__); } while(0)

#define LOG_ERROR(sub, fmt, ...) \
    do { if (LOG_LEVEL_ERROR >= LOG_MIN_LEVEL) klog(LOG_LEVEL_ERROR, sub, fmt, ##__VA_ARGS__); } while(0)

void log_set_level(int level);
int  log_get_level(void);

#endif
