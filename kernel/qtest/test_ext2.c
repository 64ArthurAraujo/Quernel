#include <quernel/printk.h>
#include <quernel/config.h>
#include <quernel/cpu.h>
#include <drivers/ata.h>
#include <drivers/tty.h>
#include <quernel/dev.h>
#include <string.h>
#include <memory.h>
#include <stdint.h>
#include <fs/ext.h>

#include "qtest.h"

static inline void pr_result(char *t)
{
    if (failed == 0)
        pr_info("QTest: %s passed!\n", t);
    else
        pr_err("QTest: %s failed! %i check(s) failed\n", t, failed);
}

/**
 * Simplification of the ext2_mkdir that checks if the creation
 * failed as well. Returns 0 for sucess 1 for fail
 */
static int t_mkdir(ext2_t *fs, char *name, ext2_inode *dir, uint32_t dir_ino)
{
    int r = 0;
    r = ext2_mkdir(fs, dir, dir_ino, name, strlen(name), 0755);
    assert_that(r == 0, "(mkdir) directory is created");
    return r == 0 ? 0 : 1;
}

/**
 * test_filesys():
 *
 * Checks if the filesystem contains sane information and
 * is not broken/corrupt.
 */
int test_filesys(ext2_t *fs)
{
    ext2_super_block sb = fs->sb;

    failed = 0;

    assert_that(sb.signature == EXT2_SIG, "signature is 0xef53");
    assert_that(fs->block_size == (1024u << fs->sb.log_block_size), "block_size follows log_block_size");
    assert_that(fs->group_count >= 1 && fs->group_count <= EXT2_MAX_GROUPS, "group_count is within a valid range");
    assert_that(fs->group_count == (fs->sb.blocks_count + fs->sb.blocks_per_group - 1) / fs->sb.blocks_per_group, "group_count matches blocks_count / blocks_per_group");
    assert_that(fs->inode_size >= 128, "inode_size is >= 128");
    assert_that(fs->bgd != NULL, "block group descriptor is successfully read");
    assert_that(S_ISDIR(fs->root_inode.i_mode), "root_inode is a dir");

    ext2_t *fs2 = kmalloc(sizeof(ext2_t));

    assert_that(ext2_mount(fs2, &fs->part) == 0, "remount the filesystem");

    if (fs2->bgd)
    {
        assert_that(fs2->block_size == fs->block_size, "remounted fs's block_size is equal to the original");
        assert_that(fs2->group_count == fs->group_count, "remounted fs's group_count is equal to the original");
        assert_that(fs2->sb.free_inodes_count == fs->sb.free_inodes_count, "remounted super_block's free_inodes_count is equal to the original");
        assert_that(fs2->sb.free_blocks_count == fs->sb.free_blocks_count, "remounted super_block's free_blocks_count is equal to the original");
        assert_that(memcmp(fs2->bgd, fs->bgd, fs->group_count * sizeof(ext2_group_desc)) == 0, "remounted block group descriptor is equal to the original");
    }

    kfree(fs2->bgd);
    kfree(fs2);
    pr_result("test_filesys");
    return failed;
}

/**
 * test_write_sb_bgd():
 *
 * Checks if writing the super_block and the
 * block group descriptor works correctly.
 */
int test_write_sb_bgd(ext2_t *fs)
{
    ext2_super_block sb = fs->sb;

    failed = 0;

    assert_that(ext2_write_super_block(fs) == 0, "writing the superblock works");

    for (uint32_t group = 0; group < fs->group_count; group++)
    {
        assert_that(ext2_write_bgdt(fs, group) == 0, "writing group works");
    }

    ext2_t *fs2 = kmalloc(sizeof(ext2_t));

    assert_that(ext2_mount(fs2, &fs->part) == 0, "remount the filesystem after writing");

    if (fs2->bgd)
    {
        assert_that(memcmp(&(fs2->sb), &(fs->sb), sizeof(ext2_super_block)) == 0, "superblock is unchanged");
        assert_that(memcmp(fs2->bgd, fs->bgd, sizeof(ext2_group_desc)) == 0, "block group descriptor is unchanged");
    }

    kfree(fs2->bgd);
    kfree(fs2);

    pr_result("test_write_sb_bgd");
    return failed;
}

