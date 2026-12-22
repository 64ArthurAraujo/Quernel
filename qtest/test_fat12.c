#include <quernel/printk.h>
#include <quernel/dev.h>
#include <fs/fat12.h>
#include <memory.h>
#include <stdint.h>

#include "qtest.h"

/**
 * _test_fat12_fs():
 *
 * Checks if the filesystem contains sane information and
 * is not broken/corrupt.
 */
int _test_fat12_fs(fat12_t *fs)
{
    assert_that(fs->sectors_per_cluster > 0 && fs->sectors_per_cluster < 10, "sectors per cluster is valid");
    assert_that(fs->fat_start == 1, "fat start is valid");
    assert_that(fs->root_start > 0 && fs->root_start < 50, "root start is valid");
    assert_that(fs->root_sectors > 0 && fs->root_sectors < 50, "root sectors is valid");
    assert_that(fs->data_start > 0 && fs->data_start < 50, "data start is valid");
    assert_that(fs->cluster_count > 0 && fs->cluster_count < 5000, "cluster count is valid");
    return failed;
}

typedef int (*test_function)(fat12_t *);
typedef struct
{
    char *title;
    test_function test;
} fat12_test_case;

int test_fat12_fs(fat12_t *fs)
{
    fat12_test_case tests[] =
        {
            {"Filesystem", _test_fat12_fs},
    };

    int n = *(&tests + 1) - tests;
    for (int i = 0; i < n; i++)
    {
        test_function current = tests[i].test;
        failed = 0;
        int r = current(fs);
        pr_result(tests[i].title);
        if (r > 0)
            return 1;
    }

    pr_info("QTest: All fat12 test suites finished executing!\n\n");
    return 0;
}