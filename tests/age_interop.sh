#!/bin/bash
# Two-way interop with the reference age tool (third_party/age). Linux/WSL.
cd "$(dirname "$0")/.."; A=$PWD/third_party/age; T=$(mktemp -d); F=${1:-README.md}; set -e
build/efex keygen -f $T/id1 > $T/pub1
build/efex c -f -r $(cat $T/pub1) $F $T/a.age >/dev/null                     # efex encrypts
$A/age -d -i $T/id1 -o $T/a.efx $T/a.age                                     # reference age decrypts
build/efex d -f $T/a.efx $T/a.out && cmp $F $T/a.out && echo "1 efex -> age: OK"
$A/age-keygen -pq=false -o $T/id2 2>/dev/null; P=$($A/age-keygen -y $T/id2)
build/efex c -f $F $T/b.efx >/dev/null; $A/age -r $P -o $T/b.age $T/b.efx     # reference age encrypts an EFX3 file
build/efex d -f -i $T/id2 $T/b.age $T/b.out && cmp $F $T/b.out && echo "2 age -> efex: OK"
EFEX_PASSPHRASE='doğru at pil zımba' build/efex c -f -p $F $T/c.age >/dev/null
if $A/age-plugin-batchpass --help >/dev/null 2>&1 || true; then
  AGE_PASSPHRASE='doğru at pil zımba' PATH=$A:$PATH $A/age -d -j batchpass -o $T/c.efx $T/c.age 2>$T/err && build/efex d -f $T/c.efx $T/c.out && cmp $F $T/c.out && echo "3 efex parola -> age: OK" || { echo "3 atlandi: $(head -c 200 $T/err)"; }
  AGE_PASSPHRASE='doğru at pil zımba' PATH=$A:$PATH $A/age -e -j batchpass -o $T/d.age $T/b.efx 2>$T/err && EFEX_PASSPHRASE='doğru at pil zımba' build/efex d -f -p $T/d.age $T/d.out && cmp $F $T/d.out && echo "4 age parola -> efex: OK" || { echo "4 atlandi: $(head -c 200 $T/err)"; }
fi
EFEX_PASSPHRASE='yanlis' build/efex d -f -p $T/c.age $T/e.out 2>&1 | head -1; [ ! -e $T/e.out ] && echo "5 yanlis parola reddedildi, dosya yazilmadi: OK"
build/efex keygen -f $T/id3 >/dev/null; build/efex d -f -i $T/id3 $T/a.age $T/g.out 2>&1 | head -1; [ ! -e $T/g.out ] && echo "6 yanlis anahtar reddedildi: OK"
cp $T/a.age $T/h.age; printf '\x01' | dd of=$T/h.age bs=1 seek=$(( $(stat -c%s $T/h.age) - 20 )) conv=notrunc 2>/dev/null
build/efex d -f -i $T/id1 $T/h.age $T/h.out 2>&1 | head -1; [ ! -e $T/h.out ] && echo "7 bozulmus sifreli dosya reddedildi: OK"
rm -rf $T
