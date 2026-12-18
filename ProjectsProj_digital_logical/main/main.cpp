// ---------------------------------------------------------------------------

#include <vcl.h>
#pragma hdrstop
#include <cstdlib>
#include "main.h"
// ---------------------------------------------------------------------------
#pragma package(smart_init)
#pragma resource "*.dfm"
TFo_main *Fo_main;

// ---------------------------------------------------------------------------
void Language_switch(int select_index)
{
	switch (select_index)
	{
	case 0:
		Fo_main->str_component_context = L"項目 ";
		break;
	case 1:
		Fo_main->str_component_context = L"item ";
		break;
	case 2:
		Fo_main->str_component_context = L"项目 ";
		break;
	default: ;
	}
}

// ---------------------------------------------------------------------------
// 取得整體 CPU 使用率（%），取自 test logical offset
// 以 GetSystemTimes 計算兩次呼叫之間的差值；第一次呼叫只建立基準。失敗回傳 -1
static double GetCPUUsage()
{
	static ULARGE_INTEGER pre_idleTime = {0}, pre_kernelTime = {0}, pre_userTime = {0};
	FILETIME idleTime, kernelTime, userTime;

	if (!GetSystemTimes(&idleTime, &kernelTime, &userTime))
		return -1.0;

	ULARGE_INTEGER idle, kernel, user;
	idle.LowPart = idleTime.dwLowDateTime;
	idle.HighPart = idleTime.dwHighDateTime;
	kernel.LowPart = kernelTime.dwLowDateTime;
	kernel.HighPart = kernelTime.dwHighDateTime;
	user.LowPart = userTime.dwLowDateTime;
	user.HighPart = userTime.dwHighDateTime;

	unsigned __int64 diff_idle = idle.QuadPart - pre_idleTime.QuadPart;
	unsigned __int64 diff_kernel = kernel.QuadPart - pre_kernelTime.QuadPart;
	unsigned __int64 diff_user = user.QuadPart - pre_userTime.QuadPart;
	unsigned __int64 total = diff_kernel + diff_user; // kernel 時間已包含 idle

	pre_idleTime = idle;
	pre_kernelTime = kernel;
	pre_userTime = user;

	if (total == 0)
		return 0.0;
	return (double)(total - diff_idle) / total * 100.0;
}

// ---------------------------------------------------------------------------
// 通用字串消毒函式（取自 test logical offset）：
// Windows 檔名禁用字元 \ / : * ? " < > |、空白、Tab、換行與不可見字元 (< 32) 一律換成 '_'
// 空字串或只有空白時回傳預設值 "0"
String SanitizeString(const String &input)
{
	String output = input.Trim();
	if (output.IsEmpty())
		return L"0";

	const String illegalChars = L"\\/:*?\"<>| \t\r\n";
	for (int i = 1; i <= output.Length(); i++) // UnicodeString 索引從 1 開始
	{
		if (illegalChars.Pos(output[i]) > 0 || output[i] < 32)
			output[i] = L'_';
	}
	return output;
}

// ---------------------------------------------------------------------------
__fastcall TFo_main::TFo_main(TComponent* Owner) : TForm(Owner)
{
	bmp_origin = new TBitmap;
	// 以 exe 所在資料夾為基準（exe\ 與 image\ 同層），不受工作目錄影響
	String exeDir = ExtractFilePath(Application->ExeName);
	strBmpFileName = ExpandFileName(exeDir + L"..\\image\\bmp\\NG_2.jpg");
	if (!FileExists(strBmpFileName))
	{
		strBmpFileName = exeDir + L"refresh.bmp";
	}
	if (FileExists(strBmpFileName))
		LoadImageToImage(ImgCanvas, strBmpFileName);
	else
		ShowMessage(L"找不到圖片：" + strBmpFileName);
	FpBoxPanel->Width = SbSelectBlockes->ClientWidth - 5;

	// CPU 使用率：先取樣一次當基準，之後每秒更新
	GetCPUUsage();
	Ti_cpu->Interval = 1000;
	Ti_cpu->Enabled = true;

	InitDrawPage();
	InitThreadPage();

	// 左側導覽：每個展示功能對應內容區的一個 Panel
	AddPage(Pn_pageLogic, L"邏輯運算", L"動態產生勾選元件，將勾選結果轉為二進位、十六進位與十進位");
	AddPage(Pn_pageImage, L"影像處理", L"使用 OpenCV 將圖片轉為灰階並二值化（門檻值 128）");
	AddPage(Pn_pageDraw, L"繪圖", L"滑鼠拖曳畫直線，以雙緩衝底圖保存線段，即時顯示伸縮線與十字準星");
	AddPage(Pn_pageThread, L"多執行緒", L"兩條背景執行緒各自依間隔累加，UI 即時顯示狀態與計數，並記錄執行緒事件");
	ShowPage(0);
}

