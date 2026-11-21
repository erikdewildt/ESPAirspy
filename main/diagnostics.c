#include "diagnostics.h"
#include <stdarg.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#include <inttypes.h>
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"

#define ENTRY_COUNT 48
#define ENTRY_SIZE 160
static char entries[ENTRY_COUNT][ENTRY_SIZE];
static unsigned next_entry, entry_count;
static atomic_bool debug_enabled;
static portMUX_TYPE lock = portMUX_INITIALIZER_UNLOCKED;

void diagnostics_debug_set(bool enabled) { atomic_store(&debug_enabled,enabled); }
bool diagnostics_debug_enabled(void) { return atomic_load(&debug_enabled); }
void diagnostics_event(bool debug, const char *format, ...)
{
    if(debug && !diagnostics_debug_enabled())return;
    char line[ENTRY_SIZE];
    int64_t now=esp_timer_get_time();
    int n=snprintf(line,sizeof(line),"[%" PRId64 ".%03" PRId64 "] %s ",now/1000000,(now/1000)%1000,debug?"DEBUG":"INFO");
    if(n<0 || (size_t)n>=sizeof(line))return;
    va_list args;va_start(args,format);vsnprintf(line+n,sizeof(line)-(size_t)n,format,args);va_end(args);
    portENTER_CRITICAL(&lock);
    memcpy(entries[next_entry],line,sizeof(line));
    next_entry=(next_entry+1)%ENTRY_COUNT;if(entry_count<ENTRY_COUNT)entry_count++;
    portEXIT_CRITICAL(&lock);
}
size_t diagnostics_snapshot(char *out, size_t capacity)
{
    size_t used=0; unsigned start,count;
    portENTER_CRITICAL(&lock);count=entry_count;start=(next_entry+ENTRY_COUNT-count)%ENTRY_COUNT;portEXIT_CRITICAL(&lock);
    for(unsigned i=0;i<count;i++) {
        char line[ENTRY_SIZE];
        portENTER_CRITICAL(&lock);memcpy(line,entries[(start+i)%ENTRY_COUNT],sizeof(line));portEXIT_CRITICAL(&lock);
        line[ENTRY_SIZE-1]=0;size_t n=strlen(line);
        if(used+n+2>capacity)break;
        memcpy(out+used,line,n);used+=n;out[used++]='\n';
    }
    if(capacity)out[used]=0;
    return used;
}
