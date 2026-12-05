# Quernel
The Quernel is a 32-bit (at least for now) kernel that i develop in the free time for fun,
it's name is a play with the portuguese pronunciation of the word "Kernel", that if we would write 
exactly like we pronounce would be spelled as "Quernel". 

The goal is for quernel to run popular tools from the unix ecosystem: GNU Nano, vim, GCC, etc. And develop
it's own basic tools: `ls`, `cd`, `rm`, etc.

Bellow is a list of supported features and yet to be developed features:

**Storage**
- [x] Support from reading information from a ATA disk
- [x] Support for writing to a ATA disk
- [x] Identification of ATA disks
- [x] FAT12 read
- [ ] FAT12 write
- [x] HFS+ read
- [ ] HFS+ write
- [x] Ext2 read
- [x] Ext2 write
- [ ] Accessible device files (e.g. /dev/sda)
- [ ] Process files
- [ ] Filesystem Abstractor (like linux's VFS)

**Architecture**
- [x] Interrupts support
- [x] CPU model and vendor identification through `cpuid`
- [ ] CPU's features and additional information through `cpuid`
- [ ] x86_64 support
- [ ] MIPS arch support

**System tools**
- [x] printf and support for basic types of formatting (char, string, number)
- [ ] Additional formattings for printf (float, memory addresses, etc.)
- [x] Calculation of the current unix timestamp (currently 5 seconds off)
- [x] Timer support (provided through the `void sleep(uint32_t ms)` function)
- [x] Unit test support (QTEST)
- [x] Easy tool to change kernel settings (`make menuconfig`)

**Graphics**
- [ ] Reading information about the graphics card (model, vendor, features)
- [ ] Basic driver to show the tty

**Misc**
- [x] Reading time and date from the CMOS
- [x] Boot through GNU grub using MULTIBOOT
- [ ] Universal Serial Bus (USB) support

**Big goals**
- [ ] Run the unix ecossystem tools (nano, gcc)
- [ ] Have quernel compile itself

## Running
Detailed run instructions can be found at the documentation website at: https://querdoc.arnar.com.br/installation#installation-guide

### showcases.c
In the kernel folder we have the file showcases.c, as the description says it contains a list of scenarios to play
with the quernel you can try switching the default `read_hello_world()` for the `read_hello_world_broken()` to see 
how the kernel will behave and report that something is broken.

## Credits
Linux - For almost anything new i try to implement.

[MyraOS](https://github.com/dvir-biton/MyraOS) - For the kernel memory allocation implementations