/**
 * test_create_find_dir():
 *
 * Creates /testdir and checks, reading everything back from disk through
 * ext2_namei, that the directory looks right: type, permissions, size, link
 * counts, "." and "..", duplicate rejection and a nested mkdir.
 */
int test_create_find_dir(ext2_t *fs)
{
    ext2_inode *root_dir = &(fs->root_inode);

    ext2_inode inode, tmp;
    uint32_t ino, tmp_ino;
    int r;

    failed = 0;

    uint32_t root_links = root_dir->i_links_count;

    /* 1. create */
    r = ext2_mkdir(fs, root_dir, EXT2_ROOT_INO, "testdir", 7, 0755);
    assert_that(r == 0, "mkdir /testdir returns 0");
    if (r != 0)
    {
        pr_err("mkdir returned %s, stopping\n", errno_str(r));
        return failed;
    }

    /* 2. the new directory, read back from disk */
    r = ext2_namei(fs, "/testdir", &inode, &ino);
    assert_that(r == 0, "namei finds /testdir");
    if (r != 0)
        return failed;

    assert_that(S_ISDIR(inode.i_mode), "/testdir has the directory type bit");
    assert_that((inode.i_mode & 0777) == 0755, "/testdir has permissions 0755");
    assert_that(inode.i_size == fs->block_size, "/testdir size is one block");
    assert_that(inode.i_blocks == fs->block_size / 512, "/testdir i_blocks is one block");
    assert_that(inode.i_links_count == 2, "/testdir has 2 links");
    assert_that(inode.i_block[0] != 0, "/testdir has a data block");
    assert_that(inode.i_block[1] == 0, "/testdir has no garbage in i_block[1]");
    assert_that(inode.i_dtime == 0, "/testdir has i_dtime 0");

    /* 3. "." and ".." */
    r = ext2_namei(fs, "/testdir/.", &tmp, &tmp_ino);
    assert_that(r == 0 && tmp_ino == ino, "'.' points to the directory itself");

    r = ext2_namei(fs, "/testdir/..", &tmp, &tmp_ino);
    assert_that(r == 0 && tmp_ino == EXT2_ROOT_INO, "'..' points to the parent (root)");

    /* 4. the parent's link count went up, in memory and on disk */
    assert_that(root_dir->i_links_count == root_links + 1, "cached root link count +1");

    r = ext2_namei(fs, "/", &tmp, &tmp_ino);
    assert_that(r == 0 && tmp.i_links_count == root_links + 1, "on-disk root link count +1");

    /* 5. duplicate name */
    r = ext2_mkdir(fs, root_dir, EXT2_ROOT_INO, "testdir", 7, 0755);
    assert_that(r == -EEXIST, "second mkdir /testdir returns -EEXIST");
    assert_that(root_dir->i_links_count == root_links + 1, "failed mkdir did not change root links");

    /* 6. nested directory: parent is the inode we just read */
    r = ext2_mkdir(fs, &inode, ino, "inner", 5, 0700);
    assert_that(r == 0, "mkdir /testdir/inner returns 0");

    r = ext2_namei(fs, "/testdir/inner", &tmp, &tmp_ino);
    assert_that(r == 0 && S_ISDIR(tmp.i_mode), "namei finds /testdir/inner");

    uint32_t inner_ino = tmp_ino;

    r = ext2_namei(fs, "/testdir/inner/..", &tmp, &tmp_ino);
    assert_that(r == 0 && tmp_ino == ino, "'..' of inner points to /testdir");

    r = ext2_namei(fs, "/testdir", &tmp, &tmp_ino);
    assert_that(r == 0 && tmp.i_links_count == 3, "/testdir now has 3 links");

    /* 7. mkdir on something that is not a directory must be refused */
    ext2_inode fake = inode;
    fake.i_mode = S_IFREG | 0644;
    r = ext2_mkdir(fs, &fake, ino, "nope", 4, 0755);
    assert_that(r == -ENOTDIR, "mkdir under a non-directory returns -ENOTDIR");

    /* 8. bad names */
    r = ext2_mkdir(fs, root_dir, EXT2_ROOT_INO, "x", 0, 0755);
    assert_that(r == -ENAMETOOLONG, "mkdir with empty name is refused");

    (void)inner_ino;

    pr_result("test_create_find_dir");
    return failed;
}

