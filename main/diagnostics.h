#pragma once
#include <stdbool.h>
#include <stddef.h>
bool diagnostics_start(void);
void diagnostics_debug_set(bool enabled);
bool diagnostics_debug_enabled(void);
void diagnostics_event(bool debug, const char *format, ...) __attribute__((format(printf,2,3)));
size_t diagnostics_snapshot(char *out, size_t capacity);
