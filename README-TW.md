# CS2 KZ RTV UI · Linux x64 首次安裝

RTV UI 讓玩家預定地圖、投票選出下一張圖，也讓管理員從選單直接換圖。這是伺服器插件，玩家不用自行安裝。介面支援繁體中文、簡體中文、英文。

[插件原始碼](source/) · [建置說明](source/BUILD.md) · [介面素材](panorama/)

## 1. 確認伺服器環境

你需要一台能正常開圖的 CS2 KZ Linux x64 伺服器，以及以下元件：

- Metamod:Source：需支援 KHook，插件介面版本 18。用伺服器主控台輸入 `meta version` 查看版本。
- MultiAddonManager（MAM）：用來掛載 Workshop 介面。在伺服器主控台輸入 `meta list`，確認清單有 MultiAddonManager。
- Linux 系統函式庫 `libcurl-gnutls.so.4`。若主機不提供系統管理權限，請向主機商確認。
- 選用：管理員 `!map` 可用 CS2 Admin、RTV UI 獨立名單，或兩者並用。

本包不含上述元件，也不需要另外安裝 RockTheVote、RTV HUD 或 CS2 Menu API。若已裝其他 RTV 插件，先看 [升級與回滾](UPDATE-TW.md)，不要同時載入兩套。

### 誰能使用 `!map`？