/**
 * test_create_many_folders():
 *
 * Fills /stress with enough subdirectories that its single directory block
 * overflows, which forces ext2_add_link to append a new block to the parent.
 * Directory names are d0, d1, d2, ...
 */
int test_create_many_folders(ext2_t *fs)
{
    ext2_inode *root_dir = &(fs->root_inode);

    ext2_inode stress, tmp;
    uint32_t stress_ino, tmp_ino;
    char name[16];
    int r;

    failed = 0;

    r = ext2_mkdir(fs, root_dir, EXT2_ROOT_INO, "stress", 6, 0755);
    assert_that(r == 0, "mkdir /stress returns 0");
    if (r != 0)
        return failed;

    r = ext2_namei(fs, "/stress", &stress, &stress_ino);
    assert_that(r == 0, "namei finds /stress");
    if (r != 0)
        return failed;

    /* a 12 byte entry fits block_size/12 times; go past that to force growth */
    uint32_t count = fs->block_size / 12 + 10;

    uint32_t created = 0;
    for (uint32_t i = 0; i < count; i++)
    {
        make_name(name, i);
        uint32_t len = 0;
        while (name[len])
            len++;

        r = ext2_mkdir(fs, &stress, stress_ino, name, len, 0755);
        if (r != 0)
        {
            pr_err("mkdir /stress/%s failed with %s\n", name, errno_str(r));
            break;
        }
        created++;
    }

    assert_that(created == count, "all subdirectories were created");

    /* reread the parent from disk */
    r = ext2_namei(fs, "/stress", &tmp, &tmp_ino);
    assert_that(r == 0, "namei finds /stress again");
    assert_that(tmp.i_size >= 2 * fs->block_size, "/stress grew to at least 2 blocks");
    assert_that(tmp.i_blocks >= 2 * (fs->block_size / 512), "/stress i_blocks grew");
    assert_that(tmp.i_links_count == 2 + created, "/stress link count is 2 + subdirectories");

    /* the first one (block 0) and the last one (second block) must be reachable */
    make_name(name, 0);
    char path[32] = "/stress/";
    int p = 8;
    for (int k = 0; name[k]; k++)
        path[p++] = name[k];
    path[p] = 0;
    r = ext2_namei(fs, path, &tmp, &tmp_ino);
    assert_that(r == 0 && S_ISDIR(tmp.i_mode), "first subdirectory is reachable");

    make_name(name, count - 1);
    p = 8;
    for (int k = 0; name[k]; k++)
        path[p++] = name[k];
    path[p] = 0;
    r = ext2_namei(fs, path, &tmp, &tmp_ino);
    assert_that(r == 0 && S_ISDIR(tmp.i_mode), "last subdirectory is reachable");

    pr_result("test_create_many_folders");
    return failed;
}

int test_new_inode(ext2_t *fs)
{
    ext2_inode *root_dir = &(fs->root_inode);

    failed = 0;

    // the number of free inodes before a new inode
    uint32_t prev_free_inodes_count = fs->sb.free_inodes_count;

    ext2_inode *f_inode = ext2_new_inode(fs, root_dir, EXT2_ROOT_INO, S_IFREG | 0644);
    assert_that(f_inode != NULL, "ext2_new_inode returns a non-null pointer");

    if (!f_inode)
        return failed;

    uint32_t ino = f_inode->osd1.masix1.m_i_reserved1;

    assert_that(ino >= first_ino(fs) && ino <= fs->sb.inodes_count, "new inode number is within a reasonable range");
    assert_that(f_inode->i_mode == (S_IFREG | 0644), "inode->i_mode is correctly assigned");
    assert_that(f_inode->i_links_count == 1, "inode links count is 1");
    assert_that(f_inode->i_size == 0, "i_size is zero");
    assert_that(f_inode->i_blocks == 0, "i_blocks is zero");
    assert_that(f_inode->i_flags == 0 && f_inode->i_file_acl == 0 && f_inode->i_generation == 0, "flags/acl/generation are zeroed");

    int blocks_zero = 1;
    for (int i = 0; i < EXT2_N_BLOCKS; i++)
        if (f_inode->i_block[i])
            blocks_zero = 0;
    assert_that(blocks_zero, "i_block[] is zeroed");

    assert_that(fs->sb.free_inodes_count == (prev_free_inodes_count - 1), "super_block's free_inodes_count decreased by one");

    pr_result("test_new_inode");
    return failed;
}