// ---------------------------------------------------------------------------
__fastcall TFo_main::~TFo_main()
{
	// 關閉前先停止並釋放背景執行緒，避免執行緒還在存取已釋放的畫面
	FreeWorker(0);
	FreeWorker(1);
	delete FDrawBuffer;
}

// ===========================================================================
// 繪圖頁（整併自 Drew2）
// FDrawBuffer 保存已固定的線段；Img_draw 每次先貼回底圖，再疊上伸縮線或十字準星，
// 因此移動滑鼠時不會留下殘影。
// ===========================================================================
void TFo_main::InitDrawPage()
{
	FIsDrawing = false;
	FDrawBuffer = new Graphics::TBitmap();
	FDrawBuffer->SetSize(Img_draw->Width, Img_draw->Height);
	Img_draw->Picture->Assign(FDrawBuffer);
	ClearDrawCanvas();
}

// ---------------------------------------------------------------------------
// 底圖填白並同步到畫面
void TFo_main::ClearDrawCanvas()
{
	FDrawBuffer->Canvas->Brush->Color = clWhite;
	FDrawBuffer->Canvas->FillRect(TRect(0, 0, FDrawBuffer->Width, FDrawBuffer->Height));
	FIsDrawing = false;
	RestoreDrawCanvas();
}

// ---------------------------------------------------------------------------
// 用底圖覆蓋畫面，擦除上一次的伸縮線或十字準星
void TFo_main::RestoreDrawCanvas()
{
	Img_draw->Canvas->Draw(0, 0, FDrawBuffer);
}

// ---------------------------------------------------------------------------
// 滑鼠位置的局部十字準星（只畫在畫面上，不寫入底圖）
void TFo_main::DrawCrosshair(int X, int Y)
{
	TCanvas *canvas = Img_draw->Canvas;
	canvas->Pen->Mode = pmCopy;
	canvas->Pen->Color = clRed;
	canvas->Pen->Width = 1;
	canvas->MoveTo(X - 20, Y);
	canvas->LineTo(X + 20, Y);
	canvas->MoveTo(X, Y - 20);
	canvas->LineTo(X, Y + 20);
}

// ---------------------------------------------------------------------------
void __fastcall TFo_main::Img_drawMouseDown(TObject *Sender, TMouseButton Button,
		TShiftState Shift, int X, int Y)
{
	if (Button == mbLeft)
	{
		// 記錄起點 A，並立刻擦掉十字準星
		FIsDrawing = true;
		FDrawStart = TPoint(X, Y);
		RestoreDrawCanvas();
	}
	else if (Button == mbRight)
	{
		ClearDrawCanvas();
	}
}

// ---------------------------------------------------------------------------
void __fastcall TFo_main::Img_drawMouseMove(TObject *Sender, TShiftState Shift, int X, int Y)
{
	La_drawPos->Caption = L"座標：X " + IntToStr(X) + L", Y " + IntToStr(Y);

	RestoreDrawCanvas();

	if (FIsDrawing)
	{
		// 拖曳中：從起點 A 到目前位置的伸縮線
		TCanvas *canvas = Img_draw->Canvas;
		canvas->Pen->Mode = pmCopy;
		canvas->Pen->Color = clBlack;
		canvas->Pen->Width = 2;
		canvas->MoveTo(FDrawStart.X, FDrawStart.Y);
		canvas->LineTo(X, Y);
	}
	else
	{
		DrawCrosshair(X, Y);
	}
}

