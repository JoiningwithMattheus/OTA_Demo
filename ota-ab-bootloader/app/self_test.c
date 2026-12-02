#include "self_test.h"

#include <stdio.h>

#include "version.h"

bool app_self_test(void)
{
    printf("[SELFTEST] Starting...\n");

    if (FW_VERSION_NUMBER <= 0)
    {
        printf("[SELFTEST] Invalid firmware version\n");
        return false;
    }

    printf(
        "[SELFTEST] Firmware %s\n",
        FW_VERSION_STRING);

#ifdef FORCE_SELF_TEST_FAIL
    if (FORCE_SELF_TEST_FAIL)
    {
        printf("[SELFTEST] FORCED FAILURE\n");
        return false;
    }
#endif

    printf("[SELFTEST] PASS\n");

    return true;
}