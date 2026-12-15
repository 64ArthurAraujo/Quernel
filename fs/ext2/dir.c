#include <quernel/printk.h>
#include <drivers/ata.h>
#include <memory.h>
#include <string.h>

#include "ext2.h"

static uint32_t ext2_last_byte(ext2_inode *inode, uint32_t page_nr)
{
    uint32_t last_byte = inode->i_size;
    last_byte -= page_nr << 12;
    if (last_byte > ((1UL) << 12))
        last_byte = ((1UL) << 12);
    return last_byte;
}

int ext2_check_dir_block(ext2_t *fs, const uint8_t *buf, uint32_t limit)
{
    uint32_t offs = 0;
    uint32_t rec_len = 0;

    for (; offs + EXT2_DIR_REC_LEN(1) <= limit; offs += rec_len)
    {
        const ext2_dir_entry *p = (const ext2_dir_entry *)(buf + offs);
        rec_len = p->rec_len;

        if (rec_len < EXT2_DIR_REC_LEN(1))
            goto bad; /* too short */
        if (rec_len & 3)
            goto bad; /* misaligned */
        if (rec_len < EXT2_DIR_REC_LEN(p->name_len))
            goto bad; /* name doesn't fit */
        if (offs + rec_len > limit)
            goto bad; /* spans past the end */
        if (p->inode > fs->sb.inodes_count)
            goto bad; /* bogus inode number */
    }
    if (offs != limit)
        goto bad;
    return 0;

bad:
    pr_err("ext2: bad directory entry at offset %i", offs);
    return -1;
}

int ext2_match(uint32_t len, const char *name, const ext2_dir_entry *de)
{
    if (len != de->name_len)
        return 0;
    if (!de->inode)
        return 0;
    return !memcmp(name, de->name, len);
}

ext2_dir_entry *ext2_next_entry(ext2_dir_entry *de)
{
    return (ext2_dir_entry *)((char *)de + de->rec_len);
}

/*
 * Routine to check that the specified directory is empty.
 */
int ext2_empty_dir(ext2_t *fs, ext2_inode *dir, uint32_t dir_ino)
{
#define EMPTY 1
#define NOT_EMPTY 0

    uint32_t bs = fs->block_size;
    uint32_t nblocks = dir_blocks(dir, bs);

    if (nblocks == 0)
        return EMPTY;
    uint8_t *buf = (uint8_t *)kmalloc(bs);
    if (!buf)
        return NOT_EMPTY;

    for (uint32_t n = 0; n < nblocks; n++)
    {
        if (ext2_read_block_bmap(fs, dir, n, NULL, buf) != 0)
            goto not_empty;

        ext2_dir_entry *de = (ext2_dir_entry *)buf;

        uint32_t last = ext2_last_byte(dir, n);
        if (last > bs)
            last = bs;

        if (ext2_check_dir_block(fs, buf, last) != 0)
            goto not_empty;

        uint8_t *limit = buf + last - EXT2_DIR_REC_LEN(1);

        for (; (uint8_t *)de <= limit; de = ext2_next_entry(de))
        {
            if (de->rec_len == 0)
            {
                pr_err("ext2_empty_dir: zero-length directory entry\n");
                goto not_empty;
            }

            if (de->inode != 0)
            {
                if (de->name[0] != '.')
                    goto not_empty;
                if (de->name_len > 2)
                    goto not_empty;
                if (de->name_len < 2 && de->inode != dir_ino)
                    goto not_empty;
                else if (de->name[0] != '.')
                    goto not_empty;
            }
        }
    }
    kfree(buf);
    return 1;

not_empty:
    kfree(buf);
    return NOT_EMPTY;
}

/**
 * ext2_find_entry():
 *
 * Finds an entry in the specified directory with the wanted name.
 * Returns 0 for success or the code of the failure.
 */
