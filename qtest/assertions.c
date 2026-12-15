#include <quernel/printk.h>
#include <quernel/config.h>
#include <memory.h>

#include "qtest.h"

/**
 * Assert that the condition is true.
 */
void assert_that(int cond, const char *msg)
{
    if (cond)
    {
        if (QUER_QTEST_VERBOSE)
            pr_info("OK:   %s\n", msg);
    }
    else
    {
        pr_err("FAIL: %s\n", msg);
        failed++;
    }
}

/**
 * Assert that memory addresses are equal.
 */
void assert_memeql(const void *s1, const void *s2, int n, char *msg)
{
    assert_that(memcmp(s1, s2, n) == 0, msg);
}