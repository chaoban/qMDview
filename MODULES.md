# qMDView 模組地圖與回歸測試

> 建立：2026-12-03（以 1.3.1 原始碼掃描；1.3.2 修正 K1）。每次修改程式、新增模組或測試時，同步更新本文件。

## 一句話用法

**改完程式 → 檔案總管雙擊 `run_tests.bat` → 看 `dist\test_results.log` 最後一行是 `RESULT=OK`** → 再依下方「改動影響矩陣」做該模組的手動檢查 → 最後才跑 `build_release.bat`。

- 自動測試約 5 秒跑完（第一次要編譯，約 1～2 分鐘），11 個測試檔、199 個檢查項，涵蓋全部 11 個模組。
- 不會跳出視窗、不會搶滑鼠鍵盤（offscreen 模式）；設定寫到暫存 INI 檔，**不會讀取或改動你正式使用的 qMDView 設定與 session**。
- 只跑某個模組：在命令提示字元執行 `run_tests.bat markdownview`（名稱含該字的測試）。
- 建置資料夾在 `%LOCALAPPDATA%\qMDView_ms-tests`，和 Release 的 `qMDView_ms-build` 分開，互不影響。

---

## 1. 模組地圖

| 編號 | 模組 | 檔案 | 職責 | 直接依賴 | 自動測試 |
|---|---|---|---|---|---|
| M1 | TextFileIO | `textfileio.*` | 讀檔編碼偵測（UTF-8／BOM／UTF-16／Big5）、CRLF 偵測、存檔沿用原格式（QSaveFile） | Qt Core | `tst_textfileio`（17） |
| M2 | MarkdownView | `markdownview.*` | 預覽：front matter 略過、`<br>` 等空元素補斜線、setMarkdown、標題擷取＋GitHub 錨點、目前標題、捲動比例、連結處理、相對路徑圖片＋快取、縮放、主題切換重繪、`headingSourceLines()` | M3 | `tst_markdownview`（80） |
| M3 | MarkdownStyler | `markdownstyler.*` | 渲染後外觀：引用框、程式碼框、空白區塊壓扁、行高、行內碼、表格框線／表頭 | Qt Gui | `tst_markdownstyler`（8） |
| M4 | MarkdownHighlighter | `markdownhighlighter.*` | 編輯器語法上色（標題、粗斜體、刪除線、行內碼、圍欄程式碼、連結、HTML、清單、分隔線），深淺色 | Qt Gui | `tst_markdownhighlighter`（9） |
| M5 | TocWidget | `tocwidget.*` | 目錄樹：依層級建樹（跳級處理）、結構沒變不重建（保留收合）、點選發出索引 | M2（`MarkdownHeading` 結構） | `tst_tocwidget`（6） |
| M6 | FindBar | `findbar.*` | 搜尋列 UI：Enter／Shift+Enter／Esc、大小寫、結果筆數／找不到紅底 | Qt Widgets | `tst_findbar`（6） |
| M7 | DocumentTab | `documenttab.*` | 一個分頁：編輯器＋預覽＋分隔線、檔案路徑／格式／修改狀態、250 ms 延遲重繪、同步捲動、縮放、拖放過濾 | M1（TextFormat）、M2、M4 | `tst_documenttab`（18） |
| M8 | SingleInstance | `singleinstance.*` | 只執行一個程式：QLocalServer 具名管道、鎖檔、轉交路徑（magic＋QStringList） | Qt Network | `tst_singleinstance`（6） |
| M9 | UiLanguage | `uilanguage.*`＋`translations/` | 介面語言設定、依系統語系選擇、載入翻譯；**翻譯完整性** | Qt Core | `tst_uilanguage`（8） |
| M10 | AboutDialog | `aboutdialog.*`＋`resources/`＋`licenses/` | 關於對話框：版本、發行者、聯絡信箱、授權資訊（LGPL 義務） | 資源檔 | `tst_aboutdialog`（3） |
| M11 | MainWindow | `mainwindow.*`、`main.cpp` | 整合層：分頁管理、開存檔、檔案監看、session、最近檔案、資料夾樹、搜尋、目錄聯動、檢視設定、語言／開啟模式選單、拖放、單一執行個體接線 | M1～M10 全部 | `tst_mainwindow`（38） |

### 相依關係

