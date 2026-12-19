#!/bin/bash
set -eu
dir=$(mktemp -d)
echo "$dir"
cd "$dir"
echo "Hello World" > a.txt

cp a.txt copy.txt
ln a.txt hard.txt
ln -s a.txt soft.txt

ls -li

printf 'Updated\n' > a.txt
cat copy.txt hard.txt soft.txt
mv a.txt renamed.txt
test -L soft.txt && test ! -e soft.txt
ls -li
dd if=/dev/zero of=testfile bs=4096 count=3 status=none
stat -c '%s bytes, %b blocks of %B bytes' testfile
