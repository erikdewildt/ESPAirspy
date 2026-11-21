#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../main/diagnostics.h"
int main(void)
{
    char out[8000];
    assert(!diagnostics_debug_enabled());
    diagnostics_event(true,"hidden");
    assert(diagnostics_snapshot(out,sizeof(out))==0);
    diagnostics_event(false,"connected");
    diagnostics_debug_set(true);
    diagnostics_event(true,"retune %d",42);
    diagnostics_snapshot(out,sizeof(out));
    assert(strstr(out,"INFO connected") && strstr(out,"DEBUG retune 42"));
    for(int i=0;i<60;i++)diagnostics_event(false,"event %02d",i);
    diagnostics_snapshot(out,sizeof(out));
    assert(!strstr(out,"event 11") && strstr(out,"event 12") && strstr(out,"event 59"));
    char small[10];assert(diagnostics_snapshot(small,sizeof(small))==0 && small[0]==0);
    diagnostics_debug_set(false);assert(!diagnostics_debug_enabled());
    puts("Diagnostic log: debug toggle, ring wrap and bounded output passed");
}
