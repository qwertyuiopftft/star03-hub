#include <math.h>
#define BG RGB(20,19,26)
#define FG RGB(249,248,253)
#define DIM RGB(188,186,200)
#define ACC RGB(214,255,88)
#define LAV RGB(192,173,255)
#define RULE RGB(57,55,67)
#define WARN RGB(255,184,124)
static void box(HDC c, int x, int y, int w, int h, COLORREF color, int radius) {
  HBRUSH b = CreateSolidBrush(color);
  HGDIOBJ old = SelectObject(c, b),
          pen = SelectObject(c, GetStockObject(NULL_PEN));
  RoundRect(c, x, y, x + w + 1, y + h + 1, radius * 2, radius * 2);
  SelectObject(c, old);
  SelectObject(c, pen);
  DeleteObject(b);
}
static void label(HDC c, int x, int y, int sz, int weight, COLORREF ink,
                  const char *s) {
  HFONT f = CreateFontA(-sz, 0, 0, 0, weight, 0, 0, 0, DEFAULT_CHARSET, 0, 0,
                        CLEARTYPE_QUALITY, 0, "Segoe UI");
  HGDIOBJ old = SelectObject(c, f);
  SetTextColor(c, ink);
  TextOutA(c, x, y, s, strlen(s));
  SelectObject(c, old);
  DeleteObject(f);
}
static void draw(HDC c){
 char s[128];SetBkMode(c,TRANSPARENT);
 box(c,416,0,W-416,H,BG,0);
 BITMAPINFO bi={0};bi.bmiHeader.biSize=40;bi.bmiHeader.biWidth=416;bi.bmiHeader.biHeight=-608;bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=24;
 SetDIBitsToDevice(c,0,0,416,608,0,0,0,608,art_raw,&bi,DIB_RGB_COLORS);
 const int x=456,w=448;
 if(state==READY){
 label(c,x,30,32,700,FG,"Choose firmware");
 label(c,x,84,16,600,tab?DIM:LAV,"Main profiles");
 label(c,x+156,84,16,600,tab?LAV:DIM,"Other & recovery");
 box(c,x,115,w,1,RULE,0);box(c,x+tab*156,114,tab?138:109,3,LAV,0);
 for(int j=0;j<4;j++){
 int i=tab*4+j,y=130+j*74,sel=slot==i;
 if(sel||hover==j)box(c,x-9,y,w+18,70,sel?RGB(47,43,63):RGB(35,33,45),9);
 if(!sel&&slot!=i+1&&j!=3)box(c,x,y+71,w,1,RULE,0);
 box(c,x+6,y+24,20,20,sel?LAV:DIM,10);box(c,x+8,y+26,16,16,sel?RGB(47,43,63):BG,8);
 if(sel)box(c,x+11,y+29,10,10,LAV,5);
 label(c,x+42,y+10,20,700,sel?LAV:FG,titles[i]);
 label(c,x+42,y+37,15,400,DIM,desc[i]);
 snprintf(s,sizeof s,"0x%04X",profiles[order[i]].crc);label(c,x+368,y+24,15,500,DIM,s);
 }
 label(c,x,444,16,600,FG,"Close tablet drivers and lift the pen at least 5 cm.");
 label(c,x,469,15,400,DIM,"The check restarts your tablet in bootloader mode.");
 }else{
 const char *title=state==CHECK?"Checking tablet":state==REVIEW?"Ready to install":state==WRITE?"Installing firmware":state==DONE?"All done":state==LINK?"Waiting for USB":"Update stopped";
 label(c,x,34,34,700,FG,title);
 snprintf(s,sizeof s,"%s    /    Image CRC 0x%04X",selected()->name,selected()->crc);
 label(c,x,96,17,600,LAV,s);
 box(c,x,139,w,1,RULE,0);
 if(state==WRITE||state==DONE){
 int p=state==DONE?100:pct;snprintf(s,sizeof s,"%d%%",p);
 label(c,x,161,86,700,ACC,s);
 for(int i=0;i<224;i++){
 double t=i/223.,y=306+sin(t*18)*sin(t*3.14159)*16+sin(t*6.283)*5;
 int r=1+(int)(3*(1+sin(t*17)));
 box(c,x+i*2,(int)y-r,3,r*2+1,i*100<=p*223?ACC:RULE,1);
 }
 label(c,x,376,19,600,FG,state==DONE?"CRC verified. Tablet reconnected.":pct<2?"Preparing flash memory":pct<97?"Writing firmware":pct<99?"Verifying the device CRC":"Waiting for USB");
 label(c,x,414,16,400,DIM,state==DONE?"Restart your driver and test the pen.":"Leave the pen aside and keep USB connected.");
 }else if(state==REVIEW){
 label(c,x,175,17,500,DIM,"Verified chip ID");label(c,x+266,175,18,600,ACC,"0x26A02053");
 label(c,x,227,17,500,DIM,"Current CRC");snprintf(s,sizeof s,"0x%04X",oldcrc);label(c,x+266,227,18,600,FG,s);
 label(c,x,279,17,500,DIM,"Interface");label(c,x+266,279,18,600,FG,"WinUSB");
 box(c,x,333,w,1,RULE,0);
 label(c,x,363,17,600,WARN,"This will replace your current firmware.");
 label(c,x,402,15,400,DIM,"Keep USB connected and leave the pen aside.");
 label(c,x,427,15,400,DIM,"Closing now leaves the tablet in DFU mode.");
 }else{
 label(c,x,203,17,600,state==ERR?WARN:FG,state==CHECK?"Opening the bootloader and verifying the chip.":state==LINK?"CRC matched. The tablet has not reconnected.":errorText);
 label(c,x,250,16,400,DIM,state==CHECK?"Keep the pen away from the surface.":"Keep USB connected. Check the tablet driver.");
 if(state==ERR&&usbError[0])label(c,x,297,16,600,WARN,usbError);
 }
 }
 int busy=state==CHECK||state==WRITE;
 box(c,x,515,w,51,busy?RULE:hover==4?RGB(232,255,156):ACC,8);
 const char *action=state==READY?"Check tablet":state==REVIEW?"Install firmware":busy?"Please wait":"Close";
 label(c,x+(state==READY?156:state==REVIEW?148:busy?171:202),529,18,700,busy?DIM:BG,action);
 if(state==READY||state==REVIEW){
 box(c,x+286,540,18,2,BG,0);
 for(int j=0;j<8;j++){box(c,x+295+j,533+j,2,2,BG,0);box(c,x+295+j,547-j,2,2,BG,0);}
 }
 label(c,x,578,13,400,DIM,"WinUSB beta    /    DFU interface MI_00");
}
