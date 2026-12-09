# HikariSoundEngine

Windows x64 的無介面音效常駐程式，將 FxSound 的 `audiopassthru` 與 `dsp` 包成可以單獨使用的命令列工具。宿主以 AGPL-3.0-or-later 提供；與 1U 透過具名管線交換 JSON，1U 不連結這個倉庫的程式碼。它不安裝驅動、不建立啟動項、不連網，需要先有 FxSound 虛擬播放端點。

版本 1.1.3。1.0.0 已公開（tag `v1.0.0`，對應提交 `a3cd408`）；1.0.1 在其上加入參數變更的交叉淡化、輸出裝置被獨佔時的回報與自動恢復、與有無聲音無關的 `ready` 狀態、不持久化的 `bypass`、只從 System32 載入 DLL，以及只收原始碼與建置檔的來源封存。1.0.2 的程式與 1.0.1 相同，只修正隨元件散布的 `fxvad.inf`：上游倉庫以 LF 存它，微軟簽章目錄收錄的是 CRLF 版；1.0.1 照抄 LF 版，Windows 因而判定驅動套件未簽章、拒絕安裝。1.0.3 的上游播放端點列舉與裝置變化輪詢只看作用中的端點，拔掉的端點讀不到屬性時不再拖垮整份清單；初始化失敗時另以 34 組固定的階段與代碼加有界的系統錯誤碼記錄卡在哪一步，不記任意例外文字與私人路徑。1.0.4 修正 1.0.0 起就有的型別錯誤：啟動時預設播放裝置已被 Windows 切到虛擬聲卡的話，備援角色記錄把 `eConsole` 存成 `false` 而不是 0，接著建立還原快照時讀取失敗、每次都在同一步結束；現在一律存成數字，`Json` 也拒收列舉值，同類寫法編譯不過；這條備援路徑同時記主控台與多媒體角色，退出時兩個都還原到開啟前那台。1.0.5 建立上游音訊物件後立刻寫明不靜音：上游建構子不寫這個旗標、只有官方程式的控制器會寫，留給堆積區殘留時，非零值會跳過所有播放寫入，引擎卻仍回報 `processing`。1.1.0 加入遊戲特調（1U 的「三角洲特调」）：風噪抵消、腳步增強、防炸耳與 −1 dBFS 限幅器，協定升到 2；未開啟時處理鏈與 1.0.5 逐位元組相同。1.1.1 在開著音效時於 Windows 換了輸出裝置後，關閉交還到使用者最後選的那台（1.1.0 以前回到開啟前那台），輸出開不起來時另記一行走了哪條分支、誰拒絕、三種格式。1.1.2 補記啟動步驟與總耗時、請求逾時時主執行緒正在做的事，以及持續啟動中的原因。1.1.3 在重啟時略過已是同一端點的主控台預設寫入，以及五項播放格式相同時的格式重寫。公開狀態以 `SOURCE.txt` 為準。真實音訊的虛擬機驗收與 A4 量測仍為 **NOT RUN**。沒有虛擬裝置時 `run` 在建立宿主、寫檔、寫登錄檔或切換預設裝置之前回 `VIRTUAL_DEVICE_MISSING`。開發機禁止安裝驅動、切換預設播放裝置、向實體裝置播放測試音及建立啟動項。

## 建置

需要 Git、Node.js 24、Visual Studio 2022 MSVC v143 14.44.35207、Windows SDK 與 CMake 3.25 以上。風聲錄音是資料、不在倉庫裡：散布用的建置需要 `assets/delta-wind-refs.bin`（`node tools/pack-wind-refs.mjs <兩段 .f32 所在目錄>` 產生，只收雜湊相符的錄音）；沒有它就加 `-WithoutWindRefs`，其餘功能不受影響，風噪狀態回報 `refsInvalid`。上游子模組固定在 `d8e7a23d37ed5939c2a3090a1c1756c7f2500b17`，必須具有完整提交歷史且沒有本機變更。這個提交包含最後實體輸出消失時的重試處理與 1.2.15 裝置音量修正；這是原始碼證據，硬體行為仍待驗證。

```powershell
git submodule update --init
powershell -NoProfile -ExecutionPolicy Bypass -File build.ps1 -Clean
```

