#include <quernel/printk.h>
#include <quernel/config.h>
#include <quernel/cpu.h>
#include <drivers/ata.h>
#include <drivers/tty.h>
#include <quernel/dev.h>
#include <stdint.h>
#include <memory.h>
#include <string.h>

#include "do_mounts.h"
#include "showcases.h"

#include <fs/proc.h>
#include <fs/ext.h>

static root_dev sda = {0};

void init_memory()
{
    pmm_init();
    vmm_init();
    heap_init(HEAP_START_ADDR, HEAP_SIZE);
}

void init_kernel()
{
    isr_setup();
    asm volatile("sti");

    init_timer(100); // 100 Hz
    init_memory();
    printk(QUERNEL_BANNER);
    ata_detect_drives();
    do_mount_root(&sda);

    fat12_t *fat12_fs = (fat12_t *)sda.volumes[vol(1)].fs;
    hfsplus_t *hfsplus_fs = (hfsplus_t *)sda.volumes[vol(2)].fs;
    ext2_t *root_fs = (ext2_t *)sda.volumes[vol(3)].fs;

    // If qtest enabled perform the test suites
#if QUER_QTEST
#include "../qtest/tests.h"
    if (test_fat12_fs(fat12_fs) != 0)
        goto halt;
    if (test_hfsp_fs(hfsplus_fs) != 0)
        goto halt;
    if (test_ext2_fs(root_fs) != 0)
        goto halt;
#endif

    cpuid_detect(root_fs);
    proc_write_file(root_fs, "/proc/version", "version", QUERNEL_BANNER);

halt:
    asm volatile("hlt");
}
