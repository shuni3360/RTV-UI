Linux x64. Use a fresh build root, not the installation folder.
Check out https://github.com/FemboyKZ/mm-cs2rockthevote at 9d96a71aeca5d77eff3ec09af9020e8528b39835 (1.12.1) as mm-cs2rockthevote and initialize its recursive submodules. Exact direct pins:
160000 commit 551efc551e811a88370d7d77e9199bc8dbfcde2a	metamod-source
160000 commit 52930afce945006fde6adb3fc600b560f31b4301	mm-utils
160000 commit c31158d444c947c7ba4f3a14a9cf62fed8fa9d88	s2sdk
Original SDK notices are in the pinned dependencies. Renderer uses these same pins; older references in NOTICE.md describe the prototype.
Clone this repository as RTV-UI under the build root. From that root run bash RTV-UI/source/build-pair.sh. Scripts expect AMBuild 2 in tools/ambuild, Clang 12 with libstdc++ 10 under tools/llvm, g++ with C++20 and system libcurl-gnutls.so.4. Core sources overlay the upstream tree in a temporary directory. Outputs: RTV-UI/source/core and RTV-UI/source/rtv_ui.so. Use the supplied maplist.txt instead of the upstream example. Workshop sources are separate; see ../README.md.

Run bash RTV-UI/source/check.sh from the build root. From RTV-UI/source run bash inspect.sh to check the compiled plugin. To run bash test.sh, first extract the 0.4 Linux installation ZIP to RTV-UI/install/ so install/game/csgo/cfg/ contains the supplied test data. The plugin is installed as addons/rtv_ui/bin/linuxsteamrt64/rtv_ui.so. Translations and logs are under addons/rtv_ui/. Configuration uses cfg/rtv_ui/core.cfg with a legacy fallback to cfg/cs2rtv/core.cfg. Local map admins are optional, stored in cfg/rtv_ui/admins.txt. The build script sets the package name and alias to rtv_ui in the temporary upstream checkout.