腳本複製兩個上游函式庫到 `build/upstream`，核對並套用 `patches/`，編譯 x64 `/MT`、GUI subsystem、asInvoker、`/Brepro`，執行離線自測後才交付 `dist/HikariSoundEngine.exe` 與 `SHA256SUMS.txt`。自測失敗或超時會使建置失敗。helper 會放在使用者可寫的目錄，所以靜態匯入只許 KnownDLL（ADVAPI32、KERNEL32、ole32、SHELL32、USER32），CFGMGR32 與 WTSAPI32 改為延遲載入，`wWinMain` 第一件事就把 DLL 搜尋限制在 System32；每次建置都由 `tools/verify-distribution.mjs` 檢查匯入表與這個呼叫，不符就建置失敗。`dist/drivers/` 的三個檔案是原上游已簽章檔案，不安裝、不另行簽章；`.sys` 與 `.cat` 原樣複製，`fxvad.inf` 只把行尾還原成簽章時的 CRLF。建置最後用 Windows SDK 的 signtool 以驅動驗證原則核對 `fxvad.inf` 與 `fxvad.sys` 都在簽章目錄內，不在就建置失敗。

## 單獨使用

GUI subsystem 不開黑色視窗；JSON 寫入呼叫者已提供的標準輸出。使用 PowerShell `Start-Process -WindowStyle Hidden -RedirectStandardOutput <檔案>` 可擷取輸出，等待時取得行程物件並呼叫 `.WaitForExit()`。

```text
HikariSoundEngine.exe --version
HikariSoundEngine.exe --self-test
HikariSoundEngine.exe --probe-devices
HikariSoundEngine.exe measure --params <JSON檔> [--rate 48000]
HikariSoundEngine.exe run [--data-dir <絕對目錄>]
HikariSoundEngine.exe stop
HikariSoundEngine.exe status
HikariSoundEngine.exe devices
HikariSoundEngine.exe run --capture-endpoint <虛擬端點ID> --output-endpoint <實體端點ID> --no-default-switch
HikariSoundEngine.exe guard --pid <pid>
```

`--probe-devices` 是額外的唯讀診斷入口，可在引擎未執行時列出端點、格式與三個預設角色，用於安全退出前後比對。`devices` 與 `status` 經管線查詢，沒有執行個體則回 `running:false`。除錯擷取端點必須是唯一的 FxSound 虛擬端點；不接受任意實體擷取裝置。

預設資料目錄是 `%APPDATA%/HikariSoundEngine`。1U 可傳 `%APPDATA%/Hikari-Toolkit/sound-engine`。宿主只寫 `state.json` 與 `logs/engine.log`；讀取一次的 `launch-hint.json` 由呼叫者寫，v1 格式為 `{"writtenAtMs":<UTC Unix毫秒>,"outputId":"<實體端點ID>"}`，只接受 60 秒內且端點目前存在的提示。日誌每份 256 KB，保留兩份輪替；不記錄使用者路徑、端點識別碼或請求參數。

## 管線協定 v2

名稱：`\\.\pipe\Hikari1U.SoundEngine.<工作階段編號>`。JSON Lines，每行最多 65,536 bytes；可選 `id` 是安全整數或最多 128 bytes 的字串，回應保留它。管線拒絕遠端連線、僅本人與 SYSTEM 可存取，名稱已被占用就拒絕啟動；用戶端以 identification SQOS 開啟，伺服器不 impersonate。

```json
{"id":1,"cmd":"hello"}
{"id":2,"cmd":"status"}
{"id":3,"cmd":"apply","params":{"bypass":false,"eq":{"mode":"parametric","preamp":0,"filters":[{"type":"PK","freq":1000,"gain":3,"q":1.4}]} ,"effects":{"clarity":4,"ambience":0,"surround":2,"dynamicBoost":5,"bass":5,"treble":0}}}
{"id":4,"cmd":"set-output","mode":"follow"}
{"id":5,"cmd":"set-output","mode":"fixed","deviceId":"<id>"}
{"id":6,"cmd":"set-buffer","ms":40}
{"id":7,"cmd":"devices"}
{"id":8,"cmd":"subscribe"}
{"id":9,"cmd":"quit"}
```

命令回 `ok` 與相同 `id`，失敗另有 `code` 與 `message`；`apply` 回 `applied` 的實際夾限值。`hello` 回 name、version、protocol（2）、features（`["delta-profile-1"]`）、pid；用戶端一律看 `features` 判斷能力，不看版本號。`status` 包含 state、output、virtual、bufferMs、stats、conflict、applied、delta、lastError。訂閱 ACK 後推 `event:"state"`；未變的狀態不重複推播。未知命令、不合法 JSON／UTF-8／重複键／過深巢狀資料回 BAD_REQUEST；半行請求與寫入有時間上限。