int ext2_find_entry(ext2_t *fs, const ext2_inode *dir, const char *name, uint32_t len, ext2_dir_entry *de_out)
{
    uint32_t bs = fs->block_size;
    uint32_t nblocks = dir_blocks((ext2_inode *)dir, bs);
    int err = -ENOENT;

    if (nblocks == 0)
        return -ENOENT;

    uint8_t *buf = (uint8_t *)kmalloc(bs);
    if (!buf)
        return -ENOMEM;

    for (uint32_t n = 0; n < nblocks; n++)
    {
        if (ext2_read_block_bmap(fs, (ext2_inode *)dir, n, NULL, buf) != 0)
        {
            err = -EIO;
            goto out;
        }

        uint32_t last = ext2_last_byte((ext2_inode *)dir, n);
        if (last > bs)
            last = bs;

        if (ext2_check_dir_block(fs, buf, last) != 0)
        {
            err = -EIO;
            goto out;
        }

        ext2_dir_entry *de = (ext2_dir_entry *)buf;
        uint8_t *limit = buf + last - EXT2_DIR_REC_LEN(1);

        for (; (uint8_t *)de <= limit; de = ext2_next_entry(de))
        {
            if (de->rec_len == 0)
            {
                pr_err("ext2: zero-length directory entry\n");
                err = -EIO;
                goto out;
            }
            if (ext2_match(len, name, de))
            {
                memcpy((char *)de_out, (char *)de, sizeof(ext2_dir_entry));
                err = 0;
                goto out;
            }
        }
    }

out:
    kfree(buf);
    return err;
}

/*
 * ext2_delete_entry():

 * deletes a directory entry by merging it with the
 * previous entry.
 *
 * This implementation is based on the Linux 2.3.99pre3 code.
 */
int ext2_delete_entry(ext2_t *fs, ext2_dir_entry *dir, ext2_inode *inode)
{
    ext2_dir_entry *de, *pde = NULL;
    ext2_inode *dir_inode = ext2_dentry_inode(fs, dir);
    uint32_t nblocks = dir_blocks(dir_inode, fs->block_size);
    kfree(dir_inode);
    int r = 0;

    if (nblocks == 0)
        return -ENOENT;

    int64_t phys;
    uint8_t *buf = (uint8_t *)kmalloc(fs->block_size);
    if (!buf)
        return -ENOMEM;

    int blk_found = 0;
    uint32_t blk = 0;
    for (blk = 0; blk < nblocks; blk++)
    {
        if (ext2_read_block_bmap(fs, inode, blk, &phys, buf) != 0)
        {
            r = -EIO;
            goto out;
        }

        uint32_t last = inode->i_size - blk * fs->block_size;
        if (last > fs->block_size)
            last = fs->block_size;

        if (dir_block_has_name(buf, last, dir->name, dir->name_len) == 1)
        {
            blk_found = 1;
            break;
        }
    }

    if (blk_found == 0)
    {
        pr_debug("ext2_delete_entry: unable to find name \"%s\" inside of any dir block\n", dir->name);
        r = -ENOENT;
        goto out;
    }

    de = (ext2_dir_entry *)buf;
    int success = 0;
    while ((uint8_t *)de < buf + fs->block_size)
    {
        if (de->rec_len == 0)
        {
            pr_err("ext2: zero-length directory entry\n");
            r = -EIO;
            goto out;
        }
        if (ext2_match(de->name_len, de->name, dir))
        {
            if (pde)
                pde->rec_len += de->rec_len;
            de->inode = 0;
            success = 1;
            break;
        }

        pde = de;
        de = ext2_next_entry(de);
    }

    if (success == 0)
    {
        pr_debug("ext2_delete_entry: the entry to be deleted was not found within the block\n");
        r = -ENOENT;
        goto out;
    }

    if (ext2_write_block(fs, phys + blk, (uint16_t *)buf) != 0)
        r = -EIO;

out:
    kfree(buf);
    return r;
}

/**
 * ext2_find_ino():
 *
 * Searches for the inode number of the specified file inside dir, writing it to ino_out
 * and returning 0 for success or the code of the failure.
 */