// ---------------------------------------------------------------------------
void __fastcall TFo_main::Img_drawMouseUp(TObject *Sender, TMouseButton Button,
		TShiftState Shift, int X, int Y)
{
	if (Button != mbLeft || !FIsDrawing)
		return;

	// 把伸縮線固定到底圖（終點 B），再同步到畫面
	FDrawBuffer->Canvas->Pen->Mode = pmCopy;
	FDrawBuffer->Canvas->Pen->Color = clBlack;
	FDrawBuffer->Canvas->Pen->Width = 2;
	FDrawBuffer->Canvas->MoveTo(FDrawStart.X, FDrawStart.Y);
	FDrawBuffer->Canvas->LineTo(X, Y);

	FIsDrawing = false;
	RestoreDrawCanvas();
	DrawCrosshair(X, Y);
}

// ---------------------------------------------------------------------------
// 滑鼠離開畫布時清掉十字準星，避免殘留
void __fastcall TFo_main::Img_drawMouseLeave(TObject *Sender)
{
	if (FIsDrawing)
		return;
	RestoreDrawCanvas();
	La_drawPos->Caption = L"座標：--";
}

// ---------------------------------------------------------------------------
void __fastcall TFo_main::BtnDrawClearClick(TObject *Sender)
{
	ClearDrawCanvas();
}

// ===========================================================================
// 多執行緒頁（整併自 TheadTest）
// 每條 TDemoWorker 在背景依自己的間隔累加計數：
// - 狀態變更以 Synchronize 通知（背景執行緒等 UI 處理完才繼續）
// - 計數更新以 Queue 通知（背景執行緒不等待）
// UI 隨時可以手動累加或停止，畫面不會被背景工作卡住。
// ===========================================================================
void TFo_main::InitThreadPage()
{
	Randomize();

	FSlots[0].Name = L"Thread A";
	FSlots[0].InitDelay = 1000;
	FSlots[0].Interval = 300;
	FSlots[0].State = La_thAState;
	FSlots[0].Count = La_thACount;
	FSlots[0].Info = La_thAInfo;
	FSlots[0].Start = BtnThAStart;
	FSlots[0].Stop = BtnThAStop;
	FSlots[0].Inc = BtnThAInc;

	FSlots[1].Name = L"Thread B";
	FSlots[1].InitDelay = 3000;
	FSlots[1].Interval = 1000;
	FSlots[1].State = La_thBState;
	FSlots[1].Count = La_thBCount;
	FSlots[1].Info = La_thBInfo;
	FSlots[1].Start = BtnThBStart;
	FSlots[1].Stop = BtnThBStop;
	FSlots[1].Inc = BtnThBInc;

	for (int i = 0; i < 2; i++)
	{
		FSlots[i].Worker = NULL;
		FSlots[i].Start->Tag = i;
		FSlots[i].Stop->Tag = i;
		FSlots[i].Inc->Tag = i;
		UpdateThreadSlot(i);
	}

	ThreadLog(L"UI 執行緒 ID " + IntToStr((int)GetCurrentThreadId()) + L"，按「啟動」建立背景執行緒");
}

// ---------------------------------------------------------------------------
void TFo_main::StartWorker(int slot)
{
	ThreadSlot &s = FSlots[slot];
	if (s.Worker)
	{
		if (s.Worker->GetState() != wsStopped)
			return; // 仍在執行中，不重複建立
		FreeWorker(slot); // 已停止：先回收舊執行緒再重建
	}

	int step = Random(10) + 1;
	s.Worker = new TDemoWorker(slot, s.InitDelay, s.Interval, step);
	s.Worker->OnStateChange = WorkerStateChange;
	s.Worker->OnProgress = WorkerProgress;
	s.Worker->Start();

	ThreadLog(s.Name + L" 建立並啟動（初始延遲 " + IntToStr(s.InitDelay) + L" ms，步階 +" +
		IntToStr(step) + L"）");
	UpdateThreadSlot(slot);
}

