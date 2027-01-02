#!/bin/bash
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
# Host test: tools/id4_test/menu.sh, the update by hand, with pretend `ssh` and `on` that work in a folder on this PC.
cd "$(dirname "$0")/.." || exit 1
t=$(mktemp -d); trap 'rm -rf "$t"' EXIT
mkdir -p "$t/bin" "$t/fs/sda1/opt/hmi/data/ID4" "$t/new"; export ROOT=$t
cat > "$t/bin/ssh" <<'S'
#!/bin/bash
exec bash -c "${!#//\/net\/hu-omap\/fs/$ROOT/fs}"
S
cat > "$t/bin/on" <<'S'
#!/bin/bash
shift 2
[ "$1" = mv ] && [ -e "$ROOT/mv-fails" ] && case "$*" in *"$(cat "$ROOT/mv-fails")") exit 1 ;; esac
exec "${@/#\/fs\//$ROOT/fs/}"
S
chmod 755 "$t/bin/ssh" "$t/bin/on"
export PATH=$t/bin:$PATH SOCK=x HOST=root@car
fails=0; check() { if eval "$2"; then :; else echo "FAIL: $1"; fails=$((fails+1)); fi; }
menu() { bash tools/id4_test/menu.sh "$@" > "$t/out" 2>&1; rc=$?; }
D=$t/fs/sda1/opt/hmi/data/ID4/Plugins/NbtAad4
mkdir "$t/new/NbtAad4"; for f in libNbtAad4.so NbtAad4.manifest NbtAad4.xml NbtAad4_ALL_Texts.zip NbtAad4_ALL_Images.zip; do echo "new $f" > "$t/new/NbtAad4/$f"; done
echo 9.9 > "$t/new/NbtAad4/VERSION"

menu install "$t/new/NbtAad4"
check "installed, with its version" '[ $rc = 0 ] && diff -r "$t/new/NbtAad4" "$D" | grep -v "^Only in $D: .installed-by-nbt-aad$" | wc -l | grep -qx 0'
for f in loading crashed keyhold-crashed keyhold-try keyhold-try2; do echo x > "$D/$f"; done; echo x > "$D/no-key-hold"; rm "$t/new/NbtAad4/VERSION"
menu install "$t/new/NbtAad4"
check "again: what had switched itself off gets a new try, the owner's own choice stays" '[ $rc = 0 ] && [ "$(ls "$D" | grep -c "loading\|crashed\|keyhold-")" = 0 ] && [ -e "$D/no-key-hold" ]'
check "a folder without a version leaves no old one" '[ ! -e "$D/VERSION" ]'
echo "newer" > "$t/new/NbtAad4/libNbtAad4.so"; echo libNbtAad4.so > "$t/mv-fails"
menu install "$t/new/NbtAad4"
check "the old file cannot be replaced: said, and not a success" '[ $rc != 0 ] && grep -q "not switched over: libNbtAad4.so. Do not restart" "$t/out" && ! grep -q "^installed" "$t/out"'
echo aa.sh > "$t/mv-fails"; echo prog > "$t/new/prog"; menu install-aa "$t/new/prog"
check "the same for the program and aa.sh" '[ $rc != 0 ] && cmp -s "$D/nbt-aad-id4" "$t/new/prog" && grep -q "not switched over: aa.sh" "$t/out"'
mkdir "$t/new/fw"; echo fw > "$t/new/fw/wifi-firmware.pack"; echo wifi-firmware.pack > "$t/mv-fails"; menu install-wifi "$t/new/prog" "$t/new/fw"
check "and for the adapters' files" '[ $rc != 0 ] && grep -q "not switched over: wifi/wifi-firmware.pack" "$t/out"'
rm "$t/mv-fails"; menu install "$t/new/NbtAad4"; rc0=$rc; menu install-wifi "$t/new/prog" "$t/new/fw"; rc1=$rc; menu install-aa "$t/new/prog"
check "and once more, now all is there" '[ $rc0$rc1$rc = 000 ] && cmp -s "$D/aa.sh" tools/id4_test/aa.sh && cmp -s "$D/wifi/wifi-firmware.pack" "$t/new/fw/wifi-firmware.pack" && ! ls -R "$D" | grep -q "[.]new"'
[ $fails = 0 ] && echo "test_id4_menu_sh: OK" || { echo "test_id4_menu_sh: $fails FAILED"; cat "$t/out"; exit 1; }