/**
 * test_empty_dir():
 *
 * Creates /emptytest and checks that ext2_empty_dir reports it as empty,
 * then creates a subdirectory inside it and checks that it is no longer empty.
 */
int test_empty_dir(ext2_t *fs)
{
    ext2_inode *root_dir = &(fs->root_inode);

    ext2_inode inode, tmp;
    uint32_t ino, tmp_ino;
    int r;

    failed = 0;

    r = ext2_mkdir(fs, root_dir, EXT2_ROOT_INO, "emptytest", 9, 0755);
    assert_that(r == 0, "mkdir /emptytest returns 0");
    if (r != 0)
    {
        pr_err("mkdir returned %s, stopping\n", errno_str(r));
        return failed;
    }

    r = ext2_namei(fs, "/emptytest", &inode, &ino);
    assert_that(r == 0, "namei finds /emptytest");
    if (r != 0)
        return failed;

    r = ext2_empty_dir(fs, &inode, ino);
    assert_that(r == 1, "a new directory is empty");

    r = ext2_mkdir(fs, &inode, ino, "child", 5, 0755);
    assert_that(r == 0, "mkdir /emptytest/child returns 0");

    r = ext2_namei(fs, "/emptytest", &tmp, &tmp_ino);
    assert_that(r == 0, "namei finds /emptytest again");
    if (r != 0)
        return failed;

    r = ext2_empty_dir(fs, &tmp, tmp_ino);
    assert_that(r == 0, "a directory with a subdirectory is not empty");

    r = ext2_empty_dir(fs, root_dir, EXT2_ROOT_INO);
    assert_that(r == 0, "the root directory is not empty");

    pr_result("test_empty_dir");
    return failed;
}

/**
 * test_read_block_bmap():
 *
 * Creates /bmaptest and checks that ext2_read_block_bmap reads its first
 * data block, returns the physical block number, that the block starts with
 * "." and "..", and that a block number past the end of the directory is refused.
 */
int test_read_block_bmap(ext2_t *fs)
{
    ext2_inode *root_dir = &(fs->root_inode);

    ext2_inode inode;
    uint32_t ino;
    int64_t phys;
    int r;

    failed = 0;

    r = ext2_mkdir(fs, root_dir, EXT2_ROOT_INO, "bmaptest", 8, 0755);
    assert_that(r == 0, "mkdir /bmaptest returns 0");
    if (r != 0)
    {
        pr_err("mkdir returned %s, stopping\n", errno_str(r));
        return failed;
    }

    r = ext2_namei(fs, "/bmaptest", &inode, &ino);
    assert_that(r == 0, "namei finds /bmaptest");
    if (r != 0)
        return failed;

    uint8_t *buf = kmalloc(fs->block_size);
    assert_that(buf != NULL, "buffer is allocated");
    if (!buf)
        return failed;

    phys = 0;
    r = ext2_read_block_bmap(fs, &inode, 0, &phys, buf);
    assert_that(r == 0, "reading block 0 returns 0");
    assert_that(phys == (int64_t)inode.i_block[0], "out_phys is the physical block of i_block[0]");

    ext2_dir_entry *de = (ext2_dir_entry *)buf;
    assert_that(de->inode == ino, "first entry points to the directory itself");
    assert_that(de->name_len == 1 && de->name[0] == '.', "first entry is '.'");

    de = (ext2_dir_entry *)(buf + de->rec_len);
    assert_that(de->inode == EXT2_ROOT_INO, "second entry points to the parent (root)");
    assert_that(de->name_len == 2 && de->name[0] == '.' && de->name[1] == '.', "second entry is '..'");

    phys = -1;
    r = ext2_read_block_bmap(fs, &inode, 100, &phys, buf);
    assert_that(r == 1, "reading a block past the end returns 1");
    assert_that(phys == -1, "out_phys is not written on failure");

    kfree(buf);

    pr_result("test_read_block_bmap");
    return failed;
}