```
main.cpp ──► UiLanguage(M9)   SingleInstance(M8)
   │
   ▼
MainWindow(M11) ──► FindBar(M6)  TocWidget(M5)  AboutDialog(M10)  UiLanguage(M9)  SingleInstance(M8)
   │                                  │
   ▼                                  ▼ (MarkdownHeading)
DocumentTab(M7) ──► MarkdownView(M2) ──► MarkdownStyler(M3)
   │        └────► MarkdownHighlighter(M4)
   └──► TextFileIO(M1)（TextFormat；實際讀寫由 MainWindow 呼叫）
```

底層（M1、M3、M4、M6、M8、M9）彼此獨立，可以單獨優化；M2 依賴 M3；M7 組合 M2＋M4；M11 把全部串起來。**越底層的模組改動，影響面越大**（例如改 M3 會影響所有預覽畫面）。

---

## 2. 改動影響矩陣

自動測試每次都**全部跑**（只要 5 秒，不必挑）。下表用來決定**還要手動看哪些**。

| 改了… | 自動測試會檢查 | 另外手動檢查（第 4 節編號） |
|---|---|---|
| M1 TextFileIO | 編碼偵測、原樣存回、無法編碼的字元、寫入失敗不破壞原檔 | H1（Big5 舊檔開啟→存檔→用記事本確認） |
| M2 MarkdownView | 渲染、`<br>` 前處理、程式碼不被改、front matter、錨點、捲動、連結、圖片、縮放、大檔效能上限 | H2（samples\sample.md 目視）、H3（深淺色切換）、H4（大圖片＋拖曳視窗寬度） |
| M3 MarkdownStyler | 不弄丟文字、程式碼框、行內碼、表格、引用框、H1/H2 底線、行高、深色底 | H2、H3 |
| M4 MarkdownHighlighter | 各語法上色、圍欄跨行、編輯後狀態傳遞、深色 | H5（編輯模式打字目視） |
| M5 TocWidget | 建樹、跳級、不重建、點選索引 | H6（點目錄跳轉、捲動時反白） |
| M6 FindBar | 按鍵、訊號、結果標籤 | H7（Ctrl+F／F3 實際操作） |
| M7 DocumentTab | 空白判斷、修改狀態、延遲重繪、同步捲動、縮放、拖放過濾 | H5、H8（拖放檔案到編輯器） |
| M8 SingleInstance | 主程式／轉交／不轉交／stop 後接手／錯誤資料忽略 | **H9、H10（必做：兩個程式之間只能實機測）** |
| M9 UiLanguage／翻譯 | 設定存取、選擇邏輯、英文載入、**所有 tr() 都有英文、%1 參數一致** | H11（切英文→立即重新啟動） |
| M10 AboutDialog | 版本＝CMakeLists、發行者、信箱、授權檔嵌入 | H12（目視 logo 與授權分頁） |
| M11 MainWindow | 分頁、未存檔詢問、存檔格式、外部修改、session、檢視設定、搜尋、目錄、連結、資料夾、最近檔案、拖放 | 依改動的功能挑 H6～H14；改到選單或 `.ui` 必做 H13 |
| `.ui`／選單／快捷鍵 | MainWindow 整合測試（物件名稱改了測試會失敗） | H13 |
| CMakeLists／打包腳本 | 版本號一致 | H14（安裝檔與 MSIX 安裝後冒煙測試） |
| `translations/*.ts` | 未翻譯、已不使用、參數不一致 | H11 |

---

## 3. 修改流程（避免「修 A 壞 B」）

1. **改之前**：雙擊 `run_tests.bat`，確認目前是 `RESULT=OK`（基準）。
2. **修 bug**：先在對應的 `tests\tst_<模組>.cpp` 加一個能重現 bug 的測試（應該失敗）→ 再改程式 → 測試轉為通過。這個測試永久留著，以後同樣的 bug 回來會立刻被抓到。
3. **加功能**：在對應模組的測試檔加上新功能的測試；新的 `tr()` 字串要補英文（否則 `tst_uilanguage` 會失敗並列出缺哪些字串）。
4. **跑全部測試**：`run_tests.bat` → `RESULT=OK`。失敗時在 `dist\test_results.log` 搜尋 `FAIL!`，下一行就是檔名與行號。
5. **手動檢查**：依第 2 節矩陣做對應的 H 項目。
6. **發行前**：`build_release.bat` → 安裝後跑 H14 冒煙測試。

> Claude 端的作法：雲端有 Qt 6.4.2，修改後會先在雲端編譯並跑完整套測試再交給你；你的電腦是 Qt 6.6.2，兩邊都通過才算數（Qt 版本差異偶爾會造成行為不同）。

---

## 4. 手動檢查清單（自動測試做不到的部分）

