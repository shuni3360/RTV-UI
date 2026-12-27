# CS2 KZ RTV UI

[Steam Workshop](https://steamcommunity.com/sharedfiles/filedetails/?id=3864439667) · [Linux server download](https://github.com/shuni3360/RTV-UI/releases/tag/0.4) · **0.4**

Browse KZ maps by difficulty, nominate a map, and vote for the next one without leaving the game.

[Download the Linux plugin](https://github.com/shuni3360/RTV-UI/releases/download/0.4/RTV-UI-0.4-linux.zip) · [SHA-256](https://github.com/shuni3360/RTV-UI/releases/download/0.4/RTV-UI-0.4-linux.zip.sha256) · [繁體中文安裝指南](README-TW.md)

## Server plugin source

[Plugin source](source/) | [Build instructions](source/BUILD.md) | [Credits and licenses](source/core-credits.md)

The C++ core and renderer are in `source/core-src/` and `source/ui/`. The Workshop layouts and styles remain in `panorama/`. Download the repository source archive for development or the Linux ZIP for installation.

## First-time installation

You need a working **CS2 KZ server on Linux x64**. Players do not install the server plugin. The [Steam Workshop item](https://steamcommunity.com/sharedfiles/filedetails/?id=3864439667) provides the interface, not the voting logic.

### 1. Check your server

- Run `meta version` in the **server console**. Use Metamod:Source with KHook support and plugin API 18.
- Run `meta list` and check for MultiAddonManager (MAM). Install it first if missing.
- Make sure the server has `libcurl-gnutls.so.4`. For `!map`, use CS2 Admin, the optional local list, or both.

RTV UI does not require a separate RockTheVote, RTV HUD or CS2 Menu API installation. If you already run an RTV plugin, follow `UPDATE-TW.md` in the ZIP rather than loading both.

### Who can use `!map`?

With [CS2 Admin](https://github.com/FemboyKZ/mm-cs2admin/blob/3.13.0/COMMANDS.md), the default permissions are **`g` (Changemap)** or **`z` (Root)**. Being an admin with unrelated permissions is not enough. Group or global overrides can change the required flags; Root always passes.

- `!map` opens the map browser for a direct change, without a vote.
- `!map kz_lean` requests a direct change by name. Both forms require the same permission.
- Regular players can use `!nominate` and `!rtv` under the default settings. They cannot use `!map` to bypass voting.

For a new CS2 Admin account using local files, add a line to `game/csgo/cfg/cs2admin/admins_simple.ini`:

```ini
"STEAM_0:1:12345" "g"
```

Replace the example SteamID with the player's actual SteamID. For an existing admin, retain their other flags and add `g`. Do not grant Root just for map changes. Restart the server and test with an authorized account and a regular player. In `mm_rtv_status`, `admin 1` means the integration is connected, not that everyone has permission.

#### Optional: grant map access without CS2 Admin

1. In `game/csgo/cfg/rtv_ui/core.cfg`, set `"LocalMapAdmins" "1"` inside `"Permissions"`. The default is `0`. On an older server, you can add the key to the existing `cfg/cs2rtv/core.cfg` instead.
2. Add one 17-digit SteamID64 per line to `game/csgo/cfg/rtv_ui/admins.txt` without quotes. Blank lines and full-line `#` or `//` comments are allowed. An invalid line disables the entire local list. Empty or missing lists grant no access.
3. Run `mm_rtv_reload` in the server console, then `mm_rtv_status`. Check the selected config path, `LocalMapAdmins: 1`, `loaded: 1` and the expected number of entries. Reload after removing an ID to revoke local access.

The list grants **only** `!map` and `!map <exact name or Workshop ID>` for maps in the current pool. It does not grant Root, config reload or other CS2 Admin rights. It works without CS2 Admin. With both plugins installed, either source can authorize a map change; CS2 Admin handles players it already authorizes. A local-only player may also see a denial message from CS2 Admin because it independently reads the same chat command. Check the actual result. Local access requires a verified Steam account and respects the server whitelist. If the player has both permissions, removing them from the local file does not remove CS2 Admin access.

### 2. Download and mount the interface

In the **server console**, run:

```text
mm_download_addon 3864439667
mm_extra_addons
```

Wait for `downloaded successfully`. The second command shows your current addon list. Downloading alone does not mount the interface.

In the MAM configuration loaded at startup, set the following if the list is empty:

```text
mm_extra_addons "3864439667"
```

If the list already contains other IDs, append `,3864439667` inside the quotes instead. Keep the other IDs and save the configuration.

### 3. Install the plugin

1. Download **RTV-UI-0.4-linux.zip** from the release assets, not GitHub's automatic source archives.
2. Stop the server and back up existing files. Extract the ZIP. Find the server's `game/csgo/` directory containing `addons/` and `cfg/`.
3. Copy the **contents** of the ZIP's `game/csgo/` into that directory. Do not create a second nested `game/csgo/`. Keep your existing custom map list and configuration. Do not upload the documentation or license files.

Check the paths under `game/csgo/`:

```text
addons/metamod/rtv_ui.vdf
addons/rtv_ui/bin/linuxsteamrt64/rtv_ui.so
addons/rtv_ui/translations/config.txt
addons/rtv_ui/translations/rtv_ui.phrases.txt
cfg/rtv_ui/core.cfg
cfg/rtv_ui/admins.txt
cfg/maplist.txt
```

Settings load from `cfg/rtv_ui/core.cfg` first. Only if it is missing does RTV UI use `cfg/cs2rtv/core.cfg`. Do not overwrite a customized legacy config with the new defaults. The plugin, translations and logs use `addons/rtv_ui/`. There is only one plugin, `rtv_ui.so`. The included map list has 384 Workshop maps; you can use your own.

### 4. Start and test

| Server console | Expected result |
| --- | --- |
| `meta list` | One `RTV UI (0.4) by Shuni` entry, no error |
| `mm_extra_addons` | Includes `3864439667` |
| `mm_rtv_status` | `renderer=1 assets=1 mode=ui-only`, map pool `ready` and the expected map count |

Join the server. In **game chat**, type `!nominate`, `!nom` or `!yd` and choose a map. You can also type `!yd kz_lean` to nominate by name. With the default settings, wait at least 30 seconds after the map starts, then type `!rtv`. One eligible player can start a vote when testing alone. Use **W/S** to select and **E** to vote. Check that the tally updates and the server changes to the winning map after the countdown.

### Troubleshooting

- **Unknown command or plugin error:** Check `meta list`, then `meta info <number>` for the affected entry. Check the server startup log, VDF path and dependencies.
- **`assets=0`:** Check the download result, the saved MAM list and the server restart.
- **`assets=1` but no UI:** The server found the files, but the client may not have them. Reconnect and check the game console for download or layout errors.
- **No vote:** Check the eligible player count, vote threshold and cooldown in `mm_rtv_status`.

The server cancels a vote if it detects a ballot UI failure. There is no fallback menu.

## In game

| Action | What players see |
| --- | --- |
| `!nominate`, `!nom`, `!yd` | Browse maps by tier, see GLOBAL tags, and nominate a map for the next vote. |
| `!rtv` | See the countdown and live vote totals. Use **W / S** to move and **E** to vote. |
| `!map` | Open the map browser for an immediate change, requires CS2 Admin map access or the enabled local list. |

Tier labels keep their colors when a row is selected. The map browser shows the Workshop ID of the selected map, so players can distinguish maps with the same name.

The matching renderer uses each player's CS2 language when available. It supports **English**, **繁體中文** and **简体中文**, with English as the fallback.

## Build the Workshop assets

1. Install CS2 Workshop Tools on Windows and create a local addon named `rtv_ui_release`.
2. Open PowerShell in the repository root and run:

   ```powershell
   .\Build-Windows.ps1 -Live -Cs2Root "C:\Program Files (x86)\Steam\steamapps\common\Counter-Strike Global Offensive"
   ```

   Replace the example path with your CS2 installation folder, which contains both `game` and `content`.
3. Look for `BUILD OK`. The script writes the compiled files to the local addon and saves a copy in `build-output/<timestamp>/compiled-addon/`. It does not publish to Steam.

The two layouts are in [panorama/layout](panorama/layout/custom_game/rtv_ui/) and the matching styles are in [panorama/styles](panorama/styles/custom_game/rtv_ui/). Keep the `custom_game/rtv_ui/` paths and panel IDs intact when editing the appearance.

## Credits and license

Based on [node2024/rtv-hud 0.9.5](https://github.com/node2024/rtv-hud/tree/55dee61ec3e2bef8dbece7339a16d8d38aa0f080). Shuni modified the layouts, styling, tier colors, vote rows, localization fields and build paths.

The Workshop assets are licensed under **AGPL-3.0-or-later**. See [LICENSE](LICENSE) and [NOTICE.md](NOTICE.md).
