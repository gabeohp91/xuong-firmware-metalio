#!/bin/sh
# the_sd.sh <thư mục nguồn> <ảnh thẻ> [MiB]: tạo ảnh thẻ FAT32 từ một thư mục
set -e
export MTOOLS_SKIP_CHECK=1 MTOOLSRC=/dev/null
rm -f "$2"; truncate -s "${3:-64}M" "$2"
mformat -i "$2" -F -v METALIO ::
for f in "$1"/* "$1"/.[!.]*; do [ -e "$f" ] && mcopy -i "$2" -s -Q -o "$f" :: ; done
mdir -i "$2" -b :: | head -20
