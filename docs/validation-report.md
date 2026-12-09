# 本機驗證報告

這份報告不把離線自測當成音訊裝置、驅動或遊戲驗證；所有驗證都沒有安裝驅動、切換預設裝置、向實體裝置播放測試音或建立啟動項。A4 量測仍保留待測。

## 1.1.3（2026-12-09）

來源提交 `c899958d94f5ab1fc05cf54aa677326965be0e34`。在 `bebee9d` 上更新版號後，兩次 `build.ps1 -Clean` 的執行檔逐位元組相同。兩輪離線自測、`HikariDeltaRealtimeTest` 與驅動簽章目錄驗證均通過。上游補丁驗證拒絕 89 項變異，並在還原後通過。

| 檔案 | bytes | SHA-256 |
| --- | ---: | --- |
| 簽前引擎 | 1,762,816 | `f13dbb25abf1776d8cceea7f6c284b68870af426f816d41a5b18ac62b1eaa415` |
| 簽後引擎 | 1,773,320 | `541cf1d8894651185b07ce600f01adf1d05b2ee51ee4da5b3e067a88b1b922ab` |
| 完整對應來源 ZIP | 109,973,753 | `1224c8b423d1f51c82d7120f150da8afd44f768d6014d3da50ec61557b635cd4` |