| `state` | 意思 |
| --- | --- |
| `starting` | 音訊物件已建立，這次音訊工作階段的輸出還沒確認初始化成功 |
| `ready` | 輸出已成功初始化、上游正在執行、虛擬裝置是系統預設（`--no-default-switch` 時不要求），但還沒處理過任何音訊。沒有聲音時 loopback 不送封包，會一直停在這裡，屬正常；開啟流程可把它當成就緒（1.0.1 新增） |
| `processing` | 已處理過音訊，輸出可用 |
| `bypassed` | 對比原聲按住中，輸出淡到未處理的輸入；`bypass` 不寫進 `state.json`，重新啟動一律從未旁路開始 |
| `idle-no-device` | 目前沒有可用輸出：沒有實體輸出、虛擬裝置不見、格式不支援、暫停中，或輸出被獨佔；原因看 `lastError.code` |
| `yielded` | 十秒內被別的程式改走預設三次，已退讓 |
| `conflict-official-fxsound` | 官方 FxSound 正在執行 |

同時成立時的優先順序：`yielded`／暫停／官方衝突 > 輸出失敗（`idle-no-device`）> `bypassed` > `processing` > `ready` > `starting`。

輸出裝置初始化的結果由補丁裡的最小掛勾帶回宿主（上游播放端最後一次 `Initialize` 的 HRESULT）。`AUDCLNT_E_DEVICE_IN_USE`（另一個程式獨佔了耳機或喇叭）回報為 `state:"idle-no-device"` 加 `lastError.code:"OUTPUT_EXCLUSIVE_LOCKED"`；其餘初始化失敗維持 `INTERNAL`。這兩種 `lastError` 都額外帶 `hresult`（例如 `"0x8889000A"`）與 `device`（裝置顯示名），日誌只寫碼與 HRESULT。獨佔期間宿主每 2 秒以共享模式探測一次輸出（只 Initialize、不播放），探到可用才請上游重新初始化，因為上游每次重新初始化都會改寫實體裝置的音量；對方放開後約 2 秒內自動恢復處理。其他失敗、以及上游停住卻沒有任何回報時，以 2、4、8、16、30 秒退避重試。新欄位只增加；舊用戶端可忽略 `hresult`、`device` 與 `stats.applyLockMaxUs`。

特調參數 `delta` 為 `{"enabled":bool,"wind":bool,"footstep":0–10 整數,"boom":"off|light|medium|strong"}`，缺省是關閉；`status.delta` 為 `{"wind":{"state","reference","quality","fc","gainDb"},"footstep":{"state"},"limiterWarning"}`，`wind.state` 是 `off`、`loading`、`searching`、`unrecognized`（有聲音但 30 秒還沒找到，照樣繼續找）、`locked`、`paused`、`refsInvalid` 之一，`fc` 與 `gainDb` 只供診斷。特調相關的狀態事件最多每秒一次，只在狀態改變或品質變化超過 0.1 時推送。

效果五項為 0–10，高音 `treble` 為 −100–100（對應 6 kHz、Q 0.7、±8 dB）；preamp ±20 dB。圖形 EQ 使用 `eq.points` 的 1–256 個點，頻率 20–20,000 Hz 且嚴格遞增，增益 ±12 dB；舊欄位 `bands` 拒絕。參數 EQ 最多 128 條，頻率 20–20,000 Hz、增益 ±20 dB、Q 0.1–10。非有限數值與錯誤型別拒絕；未知參數欄位丟棄。`bypass` 仍轉送音訊，輸出淡到未處理的輸入。

參數變更不會產生咔嗒聲：`apply` 的參數與目前完全相同時直接回應，不重建濾波器、不碰音訊，也不重寫 `state.json`。自有段（preamp／EQ／高音）有變時，新濾波器在音訊鎖之外設計，並用最近的輸入歷史預熱（FIR 取完整 16,384 tap 加一個分區、對齊分區邊界；雙二階取最慢極點衰減到 1e-9 所需的長度，上限 65,536 frames），再與舊濾波器做 20 ms 的 sin² 交叉淡化；淡化中又來新的目標會排隊（只留最新的），改回正在淡出的那組則從對稱位置折返。`bypass` 也以同一條 20 ms 淡化切到未處理的輸入，淡化完成後輸出與輸入逐位元組相同；旁路期間處理鏈照常在背後運算，所以放開時淡回的是已穩定的聲音。上游五項效果只在數值改變時才呼叫 setter；音訊鎖內只做指標交換、旗標與這些 setter，`status.stats.applyLockMaxUs` 回報最長持鎖時間。上游效果與限幅器自己在數值改變時會不會咔嗒，屬於上游行為，列入虛擬機清單記錄。

