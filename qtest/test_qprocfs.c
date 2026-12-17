#include <quernel/printk.h>
#include <quernel/config.h>
#include <quernel/cpu.h>
#include <drivers/ata.h>
#include <drivers/tty.h>
#include <quernel/dev.h>
#include <string.h>
#include <memory.h>
#include <stdint.h>

#include "../fs/qprocfs/qprocfs.h"
#include "qtest.h"

int test_mount_fs()
{
    int r = 0;

    uint8_t *buf = kmalloc(QPROCFS_FSSIZE);
    assert_that(buf != NULL, "buffer is allocated");
    if (!buf)
        return failed;

    r = mount_qprocfs(buf);
    assert_that(r == 0, "qprocfs is mounted successfully");

    qprocfs_super_block *sb = (qprocfs_super_block *)buf;

    assert_that(sb->signature == QPROCFS_SIGNATURE, "superblock's signature is valid");
    assert_that(sb->root_ino == QPROCFS_ROOT_INO, "superblock's root_ino is valid");
    assert_that(sb->version == QPROCFS_VERSION, "superblock's version is valid");
    assert_that(sb->n_free_inodes > 0, "superblock's free inodes count is valid");
    assert_that(sb->n_free_dir_entries > 0, "superblock's free dir entries count is valid");
    assert_that(sb->n_free_data_entries > 0, "superblock's free data entries count is valid");
    assert_that(sb->inodes_block_start >= 2, "superblock's inodes section starts at a valid position");

    return failed;
}

typedef int (*test_function)();
typedef struct
{
    char *title;
    test_function test;
} qprocfs_test_case;

/**
 * test_qprocfs():
 */
int test_qprocfs()
{
    qprocfs_test_case tests[] =
        {
            {"Mount qprocfs", test_mount_fs},
    };

    int n = *(&tests + 1) - tests;
    for (int i = 0; i < n; i++)
    {
        test_function current = tests[i].test;
        failed = 0;
        int r = current();
        pr_result(tests[i].title);
        if (r > 0)
            return 1;
    }

    pr_info("QTest: All qprocfs test suites finished executing!\n");
    return 0;
}