/**
 * test_dentry_inode():
 *
 * Creates /dentrytest and checks that ext2_dentry_inode returns the inode
 * of a directory entry, and that an entry with an invalid inode number
 * is refused.
 */
int test_dentry_inode(ext2_t *fs)
{
    ext2_inode *root_dir = &(fs->root_inode);

    ext2_inode inode, tmp;
    uint32_t ino, tmp_ino;
    ext2_dir_entry de;
    ext2_inode *res;
    int r;

    failed = 0;

    r = ext2_mkdir(fs, root_dir, EXT2_ROOT_INO, "dentrytest", 10, 0755);
    assert_that(r == 0, "mkdir /dentrytest returns 0");
    if (r != 0)
    {
        pr_err("mkdir returned %s, stopping\n", errno_str(r));
        return failed;
    }

    r = ext2_namei(fs, "/dentrytest", &inode, &ino);
    assert_that(r == 0, "namei finds /dentrytest");
    if (r != 0)
        return failed;

    de.inode = ino;
    res = ext2_dentry_inode(fs, &de);
    assert_that(res != NULL, "ext2_dentry_inode returns a non-null pointer");
    if (!res)
        return failed;

    assert_that(S_ISDIR(res->i_mode), "returned inode is a directory");
    assert_that((res->i_mode & 0777) == 0755, "returned inode has permissions 0755");
    assert_that(res->i_links_count == inode.i_links_count, "returned inode has the same link count");
    assert_that(res->i_block[0] == inode.i_block[0], "returned inode has the same data block");
    kfree(res);

    de.inode = EXT2_ROOT_INO;
    res = ext2_dentry_inode(fs, &de);
    assert_that(res != NULL, "ext2_dentry_inode finds the root inode");
    if (res)
    {
        r = ext2_namei(fs, "/", &tmp, &tmp_ino);
        assert_that(r == 0 && S_ISDIR(res->i_mode), "root inode is a directory");
        assert_that(res->i_links_count == tmp.i_links_count, "root inode has the same link count as namei");
        kfree(res);
    }

    de.inode = fs->sb.inodes_count + 1;
    res = ext2_dentry_inode(fs, &de);
    assert_that(res == NULL, "an inode number past inodes_count returns NULL");
    if (res)
        kfree(res);

    de.inode = 0;
    res = ext2_dentry_inode(fs, &de);
    assert_that(res == NULL, "inode number 0 returns NULL");
    if (res)
        kfree(res);

    pr_result("test_dentry_inode");
    return failed;
}

/**
 * test_delete_entry():
 *
 * Creates /deltest with the subdirectories a, b and c, deletes the entry "b"
 * from the directory block and checks that it was merged into the previous
 * entry, that "b" can no longer be found and that its neighbours still can.
 * Then deletes the last entry "c" and checks the same.
 */