// ---------------------------------------------------------------------------
// 要求停止 → 等待結束 → 移除尚未處理的 Queue 通知 → 釋放
void TFo_main::FreeWorker(int slot)
{
	TDemoWorker *w = FSlots[slot].Worker;
	if (!w)
		return;

	w->Terminate();
	w->WaitFor(); // 在 UI 執行緒等待時仍會處理 Synchronize，不會互相卡住
	TThread::RemoveQueuedEvents(w);
	delete w;
	FSlots[slot].Worker = NULL;
}

// ---------------------------------------------------------------------------
void TFo_main::UpdateThreadSlot(int slot)
{
	ThreadSlot &s = FSlots[slot];
	TDemoWorker *w = s.Worker;
	TWorkerState state = w ? w->GetState() : wsStopped;

	String stateText;
	TColor stateColor;
	if (!w)
	{
		stateText = L"未啟動";
		stateColor = clGrayText;
	}
	else if (state == wsStarting)
	{
		stateText = L"建立中（初始延遲）";
		stateColor = (TColor)RGB(186, 117, 23);
	}
	else if (state == wsRunning)
	{
		stateText = L"執行中";
		stateColor = (TColor)RGB(59, 109, 17);
	}
	else
	{
		stateText = L"已停止";
		stateColor = clGrayText;
	}
	s.State->Caption = L"狀態：" + stateText;
	s.State->Font->Color = stateColor;

	s.Count->Caption = w ? IntToStr(w->GetCounter()) : String(L"0");
	if (w)
		s.Info->Caption = L"間隔 " + IntToStr(w->GetInterval()) + L" ms，步階 +" + IntToStr(w->GetStep());
	else
		s.Info->Caption = L"間隔 " + IntToStr(s.Interval) + L" ms，步階啟動時隨機（1～10）";

	s.Start->Enabled = (!w || state == wsStopped);
	s.Stop->Enabled = (w && state != wsStopped);
	s.Inc->Enabled = (w && state == wsRunning);
}

// ---------------------------------------------------------------------------
void TFo_main::ThreadLog(const String &text)
{
	Me_threadLog->Lines->Add(FormatDateTime(L"hh:nn:ss.zzz", Now()) + L"  " + text);
	while (Me_threadLog->Lines->Count > 500)
		Me_threadLog->Lines->Delete(0);
}

// ---------------------------------------------------------------------------
// Synchronize：在 UI 執行緒執行，背景執行緒等待中，狀態不會在此期間改變
void __fastcall TFo_main::WorkerStateChange(TObject *Sender)
{
	TDemoWorker *w = static_cast<TDemoWorker*>(Sender);
	int slot = w->GetSlot();
	const String &name = FSlots[slot].Name;

	switch (w->GetState())
	{
	case wsStarting:
		ThreadLog(name + L" 開始執行（背景執行緒 ID " + IntToStr((int)w->ThreadID) + L"），初始化中…");
		break;
	case wsRunning:
		ThreadLog(name + L" 就緒，每 " + IntToStr(w->GetInterval()) + L" ms 自動累加 +" +
			IntToStr(w->GetStep()));
		break;
	case wsStopped:
		ThreadLog(name + L" 已停止，最終計數 " + IntToStr(w->GetCounter()));
		break;
	}
	UpdateThreadSlot(slot);
}

// ---------------------------------------------------------------------------
// Queue：背景執行緒不等待，UI 有空時才更新計數
void __fastcall TFo_main::WorkerProgress(TObject *Sender)
{
	TDemoWorker *w = static_cast<TDemoWorker*>(Sender);
	FSlots[w->GetSlot()].Count->Caption = IntToStr(w->GetCounter());
}

// ---------------------------------------------------------------------------
void __fastcall TFo_main::BtnThreadStartClick(TObject *Sender)
{
	StartWorker(static_cast<TComponent*>(Sender)->Tag);
}

