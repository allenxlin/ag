// ---------------------------------------------------------------------------
#include <vcl.h>
#pragma hdrstop

#include "WorkerThread.h"
// ---------------------------------------------------------------------------
#pragma package(smart_init)

// ---------------------------------------------------------------------------
// 以暫停狀態建立，事件設定完成後再由呼叫端 Start()
__fastcall TDemoWorker::TDemoWorker(int slot, int initDelay, int interval, int step)
	: TThread(true), FSlot(slot), FInitDelay(initDelay), FInterval(interval), FStep(step),
	FCounter(0), FState(wsStarting), FOnStateChange(NULL), FOnProgress(NULL)
{
	FreeOnTerminate = false; // 由 UI 端 WaitFor 後自行釋放
}

// ---------------------------------------------------------------------------
int TDemoWorker::AddStep()
{
	return (int)InterlockedExchangeAdd(&FCounter, FStep) + FStep;
}

// ---------------------------------------------------------------------------
// 分段休眠，讓 Terminate() 能在 50 ms 內生效；被要求停止時回傳 false
bool TDemoWorker::SleepUnlessTerminated(int ms)
{
	while (ms > 0 && !Terminated)
	{
		int slice = (ms < 50) ? ms : 50;
		Sleep(slice);
		ms -= slice;
	}
	return !Terminated;
}

// ---------------------------------------------------------------------------
void TDemoWorker::SetState(TWorkerState state)
{
	InterlockedExchange(&FState, (LONG)state);
	Synchronize(&DoStateChange);
}

// ---------------------------------------------------------------------------
// 以下兩個方法在 UI 執行緒執行
void __fastcall TDemoWorker::DoStateChange()
{
	if (FOnStateChange)
		FOnStateChange(this);
}

void __fastcall TDemoWorker::DoProgress()
{
	if (FOnProgress)
		FOnProgress(this);
}

// ---------------------------------------------------------------------------
void __fastcall TDemoWorker::Execute()
{
	SetState(wsStarting);

	if (SleepUnlessTerminated(FInitDelay))
	{
		SetState(wsRunning);
		while (SleepUnlessTerminated(FInterval))
		{
			InterlockedExchangeAdd(&FCounter, FStep);
			Queue(&DoProgress);
		}
	}

	SetState(wsStopped);
}
