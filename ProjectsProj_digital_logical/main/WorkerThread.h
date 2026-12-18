// ---------------------------------------------------------------------------
// TDemoWorker：多執行緒展示用的背景執行緒（整併自 TheadTest）
//
// 生命週期：建立中（初始延遲）→ 執行中（依間隔自動累加）→ 已停止
// - 計數與狀態以 Interlocked API 存取，UI 執行緒可隨時安全讀取或手動累加
// - 狀態變更用 Synchronize 通知 UI（背景執行緒會等 UI 處理完）
// - 計數更新用 Queue 通知 UI（背景執行緒不等待，持續工作）
// - 停止使用 TThread 標準的 Terminate()，Execute() 檢查 Terminated 後自然結束
// ---------------------------------------------------------------------------
#ifndef WorkerThreadH
#define WorkerThreadH

#include <System.Classes.hpp>
#include <windows.h>

enum TWorkerState
{
	wsStarting = 0, // 建立中：初始延遲
	wsRunning = 1, // 執行中：背景累加
	wsStopped = 2 // 已停止
};

class TDemoWorker : public TThread
{
private:
	int FSlot; // 對應 UI 的欄位編號
	int FInitDelay; // 初始延遲（ms）
	int FInterval; // 累加間隔（ms）
	int FStep; // 每次累加的步階
	volatile LONG FCounter;
	volatile LONG FState;
	TNotifyEvent FOnStateChange;
	TNotifyEvent FOnProgress;

	bool SleepUnlessTerminated(int ms);
	void SetState(TWorkerState state);
	void __fastcall DoStateChange();
	void __fastcall DoProgress();

protected:
	void __fastcall Execute();

public:
	__fastcall TDemoWorker(int slot, int initDelay, int interval, int step);

	int GetSlot() const { return FSlot; }
	int GetInitDelay() const { return FInitDelay; }
	int GetInterval() const { return FInterval; }
	int GetStep() const { return FStep; }
	int GetCounter() { return (int)InterlockedExchangeAdd(&FCounter, 0); }
	TWorkerState GetState() { return (TWorkerState)InterlockedExchangeAdd(&FState, 0); }

	// UI 執行緒呼叫：手動加一次步階，回傳累加後的計數
	int AddStep();

	__property TNotifyEvent OnStateChange = {read = FOnStateChange, write = FOnStateChange};
	__property TNotifyEvent OnProgress = {read = FOnProgress, write = FOnProgress};
};

#endif