// ---------------------------------------------------------------------------
// 只送出停止要求，不在 UI 執行緒等待；執行緒結束時會以 Synchronize 回報
void __fastcall TFo_main::BtnThreadStopClick(TObject *Sender)
{
	int slot = static_cast<TComponent*>(Sender)->Tag;
	ThreadSlot &s = FSlots[slot];
	if (!s.Worker || s.Worker->GetState() == wsStopped)
		return;

	s.Worker->Terminate();
	s.State->Caption = L"狀態：停止中…";
	s.Stop->Enabled = false;
	s.Inc->Enabled = false;
	ThreadLog(s.Name + L" 收到停止要求");
}

// ---------------------------------------------------------------------------
// 在 UI 執行緒手動累加，與背景累加共用同一個 Interlocked 計數
void __fastcall TFo_main::BtnThreadIncClick(TObject *Sender)
{
	int slot = static_cast<TComponent*>(Sender)->Tag;
	ThreadSlot &s = FSlots[slot];
	if (!s.Worker || s.Worker->GetState() != wsRunning)
		return;

	int value = s.Worker->AddStep();
	s.Count->Caption = IntToStr(value);
	ThreadLog(s.Name + L" 手動 +" + IntToStr(s.Worker->GetStep()) + L" → " + IntToStr(value));
}

// ---------------------------------------------------------------------------
void __fastcall TFo_main::BtnThreadLogClearClick(TObject *Sender)
{
	Me_threadLog->Clear();
}

// ---------------------------------------------------------------------------
void TFo_main::AddPage(TPanel *panel, const String &title, const String &description)
{
	DemoPage page;
	page.Panel = panel;
	page.Title = title;
	page.Description = description;
	FPages.push_back(page);
	Lb_nav->Items->Add(title);
}

// ---------------------------------------------------------------------------
void TFo_main::ShowPage(int index)
{
	if (index < 0 || index >= (int)FPages.size())
		return;

	for (int i = 0; i < (int)FPages.size(); i++)
		FPages[i].Panel->Visible = (i == index);

	La_title->Caption = FPages[index].Title;
	La_desc->Caption = FPages[index].Description;
	Lb_nav->ItemIndex = index;
}

// ---------------------------------------------------------------------------
void __fastcall TFo_main::Lb_navClick(TObject *Sender)
{
	ShowPage(Lb_nav->ItemIndex);
}

// ---------------------------------------------------------------------------
// 導覽項目：選取中以淺藍底、左側色條標示
void __fastcall TFo_main::Lb_navDrawItem(TWinControl *Control, int Index, TRect &Rect,
		TOwnerDrawState State)
{
	TCanvas *canvas = Lb_nav->Canvas;
	bool selected = State.Contains(odSelected);

	canvas->Brush->Color = selected ? (TColor)RGB(229, 239, 250) : Lb_nav->Color;
	canvas->FillRect(Rect);
	if (selected)
	{
		canvas->Brush->Color = (TColor)RGB(24, 95, 165);
		canvas->FillRect(TRect(Rect.Left, Rect.Top + 6, Rect.Left + 3, Rect.Bottom - 6));
	}

	canvas->Brush->Style = bsClear;
	canvas->Font->Color = selected ? (TColor)RGB(12, 68, 124) : clWindowText;
	canvas->Font->Style = selected ? (TFontStyles() << fsBold) : TFontStyles();
	TRect textRect(Rect.Left + 14, Rect.Top, Rect.Right, Rect.Bottom);
	DrawText(canvas->Handle, Lb_nav->Items->Strings[Index].c_str(), -1, &textRect,
			DT_LEFT | DT_VCENTER | DT_SINGLELINE);
	canvas->Brush->Style = bsSolid;

	// 不畫系統的虛線焦點框
	if (State.Contains(odFocused))
		canvas->DrawFocusRect(Rect);
}

