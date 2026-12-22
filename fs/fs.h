#pragma once
#include <drivers/ata.h>
#include <quernel/dev.h> // for fs_t

int mount(void *fs, partition_t *part, fs_t fs_type);