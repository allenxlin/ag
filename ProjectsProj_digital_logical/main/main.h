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
	void __fastcall SpExchangeClick(TObject *Sender);
	void __fastcall BtnGenClick(TObject *Sender);
	void __fastcall SbSelectBlockesMouseWheel(TObject *Sender, TShiftState Shift, int WheelDelta,
          TPoint &MousePos, bool &Handled);
	void __fastcall BtnSendDataClick(TObject *Sender);
	void __fastcall BtnRandomClick(TObject *Sender);
	void __fastcall Co_selectChange(TObject *Sender);
	void __fastcall Ti_cpuTimer(TObject *Sender);
	void __fastcall FormMouseWheel(TObject *Sender, TShiftState Shift, int WheelDelta,
          TPoint &MousePos, bool &Handled);
private:	// User declarations
	void LoadImageToImage(TImage *image, const String &filename);
	void IplImage_To_Bitmap(IplImage *pIplImg, Graphics::TBitmap *BMP, bool Flip = false);
	std::vector<TCheckBox*> CbList; // 專門用來記住所有 CheckBox 的指標
  void delay(DWORD DT, unsigned short FreeType);
public:		// User declarations
	__fastcall TFo_main(TComponent* Owner);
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