// ---------------------------------------------------------------------------
void TFo_main::LoadImageToImage(TImage *image, const String &filename)
{
	TPicture *picture = new TPicture();
	try
	{
		picture->LoadFromFile(filename);
		if (!picture->Graphic->Empty)
		{
			// 設定圖片的渲染大小
			image->Proportional = true;
			// 禁止拉伸，保持原始比例
			image->Stretch = false;
			// 設定畫布圖片的大小
			image->Width = 240;
			image->Height = 240;
			image->Picture = picture;
		}
		else
		{
			ShowMessage("Failed to load image.");
		}
	}
	__finally
	{
		delete picture;
	}
}

// 變更為切換顯示
void __fastcall TFo_main::SpExchangeClick(TObject *Sender)
{
	// 1. 準備 TBitmap
	TBitmap *bmp = new TBitmap();
	bmp->Assign(ImgCanvas->Picture->Graphic);
	bmp->PixelFormat = pf24bit;

	// 2. 建立 src 並分配「獨立」記憶體
	IplImage* src = cvCreateImage(cvSize(bmp->Width, bmp->Height), IPL_DEPTH_8U, 3);

	// 3. 將 Bitmap 資料「安全複製」到 src
	for (int y = 0; y < bmp->Height; y++)
	{
		// 這裡我們一行一行複製，避免 widthStep 不一致的問題
		memcpy(src->imageData + (y * src->widthStep), bmp->ScanLine[y], bmp->Width * 3);
	}

	// 4. 建立 gray 並分配記憶體
	IplImage *gray = cvCreateImage(cvSize(bmp->Width, bmp->Height), IPL_DEPTH_8U, 1);

	// 5. 執行運算 (現在 src 和 gray 都有獨立且正確的空間了)
	try
	{
		cvCvtColor(src, gray, CV_BGR2GRAY);
		cvThreshold(gray, gray, 128, 255, CV_THRESH_BINARY);
	}
	catch (...)
	{
		ShowMessage("OpenCV Processing Error!");
	}

	// 6. 將結果顯示回 ImgCanvas (或是另一個 TImage)
	TBitmap *outBmp = new TBitmap();
	try
	{
		outBmp->PixelFormat = pf8bit; // 8位元灰階格式
		outBmp->Width = gray->width;
		outBmp->Height = gray->height;

		// 設定灰階調色盤 (Palette)
		LOGPALETTE *pal = (LOGPALETTE*)new char[sizeof(LOGPALETTE) + (256 * sizeof(PALETTEENTRY))];
		pal->palVersion = 0x300;
		pal->palNumEntries = 256;
		for (int i = 0; i < 256; i++)
		{
			pal->palPalEntry[i].peRed = (Byte)i;
			pal->palPalEntry[i].peGreen = (Byte)i;
			pal->palPalEntry[i].peBlue = (Byte)i;
			pal->palPalEntry[i].peFlags = 0;
		}
		outBmp->Palette = CreatePalette(pal);
		delete[]pal;

		// 將 OpenCV 的 gray 資料複製到 outBmp (必須在 Release 之前！)
		for (int y = 0; y < gray->height; y++)
		{
			memcpy(outBmp->ScanLine[y], gray->imageData + (y * gray->widthStep), gray->width);
		}

		// 將處理好的 Bitmap 丟回給畫面的 TImage
		ImgCanvas->Picture->Assign(outBmp);
	}
	__finally
	{
		delete outBmp; // 釋放暫存的 TBitmap 物件
	}

	// 7. 釋放
	cvReleaseImage(&src);
	cvReleaseImage(&gray);
	delete bmp;
}
// ---------------------------------------------------------------------------

void TFo_main::IplImage_To_Bitmap(IplImage * pIplImg, Graphics::TBitmap * BMP, bool Flip)
{
	if (Flip == true)
		cvFlip(pIplImg);

	if ((BMP->Width != pIplImg->width) || (BMP->Width != pIplImg->width) ||
			(BMP->PixelFormat != pf24bit))
	{
		BMP->Width = pIplImg->width;
		BMP->Height = pIplImg->height;
		BMP->PixelFormat = pf24bit;
	}

	memcpy(BMP->ScanLine[pIplImg->height - 1], pIplImg->imageData, pIplImg->imageSize);
	// 用memcpy把OpenCV的影像複製到TImage去
	// cvReleaseImage(&pIplImg);
}

