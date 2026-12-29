// SPDX-License-Identifier: GPL-3.0-only
/* Exercise the actual Tono settings gate, including failure before core start. */
#define AMBPLUS 1
#define main upstream_cpu_tests
#include "cpu_safe_test.c"
#undef main

int main(void)
{
    assert(!upstream_cpu_tests());
    const unsigned locked = CPU_1CORE | CPU_AUTO | CPU_TRIED | CPU_GOOD;
    const char signature[] = "BU01 2C 0.9.18 020570D2 020570D2";
    assert(sizeof signature == CRASH_LOG_N + 1);
    memcpy(CRASH_LOG, signature, CRASH_LOG_N);
    for (unsigned i = 0; i < 256; ++i)
        assert(cpu_update_retry(i, CRASH_LOG) == (i == locked));
    for (unsigned i = 0; i < CRASH_LOG_N; ++i) {
        CRASH_LOG[i] ^= 1;
        assert(!cpu_update_retry(locked, CRASH_LOG));
        CRASH_LOG[i] ^= 1;
    }
    unsigned trying = locked | CPU_UPDATE_USED;
    assert(cpu_retry(trying) == trying && !cpu_update_retry(trying, CRASH_LOG));
    unsigned restored = CPU_TRIED | CPU_UPDATE_USED;
    assert(cpu_retry(restored) == restored && !(restored & CPU_1CORE));
    unsigned failed = cpu_after(restored, CR_2C);
    assert(failed == trying && !cpu_update_retry(failed, CRASH_LOG) && cpu_retry(failed) == failed);
    const char notice[]="BU01 2C 1.2-op 0206F9B6 0206F9B6";
    assert(sizeof notice==CRASH_LOG_N+1);
    memcpy(CRASH_LOG,notice,CRASH_LOG_N);
    for(unsigned i=0;i<256;i++)
        assert(cpu_notice_retry(i,CRASH_LOG)==(i==failed));
    for(unsigned i=0;i<CRASH_LOG_N;i++){
        CRASH_LOG[i]^=1;
        assert(!cpu_notice_retry(failed,CRASH_LOG));
        CRASH_LOG[i]^=1;
    }
    unsigned saved=cpu_trial_mark(failed,CPU_NOTICE_USED);
    assert((saved & CPU_1CORE) && cpu_retry(saved)==saved && !cpu_notice_retry(saved,notice));
    assert(!cpu_update_retry(saved,signature));
    unsigned recovered=CPU_TRIED|CPU_NOTICE_USED;
    assert(cpu_retry(recovered)==recovered && !(recovered&CPU_1CORE));
    assert(cpu_after(recovered,CR_2C)==saved && cpu_after(saved,CR_2C)==saved);
    assert(cpu_trial_mark(locked,CPU_UPDATE_USED)==trying);
    puts("PASS notification retry only for exact saved fault, spent even if interrupted");
    puts("Tono update retry: exact match, interrupted startup, restored and failed retry OK");
    return 0;
}