| 編號 | 項目 | 地點 | 步驟與預期結果 |
|---|---|---|---|
| H1 | Big5 舊檔 | 電腦（qMDView、記事本） | 開一個 Big5 的 .md → 狀態列顯示「系統編碼」→ 修改一個字存檔 → 用記事本開仍為正確中文 |
| H2 | 預覽外觀 | 電腦（qMDView） | 開 `samples\sample.md`：程式碼框有底色框線、表格有框線＋表頭底色、引用有左側色條、圖片顯示、H1/H2 有底線 |
| H3 | 深淺色切換 | 電腦（Windows 設定 → 個人化 → 色彩） | qMDView 開著切換深色／淺色：預覽與編輯器顏色跟著變，文字清楚 |
| H4 | 圖片縮放 | 電腦（qMDView） | 開含大圖的文件，拖曳視窗變窄變寬：圖片跟著縮放、不會無限閃爍 |
| H5 | 編輯模式 | 電腦（qMDView） | Ctrl+E 開編輯器，打字：語法上色正確、0.25 秒後預覽更新、標題列出現 ● |
| H6 | 目錄 | 電腦（qMDView） | 點目錄項目跳到該節；捲動預覽時目錄反白跟著換；編輯模式下點目錄，編輯器也跳到該行（含引用／清單內的標題，測試檔 `dist\t132\toc_container_test.md`） |
| H7 | 搜尋 | 電腦（qMDView） | Ctrl+F 輸入字串：黃色醒目提示、筆數正確；Enter／Shift+Enter 前後跳；Esc 關閉 |
| H8 | 拖放 | 電腦（檔案總管 → qMDView） | 拖 .md 到視窗與編輯器：開成新分頁；拖資料夾：檔案樹換成該資料夾 |
| H9 | 只執行一個程式 | 電腦（檔案總管） | 連續雙擊 3 個 .md：都在同一個視窗開成分頁；視窗縮到最小時雙擊，視窗會還原並跳到最前面 |
| H10 | 新視窗模式 | 電腦（qMDView 檢視選單、檔案總管） | 檢視 → 從檔案總管開啟時 → 每個檔案開新視窗：雙擊兩個檔案開兩個視窗；切回新分頁後雙擊回到同一視窗 |
| H11 | 語言 | 電腦（qMDView 檢視 → 語言） | 切 English → 立即重新啟動：全部選單為英文、分頁與資料夾開回；切回繁體中文同樣正常 |
| H12 | 關於 | 電腦（qMDView 說明 → 關於） | logo、版本號、信箱連結；「授權資訊…」三個分頁都有內容 |
| H13 | 選單與快捷鍵 | 電腦（qMDView） | 每個選單項目點一次；快捷鍵 Ctrl+N/O/S/W/F/E、Ctrl+Tab、Ctrl+1/2、Ctrl+加減號都有反應；英文介面助記鍵不衝突 |
| H14 | 安裝冒煙測試 | 電腦（檔案總管、開始功能表） | 安裝 setup.exe：從開始功能表啟動、雙擊 .md 開啟、右鍵資料夾「用 qMDView 開啟」；MSIX 版用 `build_msix.bat register` 測同樣項目（沒有資料夾右鍵） |

---

## 5. 已知問題

目前沒有。發現新問題時：在對應測試檔加一個測試，用 `QEXPECT_FAIL` 標記（測試仍算通過，並顯示 XFAIL），再記在下表；修好後 `QEXPECT_FAIL` 會變成 XPASS（算失敗），把標記刪掉、表格移到「已修正」。

| 編號 | 模組 | 問題 | 狀態 |
|---|---|---|---|
| K1 | M2 | `headingSourceLines()` 沒算到引用或清單內的標題（`> # 標題`、`- # 標題`、巢狀、Tab、引用內 setext），編輯模式點目錄時其後各項跳錯行 | **1.3.2 已修正**。保護測試：`tst_markdownview::headingsInsideContainers`（29 種寫法逐一比對預覽與行號）、`headingSourceLinesMatchRenderedHeadings`（含 README、MODULES、STORE_SUBMISSION 實際文件）、`tst_mainwindow::tocClickAfterQuotedHeadingHitsRightLine` |

> 附註：`1. # 甲` 下一行接 `2) # 乙`（同一份清單換了編號符號）時，Qt 會自己多產生一個空白標題，屬 Qt 引擎行為，未處理。

---

## 6. 模組優化待辦（一次只動一個模組）