void __fastcall TFo_main::BtnGenClick(TObject *Sender)
{
	int number = StrToIntDef(LaeBoxNumber->Text, 10);
	if (number > 64)
	{
		LaeBoxNumber->Text = IntToStr(64);
		number = 64;
	}
	CbList.clear();
	// 清除既有資料
	for (int i = FpBoxPanel->ControlCount - 1; i >= 0; i--)
	{
		delete FpBoxPanel->Controls[i];
	}
	// 建立資料
	int select_language_index = Co_select->ItemIndex < 0 ? 0 : Co_select->ItemIndex;
	Language_switch(select_language_index);
	for (int i = 0; i < number; i++)
	{
		TCheckBox *cb = new TCheckBox(this);
		cb->Parent = FpBoxPanel;
		cb->Caption = str_component_context + FormatFloat("000", i + 1);
		// this->Canvas->Font->Assign(cb->Font);
		// int textW = this->Canvas->TextWidth(cb->Caption);
		// cb->Width = textW + 30;
		cb->Width = 80;
		cb->Margins->Bottom = 5;
		cb->Margins->Left = 5;
		cb->AlignWithMargins = true;
		cb->Tag = i + 1;
		// Click 事件寫入資料區，確認鍵使用資料區
		cb->OnClick = CheckBoxClick;
		// 加入容器中，方便未來存取
		CbList.push_back(cb);
	}
	FpBoxPanel->AutoSize = true; // 讓它根據內容撐開
	if (FpBoxPanel->Height < SbSelectBlockes->ClientHeight)
	{
		FpBoxPanel->AutoSize = false;
		FpBoxPanel->Height = SbSelectBlockes->ClientHeight;
	}
	unsigned int value = (unsigned int)ceil((double)number / 4);
	OutputDebugString(UIntToStr(value).c_str());
}

// ---------------------------------------------------------------------------
void __fastcall TFo_main::SbSelectBlockesMouseWheel(TObject *Sender, TShiftState Shift,
		int WheelDelta, TPoint &MousePos, bool &Handled)
{
	// WheelDelta 正值為向上捲，負值為向下捲
	// 每次捲動 20 像素 (可依需求調整)
	SbSelectBlockes->VertScrollBar->Position -= (WheelDelta / 6);
	Handled = true; // 告訴系統我們已經處理過這個事件了
}
// ---------------------------------------------------------------------------



void __fastcall TFo_main::BtnSendDataClick(TObject *Sender)
{
	// 選擇組別後，確認鍵
	// 轉成 binary
	int number = StrToIntDef(LaeBoxNumber->Text, 10);
	char *cResultValue = new char[number + 1];
	memset(cResultValue, '0', number);
	cResultValue[number] = '\0';
	for (std::set<int>::iterator it = selectBlockSet.begin(); it != selectBlockSet.end(); ++it)
	{
		String msg = "CheckBox selectBlockSet: " + IntToStr(*it);
		cResultValue[number - *it] = '1';
		OutputDebugString(msg.c_str());
	}
	LaeBinary->Text = cResultValue;
	// 十進制轉換
	unsigned __int64 decimalValue = 0;
	for (int i = 0; i < number; i++)
	{
		decimalValue <<= 1; // 左移 1 位，相當於乘以 2
		if (cResultValue[i] == '1')
		{
			decimalValue += 1; // 如果該位元是 '1'，則加 1
		}
	}
	// 轉回字串顯示
	LaeDecimal->Text = UIntToStr(decimalValue);

	// 十六進制轉換
	// 假設 decimalValue 是 255
	LaeHex->Text = IntToHex((__int64)decimalValue, 2); // 結果會是 "FF"

	delete[]cResultValue;

	Application->ProcessMessages();
	// BtnGen->Caption = "Build";
	BtnGen->Enabled = false;
	BtnGen->Caption = "XDXDXD";
	delay(1000, true);

	BtnGen->Caption = "Build";
	BtnGen->Enabled = true;
	DynamicArray<bool>StatusArray;
	int i = number / 2 + 1;
	StatusArray.Length = i;
	for (int i = 0; i < StatusArray.Length; i++)
	{
		if (i == 1)
		{
			StatusArray[i] = false;
		}
		else
		{
			StatusArray[i] = true;
		}
		String msg2 = StatusArray[i] ? "true" : "false";
		String msg1 = "StatusArray[" + IntToStr(i) + "]: ";
		OutputDebugString((msg1 + msg2).c_str());
	}
}
// ---------------------------------------------------------------------------