未開特調時的處理順序：自有 preamp／圖形或參數 EQ／高音 → DfxDsp 五項效果／原限幅器；DfxDsp 自己的 EQ 永遠關閉。圖形曲線在對數頻率軸上線性插值 dB，兩端外維持端點增益；以自有 16,384 tap minimum-phase FIR 與 256 frame 分區卷積重現，48 kHz 時額外區塊延遲 5.333 ms，常數曲線走純增益、零曲線不增加延遲。參數 EQ 14 種名稱完全相容目前 1U 預覽；**BP、NO、AP、LSQ、HSQ 刻意沿用 PK 近似**，LS／HS 與預覽相同，依 §16 第二次修訂及使用者最後確認的選擇。向量實際執行唯讀的 1U TypeScript 後匯出並保存來源 SHA256，沒有把私有原始碼編進小程式。

## 遊戲特調

開啟後的順序：清除非有限值 → 風噪抵消（只處理前兩個聲道）→ 自有 preamp／EQ／高音 → 腳步增強 → 防炸耳 → −1 dBFS 限幅器。上游 DfxDsp 整段略過：實測五項效果全 0 時它並不透明（36 frames 延遲；持續大聲的正弦與方波多推約 0.5 dB，殘差約 −25 dB；低於 −10 dBFS 的內容才逐位元相同）。進出特調各以 20 ms 升餘弦交叉淡化，要淡入的一側先暖機 100 ms。

| 階段 | 做法 | 48 kHz 延遲 |
| --- | --- | ---: |
| 風噪抵消 | 錄音已知，模型可以提前算好，直接相減；沒有鎖定時逐位元組不變 | 0 |
| 腳步增強 | 0.1 Hz 電平、最多 11.6 dB、該塊峰值 ≥ −9 dBFS 不放大、0.75 ms 預看限幅 0.966、60 Hz 二階高通 | 36 |
| 防炸耳 | 2 ms 預看、10 ms 保持、0.1 ms 起動、20／250 ms 兩段釋放；輕 −10 dB 4:1、適中 −10.8 dB 10:1、強 −20 dB 4:1；關是真旁路 | 96 |
| 限幅器 | −1 dBFS、1 ms 預看、8 倍內插偵測取樣間峰值；衰減超過 3 dB 的樣本在 0.5 s 內超過兩成就回報 `limiterWarning`，低於一成清除 | 48 |

合計 180 frames（3.75 ms），同時省下上游的 36 frames；`measure` 的 `deltaLatency` 列出各段。時間常數一律按實際取樣率換算，44.1 kHz 以上都可用。

風噪抵消認出遊戲正在播哪一段錄音、播到哪裡，再估計音量、變悶程度（二階低通）與是否正在播，然後相減。識別、對準與估計在一條背景執行緒以 48 kHz 進行；音訊執行緒只把輸入寫進無鎖環形緩衝、照最後一次發布的位置產生模型並相減，不配置、不上鎖、不做 FFT。裝置不是 48 kHz 時只重取樣「分析用的副本」與「模型」，主音訊路徑不經重取樣。四個頻段各有保護：扣完反而大聲超過 1.5 dB 就把該段縮到不再變大聲，超過兩段對不上就全部歸零，輸入為 0 的樣本維持 0。

離線實測（兩段正式錄音，合成腳步、語音、槍聲混音，±100 ppm 漂移、800 Hz 到不套用的低通、±1 dB EQ）：識別 1.65 s 內、風聲殘留 −26.5 dB 以下、腳步能量變化 0.13 dB 以內；不含風聲的樂音、語音、噪聲不鎖定、逐位元組不變；音訊執行緒每塊 99.9 百分位約塊長的 2.3%、零配置，背景約 3% 單核。這些是合成訊號的結果，真實遊戲混音（空間化、音量調整、其他處理）裡能扣多少要以實機為準。

缺幀：`patches/03-capture-gap.patch` 把擷取封包的旗標與裝置位置交給宿主；Windows 回報不連續時，位置差可信就直接跳過缺的幀，不可信就在附近 0.5 s 內重新對準。