如果使用 [CS2 Admin](https://github.com/FemboyKZ/mm-cs2admin/blob/3.13.0/COMMANDS.md)，預設只有具備 **`g`（換圖）**或 **`z`（Root，全部權限）**的帳號能用。只有其他管理權限並不夠。若伺服器設定了群組或全域權限覆寫，以該設定為準；Root 不受限制。

- `!map`：開啟管理員選圖介面，確認後直接換圖，不經投票。
- `!map kz_lean`：指定地圖直接換圖，權限相同。
- 一般玩家預設可用 `!nominate` 預定、`!rtv` 發起投票，不能用 `!map` 跳過投票。

若使用 CS2 Admin 的本機管理員清單，新增管理員時可在 `game/csgo/cfg/cs2admin/admins_simple.ini` 加入：

```ini
"STEAM_0:1:12345" "g"
```

請把範例換成該玩家的 SteamID。已有管理員帳號時，保留原有權限並加入 `g`，不必為了換圖授予 Root。重啟後分別用有權限的帳號和一般玩家測試。`mm_rtv_status` 的 `admin 1` 只代表已連接 CS2 Admin，不代表每個人都有換圖權限。

### 選用：RTV UI 獨立換圖名單

1. 在 `game/csgo/cfg/rtv_ui/core.cfg` 的 `"Permissions"` 區塊，把 `"LocalMapAdmins" "0"` 改成 `"LocalMapAdmins" "1"`。舊服也可以直接在原本的 `cfg/cs2rtv/core.cfg` 同一區塊加入這一行。
2. 在 `game/csgo/cfg/rtv_ui/admins.txt` 每行填一個 17 位數 SteamID64，不加引號。允許空行及整行 `#`、`//` 註解。空檔、缺檔或任何一行格式錯誤都不授權。
3. 在伺服器主控台執行 `mm_rtv_reload`，再執行 `mm_rtv_status`。核對設定路徑、`LocalMapAdmins: 1`、`loaded: 1` 和 `entries` 人數。移除名單後也要重新載入。

名單只授予 `!map` 選圖和 `!map 完整圖名` 或 `!map Workshop ID` 直換圖單內的地圖，不授予 Root、重載設定或其他管理權限。玩家須通過 Steam 驗證及伺服器白名單檢查。沒裝 CS2 Admin 也能用；兩者並用時，任何一邊授權都可以換圖，已有 CS2 Admin 換圖權限的人由原插件處理。只有 RTV UI 授權的玩家仍可能看到 CS2 Admin 的拒絕訊息，因為兩個插件都會讀取聊天指令，請以實際選單和換圖結果確認。若兩邊都有授權，移出 RTV UI 名單不會取消 CS2 Admin 的權限。

## 2. 下載並掛載介面

在**伺服器主控台**輸入：

```text
mm_download_addon 3864439667
mm_extra_addons
```

第一個指令下載 [Workshop 介面](https://steamcommunity.com/sharedfiles/filedetails/?id=3864439667)。等到出現 `downloaded successfully` 再繼續。第二個指令查看目前的素材清單。下載成功不代表已掛載。

在伺服器啟動時會讀取的 MAM 設定中加入這個 ID。若清單為空，設定如下：

```text
mm_extra_addons "3864439667"
```

若已有其他素材，在原清單末尾加上 `,3864439667` 並保留原有 ID。若已包含該 ID，無需重複加入。儲存設定，下一步停服安裝。

## 3. 安裝插件

1. 停止伺服器，先備份已有的設定和圖單。
2. 解壓 `RTV-UI-0.4-linux.zip`。在伺服器找到 `game/csgo/`，裡面應有 `addons/` 和 `cfg/`。
3. 將壓縮包內 **`game/csgo/` 的內容**複製進伺服器的同一個目錄。不要多建一層 `game/csgo/`，也不必上傳授權或說明文件。已有自訂 `maplist.txt` 或 `core.cfg` 時，先保留原檔。

安裝後的目錄：

```text
game/csgo/
├── addons/
│   ├── metamod/rtv_ui.vdf
│   └── rtv_ui/
│       ├── bin/linuxsteamrt64/rtv_ui.so
│       └── translations/
│           ├── config.txt
│           └── rtv_ui.phrases.txt
└── cfg/
    ├── rtv_ui/core.cfg
    ├── rtv_ui/admins.txt
    └── maplist.txt
```

優先讀取 `cfg/rtv_ui/core.cfg`，只有新檔不存在時才讀舊的 `cfg/cs2rtv/core.cfg`。舊服不要套用新裝預設值蓋掉原設定。

`rtv_ui.so` 是唯一的插件。翻譯檔和日誌都在 `addons/rtv_ui/`。預設圖單包含 384 張 Workshop 地圖，可換成自己的圖單。

## 4. 開服並驗證

開服後在伺服器主控台依序執行：

| 指令 | 正常結果 |
| --- | --- |
| `meta list` | 只有一筆 `RTV UI (0.4) by Shuni`，沒有 `<ERROR>` |
| `mm_extra_addons` | 清單有 `3864439667` |
| `mm_rtv_status` | `renderer=1 assets=1 mode=ui-only`，圖單為 `ready`，張數與你的圖單一致 |

進入遊戲後，在**聊天欄**輸入 `!nominate`、`!nom` 或 `!yd` 開啟預定選單，也可輸入 `!yd kz_lean` 直接預定地圖。用預設設定時，開圖至少 30 秒後輸入 `!rtv`。單人測試時一名符合資格的玩家就能開票。按 **W/S** 選擇、**E** 投票，確認票數更新並在結算後換圖。管理員可以用 `!map` 開啟選圖介面，或用 `!map 地圖名` 直接換圖。

## 5. 遇到問題

- `Unknown command 'mm_rtv_status'`：先看 `meta list`。若有 `<ERROR>`，用 `meta info 編號` 查看對應插件，再核對啟動紀錄、VDF 路徑和相依套件。
- `assets=0`：確認 Workshop 下載成功、ID 已儲存到啟動設定，重啟後再查。若下載被拒絕，先確認工作坊項目可存取。
- `assets=1` 但玩家看不到介面：這只代表伺服器找到素材。請重新連線，檢查玩家端下載與遊戲主控台錯誤。
- `!rtv` 沒開票：檢查 `mm_rtv_status` 的合資格玩家數、門檻和冷卻時間。

本版只使用新版 UI。伺服器偵測到投票介面故障時會取消該次投票，不會依該次結果換圖。