整理自 handoff 文件的優化清單，標出所屬模組與保護它的測試。每次挑一項，改完跑全部測試。

| 優先 | 模組 | 項目 | 主要保護測試 |
|---|---|---|---|
| 1 | M2 | 標題位置快取＋二分搜尋（`updateCurrentHeading` 現在每次捲動從頭掃） | `currentHeadingFollowsScroll`、`scrollToFragment`、`tocClickScrollsPreviewAndEditor` |
| 2 | M11 | 搜尋醒目提示超過 2000 筆停止並顯示「2000+」 | `findHighlightsAndCount`、`findHighlightsClearedOnTabSwitch` |
| 3 | M7 | 預覽重繪等待時間依上次耗時調整（現固定 250 ms） | `typingMarksModifiedAndRerenders`、`newFileShowsEditor` |
| 4 | M4 | `highlightBlock` 先看首字元再跑正規式 | `tst_markdownhighlighter` 全部 |
| 5 | M2／M4 | 圍欄結束判斷嚴格化（結束圍欄不可帶說明文字、長度不小於開頭） | `codeKeepsLiteralTags(long-fence)`、`fencedCodeSpansLines`、`headingSourceLines` |
| 6 | M4 | 編輯器語法上色跳過 YAML front matter | 需新增測試 |
| 7 | M1 | UTF-8 BOM 路徑偵測非法位元組、避免 `data.mid` 複製 | `tst_textfileio` 全部 |
| 8 | M2／M7／M11 | 副檔名清單集中成單一定義（目前四處，且不一致：拖放收 .txt、檔案樹與連結不收） | `isMarkdownFile`、`openFolderSetsFileTree`、`relativeMarkdownLinkEmitsSignal` |
| 9 | M11 | session 在開檔成功後就寫入（目前開檔只在關閉時寫，當機會遺失；關閉分頁已會立即寫） | `sessionRestoresTabsAndCurrent`、`closingTabWritesSessionImmediately` |
| 10 | M2 | （K1 已於 1.3.2 修正）考慮把 `closeVoidHtmlTags`、`headingSourceLines`、編輯器上色三套「圍欄／程式碼區塊判斷」合成一個共用掃描器（三處規則目前略有不同） | `tst_markdownview` 全部、`tst_markdownhighlighter` |

---

## 7. 測試的結構與新增方式

```
tests/
├─ CMakeLists.txt          qmdview_core（src/ 除 main.cpp 外編成靜態函式庫）＋每個模組一個測試
├─ testutil.h              暫存檔、QSettings 隔離、自動回答對話框
├─ tst_textfileio.cpp      M1
├─ tst_markdownview.cpp    M2
├─ tst_markdownstyler.cpp  M3
├─ tst_markdownhighlighter.cpp  M4
├─ tst_tocwidget.cpp       M5
├─ tst_findbar.cpp         M6
├─ tst_documenttab.cpp     M7
├─ tst_singleinstance.cpp  M8
├─ tst_uilanguage.cpp      M9（含翻譯完整性：在暫存資料夾跑 lupdate，原本的 .ts 不會被改）
├─ tst_aboutdialog.cpp     M10
└─ tst_mainwindow.cpp      M11 整合測試（只用公開介面與 .ui 物件名稱）
```

- **新增測試函式**：在對應的 `tst_*.cpp` 的 `private slots:` 加一個函式即可，CMake 不用改。
- **新增模組**：寫 `tests/tst_<名稱>.cpp`，在 `tests/CMakeLists.txt` 加一行 `qmdview_add_test(tst_<名稱>)`，並把新的 `.cpp/.h` 加進 `qmdview_core`（和根目錄 `CMakeLists.txt` 的 `PROJECT_SOURCES` 一樣）。本文件第 1、2 節同步加一列。
- 測試只在 `-DQMDVIEW_BUILD_TESTS=ON` 時建置；`build_installer.bat`、`build_msix.bat` 不受影響，安裝包內不含任何測試檔。
- 會跳出對話框的流程（未存檔詢問、找不到檔案）用 `TestUtil::answerNextMessageBox()` 自動按按鈕；檔案對話框（開啟／另存新檔）無法自動化，屬於手動檢查。

### 自動測試涵蓋不到的範圍

兩個程式之間的實際轉交與視窗帶到最前面（H9）、檔案總管整合（`explorer /select`、檔案關聯、資料夾右鍵）、MSIX 環境、深淺色系統切換、高 DPI、開啟／另存新檔對話框、外觀美感。這些靠第 4 節手動清單。