Authenticode Valid，簽署指紋 `4A52C98165BFE44C65A6E718C75550D650E9C18A`，帶 DigiCert RFC 3161 時間戳。三個驅動檔的 SHA-256 與 1.1.2 一致。來源 ZIP 完整解壓後驗證了 898 檔，清單另記錄略去的 81 個上游預編譯檔。從公開 GitHub Release 讀回的來源 ZIP 與本機相同。[v1.1.3 公開 Release](https://github.com/HikAr131/HikariSoundEngine/releases/tag/v1.1.3)

兩台測試 VM 以正式 1U 3.0.8 驗證了運行中的 1.1.2 更新至 1.1.3，與關閉後的預設播放裝置還原。[VM 驗證紀錄](vm-validation.md#1132026-12-09)

版本提交前，`bebee9d` 的開發機 B′ 實測中，從實體裝置首次開啟會切換一次預設裝置。NVIDIA 即時重放錄製 1U 聲卡時，緩衝由 40 改為 80 再回到 40 ms，全程未發生預設或屬性通知及串流失效。變更後與片尾平均音量均為 −31.0 dBFS，50.167 秒的錄影片段未偵測到靜音。

## 1.1.2（2026-12-07）

引擎提交 `355735e` 從 `43e0fba` 建置，兩次執行 `build.ps1 -Clean` 均通過離線自測、即時性與驅動簽章目錄檢查。簽前檔案 1,744,896 bytes，SHA-256 `301769a11905132c49e3c5243ddd1d8ba22fe37c8d16b5d5178c3fb6a2e4e927`，兩份執行檔逐位元組相同。四種新增日誌涵蓋啟動步驟（含 preflight）、總耗時、請求逾時與長時間啟動中。

正式簽署的執行檔為 1,755,400 bytes，SHA-256 `d03f86a5830efd87bdb1126b33a152841197e87fa49e179bd4659284812c96b6`。Authenticode 為 Valid，指紋 `4A52C98165BFE44C65A6E718C75550D650E9C18A`，附 DigiCert RFC 3161 時間戳。元件協定 2，共十個檔案，沿用 1.1.1 的三個驅動檔。

完整對應來源封存包含 897 個驗證檔案，記錄了 81 個依規則省略的上游預編譯檔。元件 ZIP 為 30,651,523 bytes，SHA-256 `8c277a0aa163d5fcbd0f9b8d085502fc7d1c4edca77d337f9345a955dcfa58f2`。三個公開下載網域的四份檔案都與本機相同。更新清單最低 1U 3.0.5，2,014 bytes，SHA-256 `03c48704184163def095f574439a92f685a2cb8a1c92b568c6518f677d05a5a3`。兩台 VM 的介面驗收見 [虛擬機驗證](vm-validation.md#1122026-12-07)。

[v1.1.2 公開 Release](https://github.com/HikAr131/HikariSoundEngine/releases/tag/v1.1.2) 的來源附件已從公開下載連結讀回，109,962,727 bytes，SHA-256 `88661788d605378451ab2997eac03ea3d6c592f22ea2b82b3ed37a98fc54d4c4`，與本機封存相同。

## 1.1.1（2026-11-29，已簽章並發布：元件清單最低 1U 3.0.5）

- **關閉後交還到最近選的那台**：開著音效時在 Windows 換了輸出裝置，1.1.0 以前關閉後預設回到開啟前那台（兩台測試 VM 以 1.1.0 重現）。現在使用者選了實體裝置，主控台與多媒體兩筆交還紀錄一起換成那台（Windows 把兩個角色綁在一起，只換一筆時另一筆會把兩個角色一起蓋回去，VM 實測到）、音量優先取引擎開始輸出到它之前存的那份，並立刻存檔讓守護進程接得到。事件裡的裝置不在這一輪的清單時重列一次，不再丟掉這次選擇。
- **輸出失敗補記格式**：`Output failure` 之後另起一行 `Output format`，寫上游走的分支、1U 的格式檢查還是 Windows 拒絕、混音／最接近／上游快取三種格式（固定詞與數字）。上游快取是 `WAVEFORMATEX` 的拷貝，只讀基本欄位。接受與拒絕的判斷不變。
- **自測**：`lifecycle` 多一組交還紀錄（兩個角色一起換、音量取存檔那份、FXVAD／音量讀不到／越界／通訊角色不換、重複事件不寫、缺一筆時補上、不超過兩筆），`output-recovery` 多六種分支組合的記錄字串（含同執行緒上 capture 的檢查不算進去、上一次的記錄不帶到下一次結果）。`node tools/verify-upstream.mutations.mjs` 變異全被拒（多 7 項：兩個格式鉤子各刪掉、各換成另一個旗標、各包進條件、移到釋放之前）。
- **外部審查**：codex `gpt-6.2-sol` 動手前找反證（max）一輪，17 條引用全部核到；採納四條（第二個角色被去重漏掉、快照只有一筆、固定輸出就是被選那台時音量會記成上游同步後的值、通知比清單晚一拍被丟），其餘是舊有行為或極窄時序，不改。改完冷讀（high）一輪，9 條引用全部核到；採納五條：新紀錄在重開音訊之前就存檔（停舊串流那段被強制結束時守護才拿得到）、已有存檔音量時本輪讀不到也照記、取報告時字串配置失敗不讓引擎終止、格式字串補上比對會看的每秒位元組與 `cbSize`、守門擋下「格式鉤子被包進條件」；「重試時第二次啟用失敗會記成 mix-first」寫進文件。未採納：切換後一兩百毫秒內就關閉、同一批四次衝突、日誌剛好在兩行之間輪替（都要極窄的時序）。`node tools/verify-upstream.mutations.mjs` 最後為 74 項變異全被拒。

## 1.1.0（2026-11-24，未簽章、未發布）

《三角洲行動》特調：風噪抵消、參數 EQ、腳步增強、防炸耳、−1 dBFS 輸出限幅；協定 2、`features: ["delta-profile-1"]`。附帶上游補丁 03（缺幀回報）與 04（工作執行緒沒停就不釋放物件）。

- **先量 FxSound 那一段透不透明**：五個效果全為 0 時延遲 36 幀、持續大聲 +0.5 dB、殘差 −25 dB，不透明。所以特調開著時整段略過，切換時兩條路徑先並行 100 ms、再交叉淡化 20 ms。兩條路徑（差 144 幀）與原聲（差 180 幀）的延遲不另外補齊，那 20 ms 有一點梳狀濾波；自測逐樣本量二階差分，沒有咔嗒。
- **延遲**：特調加 180 幀（3.75 ms：腳步 36、防炸耳 96、限幅 48），省下上游的 36 幀；風噪抵消是因果的、0 延遲，只有分析副本與模型會重取樣。
- **風噪抵消**（自測，素材取自發布的兩段錄音）：十種情境全在 1.64～1.65 s 鎖定，殘留 −26.5～−55.1 dB（合成素材最差 −17.9 dB），整段腳步變化 ≤ 0.13 dB，**逐一**量每一步最差 0.73 dB；停風 2 s 內歸零；已知與未知缺幀 1 s 內恢復；沒有任何通報的滑位（±10 ms、±50 ms、187 ms，安靜與嘈雜）1 s 內恢復、2 秒的跳位 3.5 s 內；缺口之後那一瞬剛好有槍聲也在 1 s 內；風突然小 20 dB 不會把舊增益再套上去；四種沒有風的聲音各 20 s 不誤鎖、輸出逐位元相同；44.1／48／96 kHz 都過。
- **時間軸**：音訊端與追蹤端數同樣的幀。追蹤執行緒停 2、3（每塊再掉 5 幀，缺幀多到清單放不下）、6.5、12 s 之後，風照樣扣得掉（≤ −15 dB，48 與 44.1 kHz）；長度不明的斷點之前找到、音訊端還沒讀到的鎖定不會被用；裝置閒置 0.5 s 以上或上游換了工作執行緒，視為長度不明的斷點。
- **素材**：`delta-wind-refs.bin` 28,506,476 bytes，SHA-256 `814a1fa0b65caa5443e317a70c81d06fe421bc578e104474f687490f83dec183`；載入還原的 float32 逐位元等於原始錄音（編進去的 SHA-256 就是 float32 的），所以沒有另測「int16 與 float32 相差多少」。任一位元不對就不用；別的程式暫時開著檔案時約 30 秒內重試。錄音不在 git 裡，沒有錄音的來源樹以 `-WithoutWindRefs` 建置。
- **即時性**（`HikariDeltaRealtimeTest`，開發機）：10 ms 區塊 p99.9 約 214 µs（2.1%），平均 1.4%，追蹤執行緒約 2% 一核，音訊執行緒零配置。
- **幾個取值**：`presencePower` 2.5e-6（−20 dB 的風也要找得到）；對準門檻 0.2，誤鎖由鎖定確認擋；位置與速率由一個迴圈一起追，4 s 重新對準只當保險；有效頻帶不足時沿用目前的低通、以它求最小平方的增益；限幅過度的統計窗 0.5 s。
- **外部審查**：codex `gpt-6.2-sol` 冷讀（high）與找反證（max）各一輪，引用全部核到。採納並修：時間軸在追蹤落後時分歧、舊鎖定越過斷點、新工作執行緒與閒置之後沒有斷點、背景例外後仍繼續扣、素材暫時讀不到就永久停用、循環接點的指紋錯位、狀態與素材編號分開發布、CMake 混進本機探針、四處測試會假綠。未採納：路徑延遲不補齊（20 ms 淡化、無咔嗒，文件改成照實寫）、bypass 原樣送出非有限值（那就是原聲）、補丁 04 逾時後不回收物件（寧可洩漏也不在執行緒還在用時釋放）、關閉時同步 `Stop()` 卡住（上游既有，與本次無關）、腳步增強 2 ms 起音內仍有增益（plan 常數，後面有防炸耳與限幅）。滑位恢復改了重新鎖定的規則，另做一次冷讀（high，10 條引用全核到）：採納四條——局部搜尋的視窗尾端拿到過期的音量，剛好有槍聲就認不回來（補測試重現，68 個組合裡 26 個超過 1 s，修後剩 1 個）；斷點之後仍帶著嚴格期；兩處測試斷言補強。未採納：確認用的模型可能是另一段素材的（通過代表它真的解釋得了輸入，之後會重新擬合）、重播更新了平常音量（只看輸入音量、與對位無關）、回填讀到斷點前（只進 begin 才用的長統計）、滑位同時改成單聲道（原本的追蹤也不分，假設前提）、隆隆聲測試沒驗相關值（撤掉例外會打紅）。

實跑證據（2026-11-24，開發機，未安裝驅動、未碰真實音訊裝置）：

- `node tools/audit-source.mjs`、`node tools/verify-upstream.mjs` 通過，`node tools/verify-upstream.mutations.mjs` 67 項變異全被拒、原檔還原，`node --test tools/source-archive-policy.test.mjs` 5 項通過。
- 離線自測通過（`audioDevicesTouched:false`）；撤掉七項修法（長丟幀不計、缺幀清單滿了就丟、舊鎖定照收、接點複製開頭、不重試、閒置算連續、忽略停止）各自打紅在預期那條。滑位恢復另撤十一處（不在附近找、找到不確認、確認恆真、跳位仍一律拒絕、不嚴格、嚴格只看相關、永遠嚴格、斷點之後仍嚴格、確認時忘了低通延遲、視窗尾端用過期的音量、子區塊邊界差一）也各自打紅。
- `build.ps1 -Clean` 連續兩次退出 0，執行檔逐位元組相同。靜態匯入仍只有 ADVAPI32、KERNEL32、OLE32、SHELL32、USER32，延遲載入 CFGMGR32、WTSAPI32；`driverCatalogVerified:true`。
- 兩台測試 VM 的結果見 `vm-validation.md`「第四輪」。

真實遊戲裡的風聲、不同音效卡與耳機的聽感、反作弊只有內測能證明。

## 1.0.5（2026-11-04）

1U 的音效診斷裡有一類一直判不出來：使用者報「开启后没有声音，关闭后才恢复」，引擎卻是 `processing`、音量正常、沒靜音、沒有 `Output failure`。這次查到的頭號原因：上游 `AudioPassthruPrivate` 的建構子不寫 `bool mute_`，它有使用者提供的建構子，所以 `new AudioPassthruPrivate()` 不會歸零；`threadWorker` 只在 `!mute_` 時才呼叫 `sndDevicesDoPlayback`。官方程式的 `FxController` 會呼叫 `mute(false)`，這個宿主從來沒有呼叫過，值就是堆積區留下的內容。非零時所有播放寫入都被跳過，DSP 照跑，`processing` 只看 `audioFrames` 與裝置可用旗標，所以狀態與日誌看不出異常。這仍是假設：現場沒有能直接看到這個旗標的資料。

- 修正：所有音訊物件都經 `createAudioPassthru()` 建立，建好立刻 `mute(false)`，先於 `init()` 與第一次處理執行緒。不改上游程式。
- 自測：新增 `audio-passthru`，把釋放前填滿 0x41 的區塊留給下一次配置，重試到新物件真的落在那塊上（以同樣沒寫入的 `p_dfx_dsp_` 當見證），再要求 `mute_` 為 0；一直打不中就算失敗，不會空轉通過。測試不解構上游物件，因為解構會還原 Windows 預設裝置。先只加測試不修程式時失敗（`A new audio object can start muted`），加上修正後通過。

實跑證據（2026-11-04，開發機，未安裝驅動、未碰真實音訊裝置）：

- 已簽署 1.0.4 的雜湊等於 1U 釘值。同一次建置的 `AudioPassthruPrivate.obj` 反組譯（MSVC 14.44、`/MT`、Release）：建構子不寫 `+0x438`，`mute()` 才寫；處理迴圈 `cmp byte ptr [rbx+438h],dil` 後 `jne` 跳過 `sndDevicesDoPlayback`。
- 另以引擎原始碼的暫存副本量測（真 JSON、真 DSP、真列舉讀取；假端點清單，寫預設與音量的函式改成空的，配置後立刻結束，不呼叫上游 `init`），讀新物件的 `+0x438`：修正前第一次配置 400 次有 9 次非零（都是自訂 EQ，8 次在固定輸出）；模擬 `set-buffer` 的第二次配置 200 次有 82 次非零，值多是 JSON 與 GUID 文字殘留；先放 0x41 的對照組讀到 65。修正後兩條路各 200 次全為 0。這個副本沒有上游初始化的配置流量，比例只能證明碰得到，不能當現場比例。
- 找反證一輪（codex `gpt-6.1-sol` max）：35 條引用全部核到，沒有找到把 `mute_` 寫成 0 的路徑或會讓這個解釋失效的現象，但明確指出這不等於現場根因；`processing` 連全零的包也會計，所以也不能排除路由或輸入問題；持續 `ready` 不是這個機制；診斷只量端點音量，沒量引擎自己的音訊工作階段。修法沒有找到副作用。
- `node tools/audit-source.mjs` 通過（85 個檔案）；建置腳本套用補丁後 `node tools/verify-upstream.mjs` 通過，`node tools/verify-upstream.mutations.mjs` 58 項變異全被拒、原檔還原；`node --test tools/source-archive-policy.test.mjs` 通過。
- 連續兩次 `build.ps1 -Clean` 都退出 0，離線自測通過（`audioDevicesTouched:false`），兩次執行檔位元組相同。執行檔未簽章 1,314,304 bytes，SHA256 `0e37ff1733a39c772f8ad67943949040772e76c6929e2525b7cab792e94650d1`；簽章後雜湊會變。`--version` 回報 `1.0.5`、protocol 1。
- 三個驅動檔與 1.0.4 位元組相同，`node tools/verify-distribution.mjs` 回報 `driverCatalogVerified:true`。

真實音訊仍要在虛擬機或內測機驗收。1.0.5 是否修好，看開著音效、放著影片上傳的診斷：虛擬聲卡與輸出裝置 `peak` 都大於 0 而使用者仍沒聲，往裝置與工作階段查；虛擬聲卡大於 0、輸出裝置為 0，就不是這個原因，要再查引擎。

## 1.0.4（2026-10-09）

1.0.3 上線當天，1U 2.8.2 回來三台（Windows 10 19045 兩台、Windows 11 22631 一台，三種不同的播放裝置）的音效診斷，每次開啟都在同一步結束，日誌是 `Clean shutdown` 之後緊接 `Startup failure recovery RECOVERY_SNAPSHOT_FAILED 0x00000000`。原因是建構子的兩處備援角色記錄：1U 啟用虛擬聲卡後，Windows 常把預設播放裝置自動切到虛擬聲卡，引擎此時找不到實體預設，就用 launch hint 或所選輸出補一筆主控台角色，寫法是 `{"role", eConsole}`。`Json` 的數字建構只收算術型別，列舉於是轉成 `bool`，存成 `"role": false`；啟動走到建立還原快照時以 `asNumber()` 讀回，拋出 `Expected number`，每次都停在這一步。1.0.0 到 1.0.3 都有這兩行。

- 修正：兩處改成 `static_cast<unsigned>(eConsole)`；`Json` 另以刪除的建構子拒收任何列舉值，同類寫法會在編譯時失敗。先只加這道檢查而不修程式時，兩處都編譯失敗（MSVC C2280，一次回報一處），證明檢查打得到；生命週期自測另以 `static_assert` 鎖住「列舉不能直接變成 Json」，並核對主控台角色記錄寫出再讀回是數字。
- 診斷時曾假設是「預設裝置音量讀不到」並寫了重試與略過，找反證審查指出上述型別錯誤，獨立小程式實測 `Json::object({{"role", eConsole}})` 輸出 `{"role":false}`、讀取拋 `Expected number`；該重試與略過沒有發布，只留在 `archive/recovery-volume-tolerance` 作紀錄。
- 這條路徑以前從未成功跑過，修好後原本只記主控台角色；使用者 10-09 定一併記多媒體角色：`fallbackRoleRecords` 同時寫主控台與多媒體兩筆，退出時兩個角色都還原到開啟前那台。自測以實際函式產生的兩筆記錄跑快照，兩個角色都選到那台裝置；只留主控台時自測失敗（`Lifecycle test failed`）。1U 2.8.3 另在停用節點前把仍留在虛擬聲卡的角色交還實體裝置。

實跑證據（2026-10-09，開發機，未安裝驅動、未碰真實音訊裝置）：

- `node tools/audit-source.mjs` 通過（84 個檔案）；建置腳本套用補丁後 `node tools/verify-upstream.mjs` 通過，`node tools/verify-upstream.mutations.mjs` 58 項變異全被拒、原檔還原；`node --test tools/source-archive-policy.test.mjs` 5 項通過。
- 連續兩次 `build.ps1 -Clean` 都退出 0，離線自測通過（`audioDevicesTouched:false`），`node tools/verify-distribution.mjs` 回報 `cleanBuildsIdentical:true`。執行檔未簽章 1,313,792 bytes，SHA256 `538b678211e6b31216afea9e55525e88bf0c4441a27316c4857eb51c1f4ae98f`；簽章後雜湊會變。`--version` 回報 `1.0.4`、protocol 1。
- 三個驅動檔與 1.0.3 位元組相同，`fxvad.inf` 與 `fxvad.sys` 仍由簽章目錄核對通過。

真實音訊、驅動與啟動仍要在虛擬機或內測機驗收；1.0.4 是否修好這批啟動失敗，以現場日誌是否還出現 `recovery RECOVERY_SNAPSHOT_FAILED` 為準。

## 1.0.3（2026-10-09）

1U 2.8.1／2.8.2 的現場診斷顯示，1.0.2 在多台電腦（Windows 10 19045 到 Windows 11 26300）上被 1U 啟動後不到兩秒就自行結束；日誌只有 `Clean shutdown`、沒有 `Engine initialized`，1U 的八秒等待因而以 `SOUND_ENGINE_NOT_RUNNING` 收場，自動重試與重開機都一樣。1.0.2 不記錄初始化在哪一步失敗，所以真因還判不出來。1.0.3 包含提交 `dad0767` 的兩件事：

- 上游第二個補丁（`patches/02-active-endpoint-enumeration.patch`）讓播放端點列舉與裝置變化輪詢只看作用中的端點，拔掉的端點讀不到屬性時不再讓整份輸出清單失敗；預設端點 `GetId` 改為檢查它自己的結果。這是頭號嫌疑的修正，尚未在現場證實就是真因。
- 初始化失敗時以 34 組固定的階段與代碼加有界的系統錯誤碼寫一行 `Startup failure <stage> <CODE> 0x…`，不記任意例外文字與私人路徑；1U 2.8.2 起的音效診斷會收這一行。

發布前另對「拔掉的端點」這個假設做了一輪獨立的找反證審查：它列出 GetAll 以外仍可在 `Engine initialized` 之前退出的路徑（管道建立、守護程式、裝置通知、狀態寫入、上游輸出選擇等），新記錄都會標出階段；只有上游以名稱判讀裝置那段失敗時，記錄停在 `OUTPUT_SELECTION_FAILED` 而沒有原始 HRESULT。審查沒有找到 1.0.3 在正常輸入下會出錯的地方。

實跑證據（2026-10-09，開發機，未安裝驅動、未碰真實音訊裝置）：

- `node tools/audit-source.mjs` 通過（84 個檔案）；建置腳本套用補丁後 `node tools/verify-upstream.mjs` 通過，`node tools/verify-upstream.mutations.mjs` 58 項變異全被拒、原檔還原；`node --test tools/source-archive-policy.test.mjs` 5 項通過。
- 連續兩次 `build.ps1 -Clean` 都退出 0，離線自測通過（`audioDevicesTouched:false`），`node tools/verify-distribution.mjs` 回報 `cleanBuildsIdentical:true`。執行檔未簽章 1,311,744 bytes，SHA256 `e495ec054456fd22c53b27e813dde9a88057bb9f0480a496d9f5884b6f60e6ce`；簽章後雜湊會變。`--version` 回報 `1.0.3`、protocol 1。
- 三個驅動檔與 1.0.2 位元組相同，`fxvad.inf` 與 `fxvad.sys` 仍由簽章目錄核對通過。

真實音訊、驅動與啟動仍要在虛擬機或內測機驗收；1.0.3 是否修好啟動失敗，以下一批現場日誌是否還出現 `Startup failure`、出現在哪一步為準。

## 1.0.2 修正（2026-10-05）

1.0.1 散布的 `fxvad.inf` 是上游倉庫裡的 LF 版，但微軟簽章目錄收錄的是同一內容的 CRLF 版。Windows 因此把整個驅動套件判為未簽章，1U 以非互動方式安裝時一律被拒，內測回報兩台 Win11 都裝不上虛擬聲卡。1.0.2 的程式與 1.0.1 相同，只改兩件事：

- `build.ps1` 原樣複製 `.sys` 與 `.cat`，`fxvad.inf` 只把 LF 還原成 CRLF；上游檔案若已含 CR 就讓建置失敗，不重複轉換。
- `tools/verify-distribution.mjs` 要求 `fxvad.inf` 等於上游還原 CRLF 後的位元組，並用 Windows SDK 的 signtool 以 Plug and Play 的驅動驗證原則（`/pg {F750E6C3-38EE-11D1-85E5-00C04FC295EE}`）核對 `fxvad.inf` 與 `fxvad.sys` 都在簽章目錄內，不在就讓建置失敗。

實跑證據：

- 對 1.0.1 散布的 INF 執行 `signtool verify /pg <驅動原則> /c fxvadntamd64.cat fxvad.inf`，結果為 `File not found in the specified catalog`；同一內容換成 CRLF 後驗證成功，`fxvad.sys` 也驗證成功。
- 變異驗證：把 LF 版放回 `dist/drivers`，建置驗證失敗（`Driver original was modified: fxvad.inf`）；再拿掉位元組比對那一層，簽章目錄核對仍然擋下（`Driver file is not covered by the signed catalog: fxvad.inf`）；放回 CRLF 版的對照組通過。
- 連續兩次 `build.ps1 -Clean` 都退出 0，完整自測通過。執行檔逐位元組相同：未簽章 1,285,120 bytes，SHA256 `d5a608e9dab16a308467f9e08bdaabfafdb2594cbdfef02de23c2ed1adecbc11`；簽章後雜湊會變。
- `fxvad.inf` 現為 5,334 bytes，SHA256 `ba175cfddd91b87bdda3f1df2a70249e1742e846b843381eb0438b70f91a110a`；`.sys` 與 `.cat` 的雜湊和 1.0.1 相同。

開發機仍然不安裝驅動，所以「Windows 實際接受這個套件」要到虛擬機上第一次開啟音效增強時才算驗證過。

## 1.0.1 補做（2026-10-04）

1.0.0（`a3cd408`）之後補了三件事：參數變更不再咔嗒、輸出裝置被獨佔時回報並自動恢復、來源封存只收原始碼與建置檔。主會話另外追加三件：新增 `ready` 狀態、`bypass` 不持久化、非 KnownDLL 改延遲載入並限制 DLL 搜尋路徑。1.0.0 後來已由會話 B 公開並以 1U 憑證簽章；1.0.1 是新版本號，不改寫 `v1.0.0`。

### 切換參數的瞬態

自測 `transition` 在串流中途切換參數，量輸出與「兩個穩態結果按同一條淡化曲線混合」的理想值之差。兩個穩態結果是同一段輸入分別一直套用舊參數、一直套用新參數的輸出。輸入為 48 kHz 雙聲道，正弦峰值 0.05（線性滿刻度），白噪音均勻分布於 ±0.05。切換點在第 1 秒，區塊 441 frames，所以淡化會在區塊中間開始與結束。

- 自有段（preamp／EQ／高音）在淡化處直接比對，門檻 ≤1e-6。
- 完整鏈（含上游效果與限幅器）的效果全 0、電平低於限幅，所以上游等於固定增益加 36 frames 預讀延遲；理想值的淡化曲線同樣後移 36 frames，門檻 ≤1e-5（float 捨入等級）。
- 同一度量套在舊做法（換上冷啟動的新濾波器、不淡化）上，結果必須大於自有段門檻的 1000 倍，證明這個度量看得見咔嗒聲。

| 切換 | 自有段最大誤差 | 完整鏈最大誤差（100 Hz／1 kHz／6 kHz／噪音） | 舊做法同一度量（同順序） |
| --- | --- | --- | --- |
| (a) 圖形→圖形（1UBassBoost→1UVoice） | 0 | 7.45e-9／7.45e-9／7.45e-9／7.45e-9 | 0.0631／0.0550／0.0488／0.0577 |
| (b) 參數→參數（三條濾波器，兩組不同） | 0 | 7.45e-9／3.73e-9／3.73e-9／7.45e-9 | 0.0227／0.0338／0.0241／0.0321 |
| (c) 圖形→參數 | 0 | 7.45e-9／7.45e-9／3.73e-9／7.45e-9 | 0.142／0.106／0.0162／0.104 |
| (c) 參數→圖形 | 0 | 7.45e-9／7.45e-9／3.73e-9／7.45e-9 | 0.0983／0.0824／0.0316／0.0778 |
| (d) bypass 按下，半秒後放開（帶清晰度 4、環繞 2） | — | 0／0／0／0 | 0.106／0.0297／0.125／0.148 |
| (e) 中途兩次套用完全相同的參數 | — | 與不套用逐位元組相同 | — |

(e) 另外核對：沒有建新濾波器、上游 setter 呼叫次數不變、沒有任何過渡紀錄。bypass 淡化完成後到放開之前的輸出與輸入逐位元組相同。

其他情境：

- 折返：淡化進行到三分之一時改回原參數；排隊：淡化中來第三組參數；替換：排隊中的參數又被更新的取代。三者的自有段誤差都是 0。
- 實際執行緒：另開一條執行緒以 480 frames 區塊持續處理，主執行緒在它運作時套用 8 次參數。依記錄的起點 frame 重算理想值，各次建置的最大誤差在 7.45e-9 到 1.12e-8 之間（float 捨入）；每次第一次持鎖檢查時新濾波器都已追上，重試 0 次。
- 鎖外追趕：新濾波器預熱完之後，串流又前進 1000 frames 才安裝。它從歷史追上後，自有段誤差仍是 0；落後超出歷史容量時則正確回報追不上，由 apply 改為重建再預熱。追趕一律在音訊鎖外進行。
- 44.1 kHz 雙聲道（淡化 882 frames）與 48 kHz 8 聲道：自有段誤差 0。
- 只記錄、不設門檻：20 Hz、Q 10、+20 dB 的共振響鈴比 1.37 秒的歷史還長，預熱只能近似。切到 +14 dB 時殘差 3.74e-5，峰值 0.0551（約 −63 dB）。

保真度重跑結果與 1.0.0 完全相同：13 個內置預設最大 0.105548 dB（逐個數字不變）、效果全 0 平直 8.51406e-7 dB、參數 EQ 14,336 點 ≤0.1 dB。

### 持鎖時間與淡化長度

淡化 20 ms（48 kHz 960 frames、44.1 kHz 882 frames），曲線 sin²。理由：10 ms 對 50 Hz 只有半個週期，大幅度低頻 EQ 變化在這麼短的窗內仍可能聽成一聲「嗒」；超過 30 ms，放開滑桿後的變化會開始顯得拖，圖形與參數互切時兩路延遲差（5.3 ms）造成的短暫梳狀也拉得更長。兩路信號高度相關，所以用等增益曲線，不用等功率曲線（後者會在中段鼓起約 3 dB）。

| apply 種類 | 最長持鎖 | 鎖內做什麼 |
| --- | --- | --- |
| 只改 EQ（自測全部 EQ 切換與實際執行緒情境） | 0.5 µs（4,700 個執行緒週期） | 指標交換、旗標 |
| 改一個效果 | 102 µs | 該效果的上游 setter（會寫登錄檔） |
| 五個效果全改 | 543 µs | 五個上游 setter |

以上取自最終建置；各次建置之間只差幾個百分點（只改 EQ 為 0.3–0.7 µs）。

濾波器設計與預熱都在鎖外；自測要求只改 EQ 的 apply 持鎖不超過 2,000,000 個執行緒週期（以執行緒週期計，排除被搶占的時間）。上游 DSP 不是執行緒安全的，所以 setter 仍在鎖內，只呼叫值有變的那幾個。執行期 `status.stats.applyLockMaxUs` 回報同一個數字。

### 獨佔回報與恢復

- 分類：`AUDCLNT_E_DEVICE_IN_USE` → `OUTPUT_EXCLUSIVE_LOCKED`；`S_OK`、`S_FALSE` 視為成功；`AUDCLNT_E_UNSUPPORTED_FORMAT`、`AUDCLNT_E_DEVICE_INVALIDATED`、`AUDCLNT_E_SERVICE_NOT_RUNNING`、`E_FAIL`、`E_OUTOFMEMORY` → `INTERNAL`。HRESULT 格式為 `0x8889000A`、`0x80004005` 這種八位大寫十六進位。
- 測試縫：自測直接呼叫上游所用的掛勾入口 `hikariOnPlaybackInitializeResult` 注入 `AUDCLNT_E_DEVICE_IN_USE`。核對：state 對應為 `idle-no-device`；`lastError` 的 code、message、`hresult`、`device` 與 `ok:false` 逐字吻合；早於基準點的回報會被忽略。
- 重試：模擬 60 秒獨佔，探測剛好 30 次、間隔都是 2000 ms，期間沒有一次讓上游重新初始化；上游沒停住時不做任何事。探到可用時只觸發一次重新初始化，之後成功回報清掉錯誤，state 回到 starting／processing。
- 其他失敗：退避間隔 2、4、8、16、30、30 秒；類別改變時重新起算，同類別換 HRESULT 不重新起算。上游停住但沒有任何回報時，同樣退避，而且不產生 lastError。
- 補丁驗證：`tools/verify-upstream.mjs` 釘住掛勾只出現一次，位置在播放端最後一次 `Initialize` 與 `CoTaskMemFree(pClosestMatch)` 之後、標記裝置不可用的失敗分支之前。`tools/verify-upstream.mutations.mjs` 共 42 個變異全部被拒（原 33 個加新掛勾 9 個），還原後通過。

### 就緒狀態、旁路不持久化、DLL 載入

這三件是主會話核查會話 B 之後追加的，一起放進 1.0.1：

- `ready`：自測窮舉就緒條件的 16 種組合（輸出已初始化、上游沒停住、虛擬裝置是預設或指定不切預設），剛好 3 種成立。狀態對應依序是：輸出失敗 > `bypassed` > `processing` > `ready` > `starting`。
- 旁路不持久化：`bypass:true` 的參數寫成狀態檔時變成 `false`、其餘欄位逐字不變；1.0.0 風格、帶 `bypass:true` 的狀態檔讀回時也是 `false`。
- DLL 載入：建置時的匯入表檢查結果，靜態匯入為 advapi32、kernel32、ole32、shell32、user32，五個都在本機 KnownDLLs 清單內；延遲載入為 cfgmgr32、wtsapi32；KERNEL32 匯入表裡有 `SetDefaultDllDirectories`，原始碼裡它是 `wWinMain` 的第一個敘述。`build.ps1` 每次建置都跑這項檢查。

### 自測的變異驗證

自測本身也做了變異驗證：撤掉修正後必須打紅，報錯指得出原因，還原後重新建置全綠。

- 第 1 項 5/5（在最終程式碼上重跑）：冷啟動不預熱、不淡化直接換、bypass 瞬切、每次 apply 都重寫 setter、追趕時不吃歷史。
- 第 2 項 4/4：獨佔被分成 INTERNAL、探測改成每秒、仍獨佔卻觸發重新初始化、郵箱不認基準點。
- 追加三件 6/6：就緒不看上游是否停住、就緒顯示成 starting、旁路寫進狀態檔、旁路從狀態檔讀回、WTSAPI32 改回靜態匯入（建置被匯入表檢查擋下）、拿掉 DLL 搜尋限制。

### 來源封存

- 大小：瘦身後的 ZIP 約 110 MB（1.0.0 為 302,330,813 bytes），解壓後約 149 MB。
- 收錄與省略：manifest 收錄 849 個檔，三個驅動原檔保留。省略 81 個與建置無關的上游預編二進位，共 333,313,096 bytes：官方安裝程式 2 個、`FxSound.pdb` 4 個、`fxdiag.exe` 3 個、`Installer/` 底下的舊驅動與安裝工具 69 個、`fxmcp` 的 `.syso` 3 個。`SOURCE-ARCHIVE.json` 逐一記下它們的路徑、大小與 git blob ID。
- ZIP 格式：851 個項目，路徑全用正斜線，反斜線 0 個。
- 從瘦身 ZIP 實際驗證：在不屬於任何 git 倉庫的暫存目錄解壓後，`--verify-extracted` 回 `verifiedFiles:849, omittedAbsent:81`；`build-from-source.ps1 -Clean` 編譯加完整自測退出 0，匯入表檢查也一併通過。
- 其他檢查：省略判定的單元測試 5/5 通過。封存工具改用 System32 的 `tar.exe`，從 Git Bash 執行也能完成。
- ZIP 的確切大小與 SHA-256 見 `dist/SHA256SUMS.txt` 與 Release 頁；ZIP 內含本報告，所以不能把它自己的雜湊寫進來。

### 最終產物與重建證據

在 `G:/Dev/1U/HikariSoundEngine` 連續兩次 `build.ps1 -Clean`，都退出 0、完整自測通過，執行檔逐位元組相同：

- 未簽章執行檔 1,285,120 bytes，SHA256 `71af520fb7315fa82ecf7ed6ff5404074d98b9440a0b5be6e1bdb4d7c66c15bc`；簽章後雜湊會變。
- x64、GUI subsystem、靜態 CRT。靜態匯入只有 advapi32、kernel32、ole32、shell32、user32，延遲載入 cfgmgr32、wtsapi32。
- 三個驅動檔雜湊與 1.0.0 相同（見下方「驅動原件雜湊」）。

執行檔內嵌了建置目錄的絕對路徑（來自上游的 `__FILEW__` 診斷字串），所以在不同目錄建置不保證逐位元組相同；上面兩次比對都在同一個目錄。

## 1.0.0 基線（`a3cd408`）

以下為 1.0.0 當時的紀錄，保留供比對；其中「公開與簽章都沒有執行」描述的是當時狀態。

### 本機完成標準

| 項目 | 驗證與結果 |
| --- | --- |
| x64 /MT /GUI | `tools/verify-distribution.mjs` 驗 PE x64、GUI subsystem，匯入表只含 Windows 系統 DLL，沒有動態 VC runtime |
| 完整建置與自測 | `powershell -NoProfile -ExecutionPolicy Bypass -File build.ps1 -Clean` 退出碼 0；管線、參數與圖形 EQ、生命週期、狀態檔、假守護子行程、DSP、measure 均通過 |
| 參數 EQ | 14,336 個唯讀執行原 TypeScript 產生的參考點，≤0.1 dB；BP／NO／AP／LSQ／HSQ 保留 PK 預覽近似 |
| 全零處理鏈 | 20 Hz–20 kHz，48 kHz、512 點低電平脈衝，最大偏差 `8.51406e-7 dB`；五個穩態正弦案例也通過 ±0.1 dB |
| 圖形 EQ | 13 個內置預設、30 Hz–16 kHz、512 點，完整 DspAdapter 處理链最大偏差 `0.105548 dB`，門檻 ≤1 dB |
| 效果與限制器 | 五個效果各自 10 與 0 的实际波形不同；16 種取樣率／聲道組合、2／4／6／8 聲道全幅噪音限制器、bypass 通過；128 條高增益濾波器的 8 個極端全鏈案例也要求 finite 且 ≤1 |
| 圖形串流 | 完整 IR 與實際卷積逐 tap 相差 <1e-6；多聲道隔離、137 frame 分塊一致、256 點與任意 cwd 測試向量查找通過 |
| 無裝置安全退出 | 執行前唯讀 probe 確認無虛擬端點；`run` 實際退出碼 2、`VIRTUAL_DEVICE_MISSING`；三個預設角色與端點清單前後相同，指定狀態目錄與登錄根未建立 |
| 上游保護 | 固定子模組乾淨；建置副本套用補丁後驗證；33 個補丁驗證變異均被拒絕，還原後通過 |
| 位元組檢查 | 來源非法控制字元為 0，交付 PowerShell 純 ASCII；原始驅動三檔逐位元組相同 |

`measure` 使用 131,072 frame、256 frame 區塊、雙聲道、輸入脈衝振幅 0.0001，並先送 32 個零區塊。這些數字只代表此電平下的離線頻響；啟用非線性效果時，不能推成所有音量的線性響應。圖形 FIR 的區塊延遲是 256 frames，48 kHz 時 5.333 ms；這不是整套系統的硬體延遲。

### 內置曲線完整鏈量測

| 預設 | 最大偏差 dB |
| --- | ---: |
| 1UGeneral | 0.00352145 |
| 1UMusic | 0.0166779 |
| 1UVoice | 0.0342991 |
| 1UVolumeBoost | 0.0248925 |
| 1UGaming | 0.0070016 |
| 1UClassic | 0.000000851406 |
| 1ULight | 0.0102161 |
| 1UBassBoost | 0.0248685 |
| 1UStreamingVideo | 0.00100895 |
| 1UMovies | 0.0124351 |
| 1UTV | 0.00618329 |
| 1UTranscription | 0.105548 |
| 1UDefault | 0.000000851406 |

| 合成案例 | 完整鏈最大偏差 dB | 自有 FIR RMS 偏差 dB |
| --- | ---: | ---: |
| 全 +12 | 0.000000141375 | 0 |
| 全 −12 | 0.000000437456 | 0 |
| 隔段 ±12 | 0.226075 | 0.0164001 |
| 單段 +12 | 0.0117593 | 0.000521620 |
| 高低階梯 | 0.000879501 | 0.0000535373 |

合成案例只記數字，沒有把它們當成內置預設門檻；內置預設門檻沒有放寬。另以自有 FIR 核對 44.1／96／192 kHz，13 個內置預設的最大偏差為 0.0988046／0.258187／0.488456 dB；完整鏈正式表格採 48 kHz。

### 1.0.0 產物與重建證據

當時最後兩次 `build.ps1 -Clean` 均退出 0，完整自測通過，執行檔逐位元組一致。未簽章執行檔為 1,163,264 bytes，SHA256 為 `fb199f6a5ba82c15f8713a3148330f07778eb20d2cac0b13641c71982abb6f81`；PE 匯入只有 ADVAPI32、CFGMGR32、KERNEL32、SHELL32、USER32、WTSAPI32、ole32 七個 Windows 系統 DLL。

同一執行檔再通過無虛擬裝置安全退出，以及三批、每批六個並行的 `measure`，18／18 退出 0、512 個量測值均為有限數，平直最大偏差 `8.51405742669052e-7 dB`。離線來源 ZIP 在另一個 Git 倉庫內解壓成無 `.git` 的來源樹，921 個檔案的 manifest 核對通過；`build-from-source.ps1 -Clean` 實際編譯與完整自測均退出 0。

守護交接、重新接管音量快照、初始暫停繼承復原、格式與硬體識別均有離線合成測試；真實 fxvad adapter 的 PnP property、Windows 通知時序及裝置還原結果仍需依 VM 清單驗證。外部審查與逐條採納記錄見 `review-results.md`。

## 驅動原件雜湊

| 檔案 | SHA256 |
| --- | --- |
| fxvad.sys | `425629b6309000013e8cd1a9b827bee365d21c9f743873aadd0c3bc96a999d2a` |
| fxvad.inf | `ba175cfddd91b87bdda3f1df2a70249e1742e846b843381eb0438b70f91a110a`（1.0.2 起，CRLF；1.0.0／1.0.1 散布的 LF 版是 `b7049bfce3bd60ede027518785d3087c48f546e0ff082af634eb9d819c81d273`，不在簽章目錄內） |
| fxvadntamd64.cat | `25c8dae186155d20f74feedefb4f84161e4215925b8fd0c898f68f3e50ebcd7d` |

以上來自固定 app 子模組的 Version14/win10/x64；沒有另簽，`.sys` 與 `.cat` 原樣複製，`fxvad.inf` 只把行尾還原成簽章時的 CRLF。它們與參考驅動原始碼能否重建成相同簽章二進位仍為 NOT VERIFIED。

## 待測與交付界線

A4 三檔端到端延遲、underrun、65 分鐘漂移與靜音兩分鐘後 power requests 均為 NOT RUN，暫定 40 ms 沒有升格為已驗證設定。裝置接管／還原、eConsole 覆蓋、睡眠、RDP、HVCI、藍牙、7.1、遊戲與反作弊，以及 1.0.1 的實聽咔嗒與獨佔恢復，依 `vm-validation.md` 驗收。簽章不在 helper 倉庫內做，由 1U 倉庫的簽章腳本處理。

## 驗證暫存殘留

1.0.0 交付時留下的兩個驗證目錄已在 1.0.1 補做時確認沒有重解析點後刪除：

- `C:/Users/Administrator/AppData/Local/Temp/hikari-source-mutation-3333bee66bed4c159614f500a629cb1a`
- `G:/Dev/1U/HikariSoundEngine/.scratch/offline-source-build`
