#include <quernel/printk.h>
#include <fs/hfs.h>
#include <memory.h>
#include <stdint.h>

#include "qtest.h"

/**
 * test_hfsplus_fs():
 *
 * Checks if the filesystem contains sane information and
 * is not broken/corrupt.
 */
int test_hfsplus_fs(hfsplus_t *fs)
{
    assert_that(fs->block_size > 0 && fs->block_size < 3000, "block size is valid");
    assert_that(fs->total_blocks > 0 && fs->sectors_per_block < 10, "total blocks is valid");
    assert_that(fs->node_size > 0 && fs->node_size < 10000, "node size is valid");
    assert_that(fs->first_leaf == 2, "first leaf is 2");
    assert_that(fs->is_hfsx == 0, "is not hfsx");
    return failed;
}

/**
 * test_hfsplus_lookup():
 *
 * Checks if the lookup for files inside the filesystem works.
 */
int test_hfsplus_lookup(hfsplus_t *fs)
{
    int r = 0;
    
    hfsp_entry_t file;
    r = hfsplus_lookup(fs, "/mach_kernel", &file);
    assert_that(r == 0, "lookup returns 0");

    assert_that(file.parent == 2, "file is child of the root folder");
    assert_that(file.is_dir == 0, "file is not a directory");
    assert_that(!memcmp(file.name, (char *)"mach_kernel", 11), "file is named correctly");

    hfsp_entry_t folder;
    r = hfsplus_lookup(fs, "/boot", &folder);
    assert_that(r == 0, "lookup returns 0");

    assert_that(folder.parent == 2, "folder is child of the root folder");
    assert_that(folder.is_dir == 1, "folder is marked as a directory");
    assert_that(!memcmp(folder.name, (char *)"boot", 4), "folder is named correctly");

    return failed;
}


typedef int (*test_function)(hfsplus_t *);
typedef struct
{
    char *title;
    test_function test;
} hfsplus_test_case;

int test_hfsp_fs(hfsplus_t *fs)
{
    hfsplus_test_case tests[] =
        {
            {"Filesystem", test_hfsplus_fs},
            {"File lookup", test_hfsplus_lookup}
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

    pr_info("QTest: All hfsp test suites finished executing!\n\n");
    return 0;
}