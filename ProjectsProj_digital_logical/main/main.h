//---------------------------------------------------------------------------

#ifndef mainH
#define mainH
//---------------------------------------------------------------------------
#include <System.Classes.hpp>
#include <Vcl.Controls.hpp>
#include <Vcl.StdCtrls.hpp>
#include <Vcl.Forms.hpp>
#include <Vcl.Buttons.hpp>
#include <Vcl.ExtCtrls.hpp>
#include <Vcl.Imaging.jpeg.hpp>
#include <opencv2/core/core_c.h>
#include <opencv2/highgui/highgui_c.h>
#include <opencv2/imgproc/imgproc_c.h>
#include <Set>
#include <vector>
#include <math.h>
#include "WorkerThread.h"
//---------------------------------------------------------------------------
class TFo_main : public TForm
{
__published:	// IDE-managed Components
	TLabeledEdit *LaeBoxNumber;
	TSpeedButton *SpExchange;
	TImage *ImgCanvas;
	TScrollBox *SbSelectBlockes;
	TFlowPanel *FpBoxPanel;
	TButton *BtnGen;
	TButton *BtnSendData;
	TButton *BtnRandom;
	TLabeledEdit *LaeBinary;
	TLabeledEdit *LaeHex;
	TLabeledEdit *LaeDecimal;
	TComboBox *Co_select;
	TLabel *La_cpu;
	TTimer *Ti_cpu;
	TPanel *Pn_nav;
	TLabel *La_navTitle;
	TListBox *Lb_nav;
	TPanel *Pn_status;
	TLabel *La_language;
	TPanel *Pn_content;
	TPanel *Pn_header;
	TLabel *La_title;
	TLabel *La_desc;
	TPanel *Pn_pageLogic;
	TGroupBox *Gb_generate;
	TGroupBox *Gb_radix;
	TPanel *Pn_pageImage;
	TPanel *Pn_pageDraw;
	TPanel *Pn_drawFrame;
	TImage *Img_draw;
	TGroupBox *Gb_drawTool;
	TLabel *La_drawPos;
	TLabel *La_drawHint;
	TButton *BtnDrawClear;
	TPanel *Pn_pageThread;
	TGroupBox *Gb_threadA;
	TLabel *La_thAState;
	TLabel *La_thACount;
	TLabel *La_thAInfo;
	TButton *BtnThAStart;
	TButton *BtnThAStop;
	TButton *BtnThAInc;
	TGroupBox *Gb_threadB;
	TLabel *La_thBState;
	TLabel *La_thBCount;
	TLabel *La_thBInfo;
	TButton *BtnThBStart;
	TButton *BtnThBStop;
	TButton *BtnThBInc;
	TGroupBox *Gb_threadLog;
	TMemo *Me_threadLog;
	TButton *BtnThreadLogClear;
	void __fastcall SpExchangeClick(TObject *Sender);
	void __fastcall BtnGenClick(TObject *Sender);
	void __fastcall SbSelectBlockesMouseWheel(TObject *Sender, TShiftState Shift, int WheelDelta,
          TPoint &MousePos, bool &Handled);
	void __fastcall BtnSendDataClick(TObject *Sender);
	void __fastcall BtnRandomClick(TObject *Sender);
	void __fastcall Co_selectChange(TObject *Sender);
	void __fastcall Ti_cpuTimer(TObject *Sender);
	void __fastcall Lb_navClick(TObject *Sender);
	void __fastcall Lb_navDrawItem(TWinControl *Control, int Index, TRect &Rect,
		TOwnerDrawState State);
	void __fastcall Img_drawMouseDown(TObject *Sender, TMouseButton Button, TShiftState Shift,
		int X, int Y);
	void __fastcall Img_drawMouseMove(TObject *Sender, TShiftState Shift, int X, int Y);
	void __fastcall Img_drawMouseUp(TObject *Sender, TMouseButton Button, TShiftState Shift,
		int X, int Y);
	void __fastcall Img_drawMouseLeave(TObject *Sender);
	void __fastcall BtnDrawClearClick(TObject *Sender);
	void __fastcall BtnThreadStartClick(TObject *Sender);
	void __fastcall BtnThreadStopClick(TObject *Sender);
	void __fastcall BtnThreadIncClick(TObject *Sender);
	void __fastcall BtnThreadLogClearClick(TObject *Sender);
	void __fastcall FormMouseWheel(TObject *Sender, TShiftState Shift, int WheelDelta,
          TPoint &MousePos, bool &Handled);
private:	// User declarations
	// Left navigation: one content panel per demo page
	struct DemoPage
	{
		TPanel *Panel;
		String Title;
		String Description;
	};
	std::vector<DemoPage> FPages;
	void AddPage(TPanel *panel, const String &title, const String &description);
	void ShowPage(int index);
	// Draw page (from Drew2): FDrawBuffer keeps the committed lines,
	// Img_draw shows FDrawBuffer plus the rubber-band line or crosshair
	Graphics::TBitmap *FDrawBuffer;
	bool FIsDrawing;
	TPoint FDrawStart;
	void InitDrawPage();
	void ClearDrawCanvas();
	void RestoreDrawCanvas();
	void DrawCrosshair(int X, int Y);
	// Thread page (from TheadTest): two background workers shown live.
	// Button Tag = slot index (0 = A, 1 = B)
	struct ThreadSlot
	{
		TDemoWorker *Worker;
		String Name;
		int InitDelay;
		int Interval;
		TLabel *State;
		TLabel *Count;
		TLabel *Info;
		TButton *Start;
		TButton *Stop;
		TButton *Inc;
	};
	ThreadSlot FSlots[2];
	void InitThreadPage();
	void StartWorker(int slot);
	void FreeWorker(int slot);
	void UpdateThreadSlot(int slot);
	void ThreadLog(const String &text);
	void __fastcall WorkerStateChange(TObject *Sender);
	void __fastcall WorkerProgress(TObject *Sender);
	void LoadImageToImage(TImage *image, const String &filename);
	void IplImage_To_Bitmap(IplImage *pIplImg, Graphics::TBitmap *BMP, bool Flip = false);
	std::vector<TCheckBox*> CbList; // 專門用來記住所有 CheckBox 的指標
  void delay(DWORD DT, unsigned short FreeType);
public:		// User declarations
	__fastcall TFo_main(TComponent* Owner);
	__fastcall ~TFo_main();
	String strBmpFileName;
	TBitmap *bmp_origin;
	IplImage *Img_Source_Temp;
	std::set<int> selectBlockSet;
	String str_component_context;	//2026/07/16
	void __fastcall TFo_main::CheckBoxClick(TObject *Sender);
};
//---------------------------------------------------------------------------
// Replace characters not allowed in Windows file names (\ / : * ? " < > |),
// spaces and control characters with '_'. Empty or blank input returns "0".
String SanitizeString(const String &input);
//---------------------------------------------------------------------------
extern PACKAGE TFo_main *Fo_main;
//---------------------------------------------------------------------------
#endif
