#!/bin/bash
# Functional tests for the soul engine (uses a fake qemu-system-x86_64).
# Run after packaging/build-engine.sh:  bash packaging/test-engine.sh
set -u

REPO_ROOT="$(cd "$(dirname "$0")/.." && pwd)"
SOUL="$REPO_ROOT/build/debian/soul"
T="$(mktemp -d)"
DATA="$T/data"; FAKEBIN="$T/fakebin"
LOG="$T/qemu-args.log"; FAKE_ISO="$T/fake.iso"; FAKE_ISO2="$T/fake2.iso"

PASS=0; FAIL=0
ok()   { PASS=$((PASS+1)); echo "PASS: $1"; }
bad()  { FAIL=$((FAIL+1)); echo "FAIL: $1"; }
assert_contains() {
    if grep -qF -- "$2" "$1" 2>/dev/null; then ok "$3"; else bad "$3 (missing '$2' in $1)"; fi
}

trap 'pkill -f "sleep 300" 2>/dev/null; rm -rf "$T"' EXIT

rm -rf "$T"; mkdir -p "$DATA" "$FAKEBIN"
touch "$FAKE_ISO" "$FAKE_ISO2"

# Fake qemu: logs args, emulates -daemonize, writes child pid to -pidfile
cat > "$FAKEBIN/qemu-system-x86_64" <<EOF
#!/bin/bash
prev=""; pidfile=""
for a in "\$@"; do
  if [ "\$prev" = "-pidfile" ]; then pidfile="\$a"; fi
  prev="\$a"
done
echo "ARGS: \$*" >> "$LOG"
if [ -n "\$pidfile" ]; then
  nohup bash -c 'sleep 300' >/dev/null 2>&1 &
  echo "\$!" > "\$pidfile"
fi
exit 0
EOF
chmod +x "$FAKEBIN/qemu-system-x86_64"

export SOUL_DATA_DIR=$DATA
export PATH="$FAKEBIN:$PATH"
unset DISPLAY

echo "=== 1. help ==="
if $SOUL --help >/dev/null 2>&1; then ok "--help exits 0"; else bad "--help exits 0"; fi
$SOUL --help | grep -q -- "--delete" && ok "help documents --delete" || bad "help documents --delete"

echo "=== 2. create with flags ==="
OUT=$($SOUL --create "Test" --cpus 2 --ram 1024 --storage 16 --iso "$FAKE_ISO" 2>&1)
echo "$OUT" | grep -q "with ID 1" && ok "create returns ID 1" || bad "create returns ID 1: $OUT"

echo "=== 3. persistence across processes ==="
python3 - "$DATA/instances.json" <<'PYEOF'
import json, sys
with open(sys.argv[1]) as f:
    d = json.load(f)
i = d["instances"][0]
assert i["id"] == 1 and i["config"]["name"] == "Test"
assert i["config"]["cpu_cores"] == 2 and i["config"]["ram_mb"] == 1024
assert i["config"]["iso_path"].endswith("fake.iso")
print("JSON schema OK")
PYEOF
[ $? -eq 0 ] && ok "instances.json valid with flags persisted" || bad "instances.json schema"
$SOUL --list | grep -qF "[1] Test - Stopped (2 CPU, 1024 MB RAM, ISO: $FAKE_ISO)" \
    && ok "list shows instance in new process" || bad "persistence list"

echo "=== 4. --list --json (pure JSON on stdout) ==="
$SOUL --list --json | python3 -c 'import json,sys; d=json.load(sys.stdin); assert len(d["instances"])==1; print("json list OK")' \
    && ok "--list --json parses" || bad "--list --json parses"

echo "=== 5. --iso update ==="
$SOUL --iso 1 "$FAKE_ISO2" | grep -q "ISO of instance 1 set" && ok "--iso set" || bad "--iso set"
$SOUL --list --json | grep -q "fake2.iso" && ok "iso persisted" || bad "iso persisted"

echo "=== 6. start launches (fake) qemu ==="
rm -f "$LOG"
$SOUL --start 1 | grep -q "Started instance 1" && ok "start ok" || bad "start ok"
sleep 0.3
assert_contains "$LOG" "q35,accel=tcg" "no KVM -> accel=tcg"
assert_contains "$LOG" "-cpu max" "no KVM -> -cpu max"
assert_contains "$LOG" "-cdrom $FAKE_ISO2" "ISO passed as -cdrom"
assert_contains "$LOG" "-boot order=d" "boot order=d"
assert_contains "$LOG" "-display none" "no DISPLAY -> -display none"
assert_contains "$LOG" "-daemonize" "daemonize present"
$SOUL --list --json | python3 -c 'import json,sys; d=json.load(sys.stdin); i=d["instances"][0]; assert i["state"]==2 and i["pid"]>0; print("running OK")' \
    && ok "state=running with pid after start" || bad "state=running with pid"

echo "=== 7. stop kills the VM process ==="
VM_PID=$(python3 -c 'import json; d=json.load(open("'"$DATA"'/instances.json")); print(d["instances"][0]["pid"])')
$SOUL --stop 1 | grep -q "Stopped instance 1" && ok "stop ok" || bad "stop ok"
sleep 0.3
if ps -p "$VM_PID" >/dev/null 2>&1; then bad "vm process killed"; else ok "vm process killed"; fi

echo "=== 8. shell escaping of hostile names ==="
EVIL="evil'; touch $T/pwned; echo '"
$SOUL --create "$EVIL" >/dev/null 2>&1
sleep 0.2
if [ -f "$T/pwned" ]; then bad "shell injection blocked"; else ok "shell injection blocked"; fi
$SOUL --list --json | grep -qF -- "evil'" && ok "hostile name stored intact" || bad "hostile name stored"

echo "=== 9. start without ISO fails clearly and exits non-zero ==="
OUT=$($SOUL --start 2 2>&1); RC=$?
echo "$OUT" | grep -q "no bootable ISO" && ok "missing ISO error message" || bad "missing ISO error: $OUT"
[ "$RC" -ne 0 ] && ok "failed start exits non-zero" || bad "failed start exit code ($RC)"

echo "=== 10. delete ==="
$SOUL --delete 1 | grep -q "Deleted instance 1" && ok "delete ok" || bad "delete ok"

echo "=== 11. --console REPL ==="
printf 'help\ncreate REPL-Instance\nlist\nquit\n' | $SOUL --console > "$T/repl.log" 2>&1
grep -q "REPL-Instance" "$T/repl.log" && ok "repl create+list works" || bad "repl create"

echo ""
echo "=== SUMMARY: $PASS passed, $FAIL failed ==="
[ "$FAIL" -eq 0 ] && echo "ALL TESTS PASSED" || echo "SOME TESTS FAILED"
exit "$FAIL"
