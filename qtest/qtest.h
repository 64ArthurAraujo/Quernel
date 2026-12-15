#pragma once
#include <quernel/config.h>

static int failed;

void assert_that(int cond, const char *msg);
void assert_memeql(const void *s1, const void *s2, int n, char *message);

static inline void make_name(char *out, uint32_t i)
{
    char tmp[12];
    int n = 0;
    do
    {
        tmp[n++] = '0' + (i % 10);
        i /= 10;
    } while (i);
    out[0] = 'd';
    for (int k = 0; k < n; k++)
        out[1 + k] = tmp[n - 1 - k];
    out[1 + n] = 0;
}

static inline void pr_result(char *t)
{
    if (failed == 0)
        pr_info("QTest: %s passed!\n", t);
    else
        pr_err("QTest: %s failed! %i check(s) failed\n", t, failed);
}