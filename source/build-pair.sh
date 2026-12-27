set -eu
export PYTHONPATH="$PWD/tools/ambuild"
export LD_LIBRARY_PATH="$PWD/tools/llvm/usr/lib/x86_64-linux-gnu"
export PATH="$PWD/tools/llvm/usr/bin:$PATH"
export CC=clang-12 CXX=clang++-12
root="$PWD"
export CPLUS_INCLUDE_PATH="$PWD/tools/llvm/usr/include/c++/10:$PWD/tools/llvm/usr/include/x86_64-linux-gnu/c++/10"
export CPATH="$PWD/tools/llvm/usr/include/x86_64-linux-gnu"
export LIBRARY_PATH="$PWD/tools/llvm/usr/lib/x86_64-linux-gnu"
work=$(mktemp -d /var/tmp/tora-build.XXXXXXXX)
echo "$work" > RTV-UI/source/work.txt
mkdir -p "$work/src/build"
tar -C mm-cs2rockthevote --exclude=.git --exclude=./build -cf - . | tar -C "$work/src" -xf -
sed -i 's/"name": "cs2rockthevote"/"name": "rtv_ui"/;s/"alias": "cs2rtv"/"alias": "rtv_ui"/' "$work/src/plugin-metadata.json"
mv "$work/src/translations/cs2rockthevote.phrases.txt" "$work/src/translations/rtv_ui.phrases.txt"
cp -r RTV-UI/source/core-src/. "$work/src/src/"
cp -r RTV-UI/source/ui "$work/src/src/ui"
sed -i 's|cfg/cs2rtv|cfg/rtv_ui|g' "$work/src/PackageScript" "$work/src/configs/core.cfg"
sed -i 's|addons/cs2rockthevote/logs/|addons/rtv_ui/logs/|g;s|CS2 Rock The Vote - Configuration|RTV UI - Configuration|' "$work/src/configs/core.cfg"
sed -i '/"Permissions"$/,/^    {/ { /^    {/a\        // 1 adds SteamID64s from cfg/rtv_ui/admins.txt for !map only.\n        // CS2 Admin retains its existing permissions. 0 disables this extra list.\n        "LocalMapAdmins"        "0"
}' "$work/src/configs/core.cfg"
sed -i '/"src\/cs2rockthevote.cpp",/a\        "src/ui/plugin.cpp",' "$work/src/AMBuilder"
sed -i 's/"-fno-exceptions"/"-fexceptions", "-Wno-invalid-offsetof"/' "$work/src/mm-utils/build/plugin.ambuild"
sed -i 's|return \["-lcurl"\]|return ["/usr/lib/x86_64-linux-gnu/libcurl-gnutls.so.4", "-pthread", "-ldl", "-Wl,-z,defs", "-Wl,-z,now"]|' "$work/src/AMBuildScript"
cd "$work/src/build"
python3 ../configure.py --enable-optimize > "$root/RTV-UI/source/configure.log" 2>&1 || { tail -15 "$root/RTV-UI/source/configure.log"; exit 1; }
python3 -c 'from ambuild2.run import cli_run; cli_run()' -j 4 > "$root/RTV-UI/source/core.log" 2>&1 || { tail -10 "$root/RTV-UI/source/core.log" | cut -c1-240; exit 1; }
mkdir -p "$root/RTV-UI/source/core"; cp -r package/. "$root/RTV-UI/source/core/"
cd "$root/RTV-UI/source"
strip --strip-debug -o rtv_ui.so core/addons/rtv_ui/bin/linuxsteamrt64/rtv_ui.so
tail -3 "$root/RTV-UI/source/core.log"
exit 0