int test_delete_entry(ext2_t *fs)
{
    ext2_inode *root_dir = &(fs->root_inode);

    ext2_inode inode, tmp;
    uint32_t ino, tmp_ino;
    int64_t phys;
    int r;

    failed = 0;

    /* 1. create /deltest with three entries */
    r = ext2_mkdir(fs, root_dir, EXT2_ROOT_INO, "deltest", 7, 0755);
    assert_that(r == 0, "mkdir /deltest returns 0");
    if (r != 0)
    {
        pr_err("mkdir returned %s, stopping\n", errno_str(r));
        return failed;
    }

    r = ext2_namei(fs, "/deltest", &inode, &ino);
    assert_that(r == 0, "namei finds /deltest");
    if (r != 0)
        return failed;

    r = ext2_mkdir(fs, &inode, ino, "a", 1, 0755);
    assert_that(r == 0, "mkdir /deltest/a returns 0");
    r = ext2_mkdir(fs, &inode, ino, "b", 1, 0755);
    assert_that(r == 0, "mkdir /deltest/b returns 0");
    r = ext2_mkdir(fs, &inode, ino, "c", 1, 0755);
    assert_that(r == 0, "mkdir /deltest/c returns 0");

    /* reread the directory from disk, it grew in links */
    r = ext2_namei(fs, "/deltest", &inode, &ino);
    assert_that(r == 0, "namei finds /deltest again");
    if (r != 0)
        return failed;

    uint8_t *buf = kmalloc(fs->block_size);
    assert_that(buf != NULL, "buffer is allocated");
    if (!buf)
        return failed;

    /* 2. find "b" and the entry before it in the first block */
    r = ext2_read_block_bmap(fs, &inode, 0, &phys, buf);
    assert_that(r == 0, "reading the directory block returns 0");
    if (r != 0)
    {
        kfree(buf);
        return failed;
    }

    ext2_dir_entry *de = (ext2_dir_entry *)buf;
    ext2_dir_entry *prev = NULL;
    while ((uint8_t *)de < buf + fs->block_size && de->rec_len != 0)
    {
        if (de->name_len == 1 && de->name[0] == 'b')
            break;
        prev = de;
        de = (ext2_dir_entry *)((uint8_t *)de + de->rec_len);
    }

    assert_that((uint8_t *)de < buf + fs->block_size && de->name_len == 1 && de->name[0] == 'b', "entry 'b' is in the block");
    assert_that(prev != NULL, "entry 'b' has a previous entry");
    if (!prev || (uint8_t *)de >= buf + fs->block_size)
    {
        kfree(buf);
        return failed;
    }

    uint32_t prev_off = (uint32_t)((uint8_t *)prev - buf);
    uint16_t prev_len = prev->rec_len;
    uint16_t b_len = de->rec_len;

    /* 3. delete "b" */
    r = ext2_delete_entry(fs, de, &inode);
    assert_that(r == 0, "delete_entry 'b' returns 0");

    r = ext2_read_block_bmap(fs, &inode, 0, &phys, buf);
    assert_that(r == 0, "reading the directory block after delete returns 0");

    prev = (ext2_dir_entry *)(buf + prev_off);
    assert_that(prev->rec_len == prev_len + b_len, "previous entry absorbed the rec_len of 'b'");

    r = ext2_namei(fs, "/deltest/b", &tmp, &tmp_ino);
    assert_that(r == -ENOENT, "namei no longer finds /deltest/b");

    r = ext2_namei(fs, "/deltest/a", &tmp, &tmp_ino);
    assert_that(r == 0 && S_ISDIR(tmp.i_mode), "namei still finds /deltest/a");

    r = ext2_namei(fs, "/deltest/c", &tmp, &tmp_ino);
    assert_that(r == 0 && S_ISDIR(tmp.i_mode), "namei still finds /deltest/c");

    r = ext2_namei(fs, "/deltest/.", &tmp, &tmp_ino);
    assert_that(r == 0 && tmp_ino == ino, "'.' is still reachable");

    r = ext2_namei(fs, "/deltest/..", &tmp, &tmp_ino);
    assert_that(r == 0 && tmp_ino == EXT2_ROOT_INO, "'..' is still reachable");

    /* 4. delete the last entry "c" */
    de = (ext2_dir_entry *)buf;
    prev = NULL;
    while ((uint8_t *)de < buf + fs->block_size && de->rec_len != 0)
    {
        if (de->name_len == 1 && de->name[0] == 'c')
            break;
        prev = de;
        de = (ext2_dir_entry *)((uint8_t *)de + de->rec_len);
    }

    assert_that((uint8_t *)de < buf + fs->block_size && de->name_len == 1 && de->name[0] == 'c', "entry 'c' is in the block");
    if (!prev || (uint8_t *)de >= buf + fs->block_size)
    {
        kfree(buf);
        return failed;
    }

    prev_off = (uint32_t)((uint8_t *)prev - buf);
    prev_len = prev->rec_len;
    uint16_t c_len = de->rec_len;

    r = ext2_delete_entry(fs, de, &inode);
    assert_that(r == 0, "delete_entry 'c' returns 0");

    r = ext2_read_block_bmap(fs, &inode, 0, &phys, buf);
    assert_that(r == 0, "reading the directory block after second delete returns 0");

    prev = (ext2_dir_entry *)(buf + prev_off);
    assert_that(prev->rec_len == prev_len + c_len, "previous entry absorbed the rec_len of 'c'");
    assert_that(prev_off + prev->rec_len == fs->block_size, "last entry still reaches the end of the block");

    r = ext2_namei(fs, "/deltest/c", &tmp, &tmp_ino);
    assert_that(r == -ENOENT, "namei no longer finds /deltest/c");

    r = ext2_namei(fs, "/deltest/a", &tmp, &tmp_ino);
    assert_that(r == 0 && S_ISDIR(tmp.i_mode), "namei still finds /deltest/a after both deletes");

    kfree(buf);

    pr_result("test_delete_entry");
    return failed;
}

