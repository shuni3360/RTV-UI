set -eu
sdk=$(cat work.txt)/src/s2sdk/lib/linux64
export LD_LIBRARY_PATH="$sdk"
for f in rtv_ui.so; do
 sha256sum "$f"
 nm -D "$f"|grep ' T CreateInterface'
 readelf -d "$f"|grep -E 'curl|NOW' || true
 python3 - "$f" <<'PY'
import sys
b=open(sys.argv[1],'rb').read()
for name in ['Shuni','RTV UI','0.4']:
 assert name.encode()+bytes([0]) in b
 print(name)
PY
 test "$(nm -D "$f"|grep -c " T CreateInterface$")" -eq 1
 ldd -r "$f" > "$(basename "$f").ldd" 2>&1
 if grep -E 'undefined symbol|not found' "$(basename "$f").ldd"; then exit 1; fi
 echo 'ldd -r PASS'
done
exit 0