`measure` 使用低電平脈衝，在記憶體中走完整處理鏈並回傳 512 個頻點的實際 `gainDb`，不開音訊端點。效果全零與 13 個內置圖形預設分別以 ±0.1 dB 與 30 Hz–16 kHz 最大偏差 ≤1 dB 驗收；實際數字見驗證報告。非線性效果啟用時，脈衝量測只代表所列輸入電平的響應。`latencyFrames` 是離線脈衝起點，不能當成硬體端到端延遲。

## 裝置與退出

宿主沿用上游音訊迴圈，透過掛勾直接指定實體輸出並序列化 DSP 參數與音訊處理。跟隨模式使用最近的系統預設／使用者选择順序；固定輸出消失時等待该端點，跟隨模式可選下一個實體裝置。十秒內三次外部切換預設裝置會退讓，睡眠或解鎖不解除退讓。官方 `FxSound.exe` 執行中時拒絕接管；在執行中出現也停止處理。

接管前保存還原證據並啟動守護；守護核對行程建立時間與映像、等持有的行程控制代碼，新守護已確認就緒才交棒，未完成交棒的異常退出保留復原責任。正常退出、stop、quit、登出與關機會還原仍屬這次接管的預設與音量／靜音；完整成功後不重做，重新接管時記錄新快照，任何角色還原失敗都不標為乾淨退出。未處理例外由守護處理，無法保證 Windows 強制關機來得及完成 COM 還原，需虛擬機驗證。

上游目前只接管 `eConsole`，`eMultimedia` 是否也要接管須依 VM 播放器／遊戲結果決定；通訊角色保持不接管。支援 32-bit float 的 2/4/6/8 聲道與 44.1/48 kHz 整數倍輸出：2 聲道 legacy float 或 mask 0x3、Quad 0x33、5.1 0x3f／0x60f、7.1 0x63f；其他 layout、PCM 及不一致的實際格式會拒絕。上游沒有真正的重取樣器，其他取樣率也拒絕，沒有 ARM64 支援。

## 尚需實測

| 檢查 | 結果 |
| --- | --- |
| 20 / 40 / 80 ms 实際延遲與 underrun | NOT RUN |
| 超過一小時播放的時脈漂移 | NOT RUN |
| 兩分鐘無音訊後 `powercfg /requests` | NOT RUN |
| 只接管 eConsole 是否涵蓋播放器與遊戲 | NOT RUN |
| 插拔、睡眠、远端桌面、關機／登出、異常退出還原 | NOT RUN |
| Win10 / Win11、HVCI、藍牙、7.1、空間音效與反作弊 | NOT RUN |
| 實際播放時切換預設、放開滑桿、按住對比原聲聽不到咔嗒 | NOT RUN（離線瞬態量測見驗證報告） |
| 耳機被其他程式獨佔時回報 `OUTPUT_EXCLUSIVE_LOCKED`，放開後自動恢復 | NOT RUN（測試縫注入見驗證報告） |

40 ms 只是 plan 的暫定標準檔；沒有根據離線結果改延遲、漂移、MMCSS 或音訊迴圈。`stats.underruns` 在尚無可靠量測掛勾時回 `null`，`underrunMeasurementAvailable:false`，不是零次的證明。靜音超過十秒是否需要停實體輸出流，必須由 A4 的睡眠請求實測决定，目前未加入。

## 來源與授權

這是 FxSound 的獨立衍生程式，不是 FxSound 官方產品；FxSound 是 FxSound LLC 的商標。沒有沿用它的產品名稱或圖示；虛擬裝置仍顯示 FxSound 是因為驅動原檔不改。詳見 LICENSE、THIRD-PARTY.md、MODIFICATIONS.md、SOURCE.txt 與 MS-LPL 通知。上游 HRTF 表及舊 DSP 機密聲明的出處不确定性照實保留。來源封存收錄 helper 與釘選上游的全部原始碼與建置檔，只省略與建置無關的上游預編二進位（官方安裝程式、除錯符號、舊驅動與工具），三個隨元件散布的驅動原檔保留；省略清單與判斷依據見 `docs/source-archive.md`。

公開倉庫、推送、對外 tag、Release 與簽章各需使用者逐次授權。散布二進位之前必须公開对应完整原始碼。VM 驗收清單、量測格式與會話 B 的接線說明见 `docs/`。