int test_unlink(ext2_t *fs)
{
    ext2_inode *root_dir = &(fs->root_inode);
    int r = 0;

    failed = 0;

    r = t_mkdir(fs, "unlink+test", root_dir, EXT2_ROOT_INO);

    ext2_inode unlink_dir;
    uint32_t unlink_ino;

    r = ext2_namei(fs, "/unlink+test", &unlink_dir, &unlink_ino);
    assert_that(r == 0 && S_ISDIR(unlink_dir.i_mode), "namei reads unlinkd+test dir correctly");

    // create "a" dir
    ext2_inode a_dir;
    uint32_t a_ino;

    r = t_mkdir(fs, "a", &unlink_dir, unlink_ino);

    r = ext2_namei(fs, "/unlink+test/a", &a_dir, &a_ino);
    assert_that(r == 0 && S_ISDIR(a_dir.i_mode), "namei reads \"a\" dir correctly");

    // create "b" dir
    ext2_inode b_dir;
    uint32_t b_ino;

    r = t_mkdir(fs, "b", &unlink_dir, unlink_ino);

    r = ext2_namei(fs, "/unlink+test/b", &b_dir, &b_ino);
    assert_that(r == 0 && S_ISDIR(b_dir.i_mode), "namei reads \"b\" dir correctly");

    // create "c" dir
    ext2_inode c_dir;
    uint32_t c_ino;

    r = t_mkdir(fs, "c", &unlink_dir, unlink_ino);

    r = ext2_namei(fs, "/unlink+test/c", &c_dir, &c_ino);
    assert_that(r == 0 && S_ISDIR(c_dir.i_mode), "namei reads \"c\" dir correctly");

    int64_t phys;
    uint8_t *buf = kmalloc(fs->block_size);
    r = ext2_read_block_bmap(fs, &unlink_dir, 0, &phys, buf);

    ext2_dir_entry *de = (ext2_dir_entry *)buf;

    // This is very manual work but it works, i was not having a good time
    // trying to do it with a loop.
    de = ext2_next_entry(de);
    de = ext2_next_entry(de);
    de = ext2_next_entry(de);

    assert_that(de->name[0] == 'b', "directory \"b\"'s entry is found");

    // save the original states before the unlink
    ext2_inode prev_unlink_dir = unlink_dir;
    ext2_inode prev_a_dir = a_dir;
    ext2_inode prev_b_dir = b_dir;
    ext2_inode prev_c_dir = c_dir;

    r = ext2_unlink(fs, &unlink_dir, unlink_ino, de);
    assert_that(r == 0, "unlink returns 0");

    r = ext2_namei(fs, "/unlink+test", &unlink_dir, &unlink_ino);
    assert_that(r == 0 && S_ISDIR(unlink_dir.i_mode), "namei still reads unlinkd+test dir correctly");
    r = ext2_namei(fs, "/unlink+test/a", &a_dir, &a_ino);
    assert_that(r == 0 && S_ISDIR(a_dir.i_mode), "namei still reads \"a\" dir correctly");
    r = ext2_namei(fs, "/unlink+test/b", &b_dir, &b_ino);
    assert_that(r == -2 && S_ISDIR(b_dir.i_mode), "namei unable to read \"b\" dir");
    r = ext2_namei(fs, "/unlink+test/c", &c_dir, &c_ino);
    assert_that(r == 0 && S_ISDIR(c_dir.i_mode), "namei still reads \"c\" dir correctly");

    assert_that(prev_unlink_dir.i_links_count > unlink_dir.i_links_count, "links count decreased on unlink+test dir");

    r = ext2_read_block_bmap(fs, &unlink_dir, 0, &phys, buf);

    de = (ext2_dir_entry *)buf;
    assert_that(de->name[0] == '.', "first entry is . dir");

    de = ext2_next_entry(de);
    assert_that(de->name[0] == '.' && de->name[1] == '.', "second entry is .. dir");

    de = ext2_next_entry(de);
    assert_that(de->name[0] == 'a', "third entry is \"a\" dir");

    de = ext2_next_entry(de);
    assert_that(de->name[0] == 'c', "fourth entry is \"c\" dir");

    pr_result("test_unlink");
    kfree(buf);
    return failed;
}