void __fastcall TFo_main::CheckBoxClick(TObject *Sender)
{
	TCheckBox *cb = (TCheckBox*)Sender;
	if (cb->Checked)
	{
		selectBlockSet.insert(cb->Tag);
	}
	else
	{
		selectBlockSet.erase(cb->Tag);
	}

}

//
void __fastcall TFo_main::BtnRandomClick(TObject *Sender)
{
	// 資料檢查
	if (CbList.empty())
	{
		return;
	}
	// 目前資料的隨機選取，可新增功能(勾選、設定數值)
	for (size_t i = 0; i < CbList.size(); i++)
	{
		// 隨機數：0 或 1
		bool randomStatus = (rand() % 2 == 0);
		CbList[i]->Checked = randomStatus;
	}

}

// ---------------------------------------------------------------------------
void TFo_main::delay(DWORD DT, unsigned short FreeType)
{
	if (DT == 0)
		return;

	unsigned __int64 Time_Tick;
	Time_Tick = GetTickCount64();
	while ((GetTickCount64() - Time_Tick) < DT)
	{
		if ((GetTickCount64() - Time_Tick) <= 0)
		{
			Time_Tick = GetTickCount64();
		}
		Application->ProcessMessages();
	}
}

void __fastcall TFo_main::Co_selectChange(TObject *Sender)
{
	int select_language_index = Co_select->ItemIndex < 0 ? 0 : Co_select->ItemIndex;
	Language_switch(select_language_index);
	for (size_t i = 0; i < CbList.size(); i++)
	{
		if (CbList[i] != NULL)
		{
			CbList[i]->Caption = str_component_context + FormatFloat("000", i + 1); ;
		}
	}
}
// ---------------------------------------------------------------------------
// TForm 來決定鼠標對象(Target)的滾動距離
void __fastcall TFo_main::FormMouseWheel(TObject *Sender, TShiftState Shift, int WheelDelta,
		TPoint &MousePos, bool &Handled)
{
	// 1. 將螢幕的滑鼠絕對座標 (MousePos) 轉換為 SbSelectBlockes (TScrollBox) 的相對座標
	TPoint localPos = SbSelectBlockes->ScreenToClient(MousePos);

	// 2. 檢查滑鼠游標此時是否在 SbSelectBlockes 的顯示區域 (ClientRect) 範圍內
	if (PtInRect(SbSelectBlockes->ClientRect, localPos))
	{
		// 3. 如果在範圍內，我們手動控制滾動條移動
		// WheelDelta > 0 代表向上滾，< 0 代表向下滾。20 為每次滾動的像素距離（可自行調整）
		if (WheelDelta > 0)
		{
			SbSelectBlockes->VertScrollBar->Position -= 20;
		}
		else
		{
			SbSelectBlockes->VertScrollBar->Position += 20;
		}

		// 4. 告訴作業系統：這個滑鼠滾輪事件我已經處理完了 (Handled = true)
		// 這樣可以防止 Form 自己或是其他元件也跟著被滾動
		Handled = true;
	}
}
// ---------------------------------------------------------------------------

// ---------------------------------------------------------------------------
// 每秒更新 CPU 使用率顯示
void __fastcall TFo_main::Ti_cpuTimer(TObject *Sender)
{
	double usage = GetCPUUsage();
	if (usage >= 0)
		La_cpu->Caption = L"CPU: " + FloatToStrF(usage, ffFixed, 7, 1) + L" %";
	else
		La_cpu->Caption = L"CPU: --";
}
// ---------------------------------------------------------------------------
