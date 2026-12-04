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
- [ ] Ext2 write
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
To be able to build and run the Quernel you will need two things: GCC and QEMU. The GCC needs to be a cross-compile one 
as the one that is downloaded for your system will include headers from your OS making it not possible to properly compile
a standalone kernel. Normally you would need to compile GCC yourself for that but luckly there is no need for that as
someone has already done that for us, the cross-compiler gcc can be downloaded from https://github.com/lordmilko/i686-elf-tools/releases/tag/15.2.0
After downloading the gcc you will need to change the Quernel makefile's two first lines, point them to the place where your
downloaded gcc and ld is at.

The QEMU step will depend, if you are in a linux distribution it's probably in your package manager already. If you are on
Windows you will probably need to go to the QEMU official website and get it from there. Specifically what you will need to have
is the `qemu-system-i386` that is necessary to run the quernel.

With that being done you can now run the Quernel using the command `make run`. Run generates a ISO file that is the root
disk of the quernel, and that can also be flashed in a usb stick and run on bare metal later on (be careful when doing it).

### showcases.c
In the kernel folder we have the file showcases.c, as the description says it contains a list of scenarios to play
with the quernel you can try switching the default `read_hello_world()` for the `read_hello_world_broken()` to see 
how the kernel will behave and report that something is broken.

## Credits
Linux - For almost anything new i try to implement.

[MyraOS](https://github.com/dvir-biton/MyraOS) - For the kernel memory allocation implementations