int ext2_find_ino(ext2_t *fs, const ext2_inode *dir, const char *name, uint32_t len, uint32_t *ino_out)
{
    int err = 0;

    ext2_dir_entry *de = (ext2_dir_entry *)kmalloc(sizeof(ext2_dir_entry));
    if (!de)
        return -ENOMEM;

    err = ext2_find_entry(fs, dir, name, len, de);
    if (err != 0)
        goto out;

    *ino_out = de->inode;
out:
    kfree(de);
    return err;
}

int dir_block_has_name(uint8_t *buf, uint32_t limit, const char *name, uint8_t name_len)
{
    uint32_t off = 0;

    while (off + 8 <= limit)
    {
        ext2_dir_entry *de = (ext2_dir_entry *)(buf + off);

        if (de->rec_len < 8)
            break;

        if (de->inode && de->name_len == name_len && memcmp(de->name, name, name_len) == 0)
            return 1;

        off += de->rec_len;
    }

    return 0;
}

int dir_block_insert(uint8_t *buf, uint32_t limit, uint32_t ino, const char *name, uint8_t name_len, uint8_t f_type)
{
    uint32_t need = EXT2_DIR_REC_LEN(name_len);
    uint32_t off = 0;

    while (off + 8 <= limit)
    {
        ext2_dir_entry *de = (ext2_dir_entry *)(buf + off);

        if (de->rec_len < 8)
            return 0;

        uint32_t real = de->inode ? EXT2_DIR_REC_LEN(de->name_len) : 0;
        uint32_t slack = de->rec_len - real;

        if (slack >= need)
        {
            ext2_dir_entry *n_de;

            if (real == 0)
            {
                n_de = de;
            }
            else
            {
                n_de = (ext2_dir_entry *)(buf + off + real);
                n_de->rec_len = de->rec_len - real;
                de->rec_len = real;
            }

            n_de->inode = ino;
            n_de->name_len = name_len;
            n_de->file_type = f_type;

            memcpy(n_de->name, (char *)name, name_len);
            return 1;
        }

        off += de->rec_len;
    }

    return 0;
}

int ext2_add_link(ext2_t *fs, ext2_inode *dir, uint32_t dir_ino, const char *name, uint8_t name_len, uint32_t ino, uint8_t f_type)
{
    uint32_t bs = fs->block_size;
    uint32_t n_blks = dir_blocks(dir, bs);
    uint32_t n = 0;
    int reclen = EXT2_DIR_REC_LEN(name_len);
    ext2_dir_entry *de;
    int r = 0;

    uint8_t *buf = (uint8_t *)kmalloc(bs);
    if (!buf)
        return -ENOMEM;

    for (n = 0; n < n_blks; n++)
    {
        int64_t phys;
        if (ext2_read_block_bmap(fs, dir, n, &phys, buf) != 0)
        {
            r = -EIO;
            goto out;
        }

        uint32_t last = ext2_last_byte(dir, n);
        if (last > bs)
            last = bs;

        if (dir_block_insert(buf, last, ino, name, name_len, f_type))
        {
            if (ext2_write_block(fs, (uint32_t)phys, (uint16_t *)buf) != 0)
                r = -EIO;

            goto out;
        }
    }

    uint32_t blk = ext2_alloc_block(fs, dir_ino);
    if (blk == 0)
    {
        r = -ENOSPC;
        goto out;
    }

    r = ext2_set_bmap(fs, dir, n_blks, blk);
    if (r != 0)
    {
        ext2_free_block(fs, blk);
        goto out;
    }

    memset(buf, 0, bs);
    de = (ext2_dir_entry *)buf;
    de->inode = 0;
    de->rec_len = bs;

    if (!dir_block_insert(buf, bs, ino, name, name_len, f_type) || ext2_write_block(fs, blk, (uint16_t *)buf) != 0)
    {
        ext2_set_bmap(fs, dir, n_blks, 0);
        ext2_free_block(fs, blk);
        r = -EIO;
        goto out;
    }

    dir->i_blocks += bs / 512;
    dir->i_size += bs;

out:
    kfree(buf);
    return r;
}