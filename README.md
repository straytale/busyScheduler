# busyScheduler

busyScheduler 是一個以 C 語言撰寫的合作式任務排程器模擬器，透過狀態佇列（SLEEPING／RUNNING／WAITING）、虛擬 tick 計時喚醒與 dispatcher 分派，展示嵌入式系統中非搶佔式多工排程的核心概念。專案結構輕量、無第三方依賴，適合作為排程原理教學或嵌入式模擬的基礎骨架。

## 功能特色

- 合作式（非搶佔）排程：dispatcher 依序執行 RUNNING 佇列中的任務
- 三態任務管理：任務在 SLEEPING、RUNNING、WAITING 狀態佇列間遷移
- tick 計時喚醒：全域虛擬 tick 計數器每輪遞增，任務呼叫 `task_sleep_ticks(N)` 後回傳 SLEEPING，排程器在到期 tick 自動把任務移回 RUNNING 並記錄 log
- 任務註冊表：`conf.h` 的 `TASK_REGISTRY` 一列定義一個任務（名稱、init／main／request 函式、初始狀態），排程器 init 與 dispatcher 分派都遍歷註冊表，新增任務只加一列
- Linked list 任務佇列：以串列實作各狀態的任務集合
- 函式指標任務介面：每個任務以 init／request／main 函式封裝行為
- 集中式設定：任務數量、狀態與時間工具統一於 `conf.h` 管理
- 時間戳執行日誌：每步排程動作皆輸出附時間與 tick 的 log，便於追蹤
- 任務間喚醒：DISP 請求 A 與 C，A 訊號喚醒處於 WAITING 的 B（WAITING 只靠事件喚醒，無計時器）
- 自然結束與如實回報：無可執行任務且無計時器待到期時結束，結束時逐一列出各任務最終狀態，全部完成回傳結束碼 0，否則警告並回傳 1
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
gcc -Wall -Wextra -std=c11 -O2 -I. -o busyScheduler sche.c disp.c tasks.c taskA.c taskB.c taskC.c
```

清除建置產物：`make clean`。

## 使用方式

```bash
./busyScheduler
```

程式無命令列參數。啟動後會初始化三條狀態佇列，並依註冊表初始化四個任務（DISP、taskA、taskB、taskC）。每個 tick 排程器先喚醒計時到期的 SLEEPING 任務，再從 RUNNING 佇列取出一個任務執行，任務回傳的新狀態決定它被放回哪一條佇列：回傳 SLEEPING 並事先呼叫 `task_sleep_ticks(N)` 表示睡 N 個 tick 到期自動喚醒；回傳 WAITING 表示等待事件，只能被其他任務經 dispatcher 請求喚醒。當 RUNNING 佇列為空且沒有計時器待到期時排程自然結束（`MAX_TICKS` 預設 100 為安全上限），結束時逐一列出各任務最終狀態與執行／喚醒次數，全部完成輸出 `MISSION COMPLETE!` 並回傳結束碼 0；若有任務停留在 WAITING、計時器未到期或仍在 RUNNING，則輸出警告與 `MISSION INCOMPLETE` 並回傳結束碼 1。

範例任務的劇情：DISP 先請求 A 並睡 4 ticks，醒來檢查各任務狀態後請求 C；A 每 3 ticks 週期醒來工作，第二輪訊號喚醒處於 WAITING 的 B；B 收到訊號後工作並睡 2 ticks；C 以 2 ticks 週期工作兩輪。各任務做完有限輪次後停在 SLEEPING（無計時器）表示完成。

新增任務只需兩步：

1. 在 `conf.h` 的 `TASK_REGISTRY` 加一列 `X(taskD, "taskD", task_D_init_func, task_D_main_func, task_D_request_func, RUNNING)`（任務 ID 常數、函式宣告與註冊表陣列都由這一列自動生成，`/* newtask */` 標記即加列位置）。
2. 新增 `taskD.c` 寫出 init／main／request 三個函式（Makefile 會自動編譯目錄內所有 `.c` 檔）。

### 輸出範例

以下為實測輸出摘錄（時間戳依實際執行而異，tick 順序固定）：

```
[2026-12-13 12:50:58] >> Scheduler start
[2026-12-13 12:50:58] >> Init SLEEPING, RUNNING, WAITING list
[2026-12-13 12:50:58] >> Init All tasks
[2026-12-13 12:50:58] >> Init task DISP (initial state RUNNING)
[2026-12-13 12:50:58] >> Init task taskA (initial state SLEEPING)
[2026-12-13 12:50:58] >> Init task taskB (initial state RUNNING)
[2026-12-13 12:50:58] >> Init task taskC (initial state SLEEPING)
[2026-12-13 12:50:58] >> tick 0: Executing DISP
[2026-12-13 12:50:58] ==> Send a task req to A
[2026-12-13 12:50:58] >> tick 0: waking taskA via request (was SLEEPING)
[2026-12-13 12:50:58] >> tick 0: DISP requests sleep for 4 ticks (wake at tick 4)
[2026-12-13 12:50:58] >> tick 1: taskB waiting for event (WAITING)
[2026-12-13 12:50:59] >> tick 3: idle (no runnable task; timers pending)
[2026-12-13 12:50:59] >> tick 4: waking DISP (timer expired, wake_tick=4)
[2026-12-13 12:50:59] ==> DISP check: taskB is WAITING
[2026-12-13 12:50:59] >> tick 4: waking taskC via request (was SLEEPING)
[2026-12-13 12:50:59] >> tick 5: waking taskA (timer expired, wake_tick=5)
[2026-12-13 12:51:00] >> tick 6: waking taskB via request (was WAITING)
[2026-12-13 12:51:02] >> tick 9: waking taskA (timer expired, wake_tick=9)
[2026-12-13 12:51:02] >> tick 9: waking taskB (timer expired, wake_tick=9)
[2026-12-13 12:51:03] >> Scheduler finished at tick 11 (quiescent)
[2026-12-13 12:51:03] >> final: DISP state=SLEEPING timer=none runs=2 timer_wakes=1
[2026-12-13 12:51:03] >> final: taskA state=SLEEPING timer=none runs=3 timer_wakes=2
[2026-12-13 12:51:03] >> final: taskB state=SLEEPING timer=none runs=3 timer_wakes=1
[2026-12-13 12:51:03] >> final: taskC state=SLEEPING timer=none runs=2 timer_wakes=1
[2026-12-13 12:51:03]  MISSION COMPLETE!
```

## 專案結構

| 檔案 | 說明 |
|---|---|
| `common.h` | 固定寬度整數型別（U8/U16/U32/U64）與空佇列哨兵 `NOTHING` |
| `conf.h` | 任務註冊表 `TASK_REGISTRY`、狀態定義、`Task`／`Scheduler` 結構、時間與 log 工具、排程 API 宣告 |
| `list.h` | Linked list 任務佇列（init／push／pop／search／remove） |
| `sche.c` | 排程核心：tick 推進、計時喚醒、狀態佇列管理、任務執行迴圈、結束回報與 `main()` |
| `tasks.c` | 由 `TASK_REGISTRY` 生成的註冊表陣列（新增任務不需改此檔） |
| `disp.c` | Dispatcher：DISP 協調任務與 `disp_task_request()` 請求路由（遍歷註冊表） |
| `taskA.c` | 模擬任務 A（3-tick 週期睡眠，第二輪訊號喚醒 B） |
| `taskB.c` | 模擬任務 B（先 WAITING 等 A 訊號，之後 2-tick 睡眠） |
| `taskC.c` | 模擬任務 C（2-tick 週期睡眠，由 DISP 請求啟動） |
| `tests/run_tests.sh` | 自動化測試腳本（`make test` 執行） |
| `Makefile` | 建置與測試規則（`-Wall -Wextra -std=c11`） |

## 運作原理

排程器維護三條 linked list，分別對應 SLEEPING、RUNNING、WAITING 三種任務狀態；任務的狀態遷移就是在佇列之間搬移。每個任務以 `Task` 結構描述，含名稱、ID、狀態、兩個函式指標與計時喚醒欄位（`wake_tick`／`wake_tick_valid`）：`main_func` 是任務本體，回傳值即任務的新狀態；`request_func` 是喚醒處理函式，由 dispatcher 的 `disp_task_request()` 經註冊表呼叫，負責把該任務移回 RUNNING 佇列。全部任務由 `conf.h` 的 `TASK_REGISTRY` 單一清單定義，任務 ID、函式宣告與註冊表陣列（`tasks.c`）都由它生成，`sche.c` 的初始化與 `disp.c` 的分派都遍歷註冊表，不再逐一寫死任務名。

主迴圈以虛擬 tick 推進：每個 tick 先掃描 SLEEPING 任務，把 `wake_tick` 已到期的任務移回 RUNNING 並記錄喚醒 log，再從 RUNNING 佇列取出一個任務執行，依回傳值放回對應佇列（回傳值先做邊界檢查，不合法的狀態會被警告並改放 SLEEPING）。任務在 `main_func` 內呼叫 `task_sleep_ticks(N)` 並回傳 SLEEPING，即排定在 `now + N` 的 tick 被自動喚醒（喚醒檢查在執行前進行，所以睡 0 或 1 tick 都在下一個 tick 醒來）；回傳 SLEEPING 而未呼叫睡眠 API 則停駐等待明確喚醒，範例任務以此表示完成；回傳 WAITING 表示等待事件，只有其他任務經請求鏈呼叫 `exec_task()` 才能喚醒。當 RUNNING 為空但仍有計時器待到期，該 tick 記為 idle 並繼續推進虛擬時間；RUNNING 為空且無計時器待到期時排程自然結束，`MAX_TICKS`（100）只是防止任務永遠回傳 RUNNING 的安全上限。結束時排程器逐一列出各任務最終狀態：仍停留在 WAITING、計時器未到期或仍在 RUNNING 都視為未完成，輸出警告並以結束碼 1 結束。

## 安全與限制

- WAITING 無自動喚醒來源：任務回傳 WAITING 後，只能靠其他任務經 dispatcher 請求鏈（或直接呼叫 `exec_task()`）喚醒；沒有計時器會自動喚醒它。若事件永遠不來，排程器在無可執行任務時結束並明確警告該任務，結束碼為 1。
- tick 是虛擬時間：tick 計數器每輪主迴圈遞增 1，不對應任何真實時長；任務內的 `delay_ms()` 只影響牆鐘時間，不影響 tick 順序與喚醒時機。「睡 N ticks」是排程語意，不是即時保證。
- SLEEPING 分兩種：有計時器（`wake_tick_valid`）者到期自動喚醒；無計時器者是停駐狀態，只能靠明確喚醒移出。範例任務以停駐表示完成，排程器無法區分「完成」與「等一個永遠不來的請求」，兩者在 log 上相同，設計新任務時請以 WAITING 表達等待事件。
- 任務若永遠回傳 RUNNING，程式靠 `MAX_TICKS` 上限結束並回報未完成；上限可於建置時以 `-DMAX_TICKS=` 調整。
- 合作式排程的固有限制：任務必須主動回傳才能讓出 CPU，任務內的忙碌迴圈或長延遲會阻塞其他任務；本專案不使用執行緒或搶佔。
- `taskA/B/C.c` 的假工作負載（進度 log、延遲、算術迴圈）為範例性質而刻意重複，讓每個任務檔可獨立閱讀；其中 `42`、`0xCAFEBABE`、迴圈次數皆為模擬用魔術數字，非真實運算。
- 新增任務只需在 `TASK_REGISTRY` 加一列並新增任務檔案；註冊表順序即任務 ID 順序，調整列順序會改變 ID 編號。任務名稱上限 9 字元（`TASK_NAME_MAX` 10 含結尾 NUL），超長名稱會被截斷。
- 平台限制：依賴 POSIX `nanosleep()` 與 `localtime_r()`，MSVC 無法直接編譯。
- 本專案為教學模擬器，不適合用於即時性或安全性關鍵場景。

## 測試

自動化測試以 `make test` 執行（腳本在 `tests/run_tests.sh`）：

```bash
make test
```

測試建置定義 `BUSY_TEST_MODE`，使 `delay_ms()` 變成 no-op；tick 為虛擬時間，因此排程順序與正式執行完全相同但瞬間完成。腳本斷言：結束碼 0、`MISSION COMPLETE!`、每個計時喚醒落在預期 tick（DISP@4、taskA@5、taskC@7、taskA@9、taskB@9）、WAITING 喚醒路徑被實際觸發（taskB 於 tick 6 被 A 喚醒）、喚醒與執行順序、最終無任務留在 WAITING 且無計時器未到期。另以 `MAX_TICKS=3` 建置驗證上限路徑：結束碼 1、輸出 `MISSION INCOMPLETE` 並警告仍在 WAITING 的任務。最後以正式二進位做煙霧測試，確認真實延遲下排程結果相同。正式執行 `./busyScheduler` 約 5 秒（範例任務共 8 輪假工作負載，每輪約 0.7 秒延遲）。

## 授權

MIT License，見 `LICENSE` 檔案。
