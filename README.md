# busyScheduler

busyScheduler 是一個以 C 語言撰寫的合作式任務排程器模擬器，透過狀態佇列（SLEEPING／RUNNING／WAITING）與 dispatcher 分派，展示嵌入式系統中非搶佔式多工排程的核心概念。專案結構輕量、無第三方依賴，適合作為排程原理教學或嵌入式模擬的基礎骨架。

## 功能特色

- 合作式（非搶佔）排程：dispatcher 依序執行 RUNNING 佇列中的任務
- 三態任務管理：任務在 SLEEPING、RUNNING、WAITING 狀態佇列間遷移
- Linked list 任務佇列：以串列實作各狀態的任務集合
- 函式指標任務介面：每個任務以 init／request／main 函式封裝行為
- 集中式設定：任務數量、狀態與時間工具統一於 `conf.h` 管理
- 時間戳執行日誌：每步排程動作皆輸出附時間的 log，便於追蹤
- 任務間喚醒鏈：DISP 請求 A，A 完成後請求 B，B 請求 C，C 再請求 A
- （規劃中）真正的 tick 推進與「睡 N ticks」到期喚醒
- （規劃中）優先級排程與時間片輪替

## 前置需求

- 作業系統：Linux 或其他 POSIX 環境（使用 `<unistd.h>` 與 `nanosleep()`；MSVC 無法直接編譯，Windows 需使用 MinGW/MSYS2 等 POSIX 相容工具鏈）
- 編譯器：GCC 或 Clang，支援 C11
- 權限需求：無（純使用者空間模擬，不存取硬體）
- 硬體需求：無

## 建置 / 安裝

```bash
make
```

或手動編譯：

```bash
gcc -Wall -Wextra -std=c11 -O2 -I. -o busyScheduler sche.c disp.c taskA.c taskB.c taskC.c
```

清除建置產物：`make clean`。

## 使用方式

```bash
./busyScheduler
```

程式無命令列參數。啟動後會初始化三條狀態佇列與四個任務（DISP、taskA、taskB、taskC），接著在 `MAX_TICKS`（預設 100）次迭代內反覆從 RUNNING 佇列取出任務執行，任務回傳的新狀態決定它被放回哪一條佇列。迭代結束後會檢查是否仍有任務停留在 WAITING，並輸出對應結果。

新增任務需同步修改三處：`conf.h` 的宣告、`sche.c` 的 init 與 push 呼叫、`disp.c` 的 `disp_task_request()` switch（原始碼中以 `/* newtask */` 標記）。

### 輸出範例

以下為範例輸出（時間戳與任務執行順序依實際執行而異；格式依程式內的 log 字串整理）：

```
[2026-12-13 19:30:00] >> Scheduler start
[2026-12-13 19:30:00] >> Init SLEEPING, RUNNING, WAITING list
[2026-12-13 19:30:00] >> Init All tasks
[2026-12-13 19:30:00] >> Executing DISP
[2026-12-13 19:30:00] == task_disp_main_func
[2026-12-13 19:30:00] ==> Send a task req to A
[2026-12-13 19:30:00] == task_A_request_func
[2026-12-13 19:30:00] == wakeup task A
[2026-12-13 19:30:00] >> Executing taskA
[2026-12-13 19:30:00] Initializing process...
[2026-12-13 19:30:00] Progress: [0%] Loading...
[2026-12-13 19:30:00] Progress: [100%] Complete.
[2026-12-13 19:30:01] Operation complete, dispatching next task...
[2026-12-13 19:30:01] == task_A_main_func
[2026-12-13 19:30:01] == Task A say I will wakeup Task B
[2026-12-13 19:30:01]  MISSION COMPLETE!
```

## 專案結構

| 檔案 | 說明 |
|---|---|
| `common.h` | 固定寬度整數型別（U8/U16/U32/U64）與空佇列哨兵 `NOTHING` |
| `conf.h` | 任務與狀態定義、`Task`／`Scheduler` 結構、時間與 log 工具、函式宣告 |
| `list.h` | Linked list 任務佇列（init／push／pop／search／remove） |
| `sche.c` | 排程核心：狀態佇列管理、任務執行迴圈、`main()` |
| `disp.c` | Dispatcher：DISP 任務與 `disp_task_request()` 請求路由 |
| `taskA.c` | 模擬任務 A（假工作負載，完成後請求 B） |
| `taskB.c` | 模擬任務 B（假工作負載，完成後請求 C） |
| `taskC.c` | 模擬任務 C（假工作負載，完成後請求 A） |
| `Makefile` | 建置規則（`-Wall -Wextra -std=c11`） |

## 運作原理

排程器維護三條 linked list，分別對應 SLEEPING、RUNNING、WAITING 三種任務狀態；任務的狀態遷移就是在佇列之間搬移。每個任務以 `Task` 結構描述，含名稱、ID、狀態與兩個函式指標：`main_func` 是任務本體，回傳值即任務的新狀態；`request_func` 是喚醒處理函式，由 dispatcher 的 `disp_task_request()` 呼叫，負責把該任務移回 RUNNING 佇列。主迴圈每次從 RUNNING 佇列取出一個任務執行，再依回傳值放回對應佇列；回傳值會先做邊界檢查，不合法的狀態會被警告並改放 SLEEPING。主迴圈上限為 `MAX_TICKS`（100），確保模擬必定結束。

## 安全與限制

- WAITING 無自動喚醒來源：任務回傳 WAITING 後，只能靠其他任務經 dispatcher 請求鏈（或直接呼叫 `exec_task()`）喚醒；沒有計時器或事件機制會自動喚醒它。程式結束時會明確警告仍停留在 WAITING 的任務。
- 非真正的 tick 排程：主迴圈沒有推進 tick，`delay_ms()` 只在任務內部呼叫，`start_timer` 僅記錄啟動時間、不參與排程決策。「睡 N ticks」與到期喚醒屬規劃中功能。
- DISP 永遠回傳 RUNNING，因此程式靠 `MAX_TICKS` 上限結束，而非任務自然完成。
- 合作式排程的固有限制：任務必須主動回傳才能讓出 CPU，任務內的忙碌迴圈或長延遲會阻塞其他任務；本專案不使用執行緒或搶佔。
- `taskA/B/C.c` 的假工作負載（進度 log、延遲、算術迴圈）為範例性質而刻意重複，讓每個任務檔可獨立閱讀；其中 `42`、`0xCAFEBABE`、迴圈次數皆為模擬用魔術數字，非真實運算。
- 新增任務需手動同步三處（`conf.h` 宣告、`sche.c` init/push、`disp.c` switch），漏改不會有編譯期錯誤，僅行為異常。
- 平台限制：依賴 POSIX `nanosleep()` 與 `localtime_r()`，MSVC 無法直接編譯。
- 本專案為教學模擬器，不適合用於即時性或安全性關鍵場景。

## 測試

目前沒有自動化測試。建置後可直接執行做煙霧測試：

```bash
make && ./busyScheduler
```

預期行為：輸出附時間戳的排程 log，DISP 與 taskA/B/C 依請求鏈互相喚醒，最後輸出 `MISSION COMPLETE!`（若有任務停留在 WAITING，則輸出警告與 `MISSION INCOMPLETE`）。執行時間約 50 秒（`MAX_TICKS` 100 次迭代中約四分之三執行 taskA/B/C，每次約 0.7 秒延遲），用 `timeout` 驗證時請給 120 秒，10 秒會在正常執行中途被砍掉。（規劃中）為 `list.h` 的 push／pop／search／remove 補單元測試。

## 授權

MIT License，見 `LICENSE` 檔案。