int test_rmdir(ext2_t *fs)
{
    ext2_inode *root_dir = &(fs->root_inode);
    int r = 0;

    failed = 0;
    r = t_mkdir(fs, "rmdir+test", root_dir, EXT2_ROOT_INO);

    ext2_inode rmdir_dir;
    uint32_t rmdir_ino;

    r = ext2_namei(fs, "/rmdir+test", &rmdir_dir, &rmdir_ino);
    assert_that(r == 0 && S_ISDIR(rmdir_dir.i_mode), "namei reads rmdir+test dir correctly");

    int64_t phys;
    uint8_t *buf = kmalloc(fs->block_size);
    r = ext2_read_block_bmap(fs, &rmdir_dir, 0, &phys, buf);

    ext2_dir_entry *de = (ext2_dir_entry *)buf;

    r = ext2_rmdir(fs, root_dir, EXT2_ROOT_INO, de);
    assert_that(r == 0, "rmdir returns 0");

    r = ext2_namei(fs, "/rmdir+test", &rmdir_dir, &rmdir_ino);
    assert_that(r == 0, "namei fails to read rmdir+test dir");

    pr_result("test_rmdir");
    return failed;
}

/**
 * test_ext2_fs():
 *
 * Entrypoint that runs all unit tests, returning 0 if all
 * passed and 1 if something failed. Execution of the next
 * test is stopped if the current test fails.
 *
 * NOTE:
 * If QUER_QTEST is disabled this function will return 0 instantly.
 */
int test_ext2_fs(ext2_t *fs)
{
#if QUER_QTEST
    int t1 = test_filesys(fs);
    if (t1 > 0)
        return 1;
    int t2 = test_write_sb_bgd(fs);
    if (t2 > 0)
        return 1;
    int t3 = test_create_find_dir(fs);
    if (t3 > 0)
        return 1;
    int t4 = test_create_many_folders(fs);
    if (t4 > 0)
        return 1;
    int t5 = test_new_inode(fs);
    if (t5 > 0)
        return 1;
    int t6 = test_empty_dir(fs);
    if (t6 > 0)
        return 1;
    int t7 = test_read_block_bmap(fs);
    if (t7 > 0)
        return 1;
    int t8 = test_dentry_inode(fs);
    if (t8 > 0)
        return 1;
    int t9 = test_delete_entry(fs);
    if (t9 > 0)
        return 1;
    int t10 = test_unlink(fs);
    if (t10 > 0)
        return 1;
    int t11 = test_rmdir(fs);
    if (t11 > 0)
        return 1;

    pr_info("QTest: ext2 test suite finished executing!\n");
#endif
    return 0;
}