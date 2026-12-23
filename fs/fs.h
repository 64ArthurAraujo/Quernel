#pragma once
#include <drivers/ata.h>
#include <quernel/dev.h>

int mount(void *fs, partition_t *part, fs_t *success_fs);