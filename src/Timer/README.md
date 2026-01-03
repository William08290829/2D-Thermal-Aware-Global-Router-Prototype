# Timer 使用說明

`Timer` 提供簡單的區段計時與總計時功能，透過字串標籤管理多個計時器。

## Quick Start
```cpp
#include "Timer/Timer.hpp"

int main() {
    Timer t;
    t.startTotalTimer();  // 可選：整體計時

    t.startTimer("parse");
    // ... parsing ...
    t.stopTimer("parse");

    t.startTimer("route");
    // ... routing ...
    t.stopTimer("route");

    t.stopTotalTimer();

    t.printAllTimers();
    // 或是
    // t.printTimer("parse");
    // t.printTimer("route");
    // t.printTotal();
}
```

## 主要介面
- `startTotalTimer()` / `stopTotalTimer()`：控制總計時。
- `startTimer(name)`：開始一個名稱為 `name` 的區段計時（不存在會自動建立）。
- `stopTimer(name)`：停止區段計時，若不存在或未啟動會輸出錯誤訊息。
- `elapsedSec(name)`：回傳區段經過秒數（即使仍在運行也可查詢）。
- `totalElapsedSec()`：回傳總計時秒數。
- `printTimer(name)`：印出已停止的區段時間，若仍在運行會提示錯誤。
- `printTotal()`：印出總計時。
- `printAllTimers()`：列出全部區段計時與總計時，未停止的會標示 `[Running]`。

## 注意事項
- 標籤名稱使用 `std::string`，可自訂多個不同計時器。
- 若忘記呼叫 `stopTimer`，`printTimer` 會提示計時仍在運行；此時可用 `elapsedSec` 先查看時間。
- 預設時間單位為秒（double），輸出格式固定為 6 位小數。
