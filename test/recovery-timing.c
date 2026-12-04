#include "recovery-timing.h"
#include <assert.h>
#include <stdio.h>
int main(void) {
    MomijiTimingWindow w = {0}; MomijiTimingSummary s = momiji_timing_summary(&w);
    assert(s.count == 0 && s.last_us == 0); puts("empty: PASS");
    momiji_timing_push(&w, 99, 10); s = momiji_timing_summary(&w);
    assert(s.average == 99 && s.p95 == 99 && s.p99 == 99 && s.count == 1 && s.last_us == 10); puts("singleton: PASS");
    memset(&w,0,sizeof(w)); for(unsigned i=100;i>0;i--) momiji_timing_push(&w,i,i);
    s=momiji_timing_summary(&w); assert(s.count==100 && s.average==50 && s.p95==95 && s.p99==99 && s.maximum==100); puts("nearest rank: PASS");
    memset(&w,0,sizeof(w)); for(unsigned i=1;i<=512;i++) momiji_timing_push(&w,i,i);
    s=momiji_timing_summary(&w); assert(s.count==256 && s.average==384 && s.p95==500 && s.p99==510 && s.maximum==512 && s.last_us==512); puts("rolling window: PASS");
    memset(&w,0,sizeof(w)); momiji_timing_push(&w,UINT64_MAX,3); s=momiji_timing_summary(&w);
    assert(s.maximum==UINT32_MAX && s.p99==UINT32_MAX); puts("saturation: PASS");
    memset(&w,0,sizeof(w)); for(unsigned i=0;i<256;i++) momiji_timing_push(&w,UINT32_MAX,i);
    s=momiji_timing_summary(&w); assert(s.average==UINT32_MAX && s.p95==UINT32_MAX); puts("64-bit sum: PASS");
    return 0;
}
