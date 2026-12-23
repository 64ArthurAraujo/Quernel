#include <quernel/printk.h>
#include <quernel/config.h>
#include <quernel/dev.h>
#include <drivers/tty.h>
#include <drivers/ata.h>
#include <fs/fat12.h>
#include <fs/hfs.h>
#include <fs/ext.h>
#include <fs/gpt.h>
#include <string.h>
#include <stdint.h>
#include <memory.h>
#include <fs.h>

#include "do_mounts.h"

void print_mounted_disk(ata_drive_t *drive, root_dev *d)
{
    printk("%s: ", (char *)drive->model);
    for (int i = 0; i < d->n_mounted_volumes; i++)
    {
        dev_volume_t vol = d->volumes[i];
        printk("sda%i (%s) ", i+1, fs_name(vol.fs_type));
    }
    printk("\n");
}

int count_drives(ata_drive_t *d)
{
    int found = 0;
    for (int i = 0; i < 4; i++)
        if (d[i].present == 1)
            found++;
    return found;
}

int mount_drive(ata_drive_t *drive, root_dev *d, partition_t *part)
{
    gpt_part_t gp[8];
    int r = gpt_read(drive, gp, 8);

    if (r < 0)
    {
        pr_err("GPT read failed!\n");
        return 0;
    }

    if (r > 8)
        r = 8;

    int vol_i = 0;

    for (int i = 0; i < r; i++)
    {
        part->drive = drive;
        part->start = gp[i].start;
        part->count = gp[i].count;

        dev_volume_t *vol = &(d->volumes[vol_i]);

        // The size of this allocation should be a number bigger than
        // most file system types' sizes of the kernel. 
        // Currently the biggest is 8220 (fat12)
        vol->fs = kmalloc(10240);

        fs_t ft;
        if (mount(vol->fs, part, &ft) == 0)
        {
            vol->fs_type = ft;
            vol->mount_order = vol_i;

            // Now that the file system was mounted we know exactly what type it is,
            // we can now "shrink" it to the exact size it should be, saving it to a temporary pointer
            // freeing our overestimation and allocing it again with the size it should always have been.
            void *tmp = kmalloc(fs_size(ft));
            memcpy(tmp, vol->fs, fs_size(ft));
            kfree(vol->fs);
            vol->fs = kmalloc(fs_size(ft));
            memcpy(vol->fs, tmp, fs_size(ft));
            kfree(tmp);

            vol_i++;
            continue;
        }

        kfree(vol->fs);
    }

    d->n_mounted_volumes = vol_i;

    print_mounted_disk(drive, d);

    return 1;
}

void do_mount_root(root_dev *r_dev)
{
    ata_drive_t *drives = get_ata_drives();

    partition_t part;

    // We consider that drive 0 is our drive, but im not sure that is always the case
    mount_drive(&drives[0], r_dev, &part);
}