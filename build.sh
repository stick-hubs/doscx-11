#!/bin/sh
# Builds doscx11.img: boot sector + kernel.
set -e
cd "$(dirname "$0")"
mkdir -p out
CF="-m32 -ffreestanding -fno-pic -fno-pie -fno-stack-protector -fno-asynchronous-unwind-tables -fno-tree-loop-distribute-patterns -nostdlib -O2 -Wall -Wextra -Wno-array-bounds"
nasm -f elf32 src/entry.asm -o out/entry.o
gcc $CF -c src/kernel.c -o out/kernel.o
ld -m elf_i386 -z noexecstack --no-warn-rwx-segments -T src/link.ld -nostdlib -o out/kernel.elf out/entry.o out/kernel.o
objcopy -O binary out/kernel.elf out/kernel.bin
SIZE=$(stat -c %s out/kernel.bin)
KSECT=$(( (SIZE + 511) / 512 ))
[ "$KSECT" -le 120 ] || { echo "kernel too big: $KSECT sectors"; exit 1; }
nasm -f bin -DKSECT=$KSECT src/boot.asm -o out/boot.bin
cat out/boot.bin out/kernel.bin > out/doscx11.img
truncate -s 16M out/doscx11.img
echo "kernel: $SIZE bytes, $KSECT sectors"
