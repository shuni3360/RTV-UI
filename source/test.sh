set -euo pipefail
u=../../mm-cs2rockthevote/mm-utils
for src in core-src; do
 echo "$src"
 LD_LIBRARY_PATH="$PWD/../../tools/llvm/usr/lib/x86_64-linux-gnu" ../../tools/llvm/usr/bin/clang++-12 -O2 -Icore-src/menu -std=c++20 -Iui -I"$src" -I"$u" live_test.cpp "$u/utils/chat_colors.cpp" -o live_test
 ./live_test ../install/game/csgo/cfg/rtv_ui/core.cfg ../install/game/csgo/cfg/maplist.txt
done
exit 0