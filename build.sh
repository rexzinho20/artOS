#!/bin/sh
set -e
gcc -m32 -march=i386 -Os -ffreestanding -fno-pic -fno-pie -fno-stack-protector -fno-builtin -fno-asynchronous-unwind-tables -mgeneral-regs-only -Wall -c kernel.c -o kernel.o
ld -m elf_i386 -T link.ld kernel.o -o kernel.elf
objcopy -O binary kernel.elf kernel.bin
S=$(( ($(stat -c%s kernel.bin)+511)/512 ))
nasm -f bin -DSECTORS=$S boot.asm -o boot.bin
dd if=/dev/zero of=artos.img bs=512 count=2880 status=none
dd if=boot.bin of=artos.img conv=notrunc status=none
dd if=kernel.bin of=artos.img bs=512 seek=1 conv=notrunc status=none
echo "kernel: $S setores"
