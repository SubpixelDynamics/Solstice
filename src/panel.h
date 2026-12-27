// GDI is used only outside the DirectDraw session.
static const COLORREF night=PALETTERGB(8,15,31),ink=PALETTERGB(20,33,55),gold=PALETTERGB(255,197,103),ice=PALETTERGB(108,228,216),paper=PALETTERGB(239,245,254),dim=PALETTERGB(161,183,213);
static void box(HDC dc,int x,int y,int w,int h,COLORREF c){
 RECT r={x,y,x+w,y+h};HBRUSH b=CreateSolidBrush(c);FillRect(dc,&r,b);DeleteObject(b);
}
static void typeAt(HDC dc,int x,int y,const char *s,COLORREF c,int size=15,int bold=0,int right=0){
 HFONT font=CreateFontA(-size,0,0,0,bold?FW_BOLD:FW_NORMAL,0,0,0,ANSI_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,DEFAULT_PITCH,"Arial");
 HGDIOBJ old=SelectObject(dc,font);SetTextColor(dc,c);SetTextAlign(dc,right?TA_RIGHT:TA_LEFT);
 TextOutA(dc,x,y,s,strlen(s));SelectObject(dc,old);DeleteObject(font);
}
static int focusRow,report;
static void selectPath(int key){
    preset(0);city=0;renderer=key==VK_F1?0:key-VK_F1+1;
    profiling=1;batchSize=advanced()?768:192;
    tune=renderer?SUN|TEX|CLEARZ|LOD:0;
    if(advanced())tune|=LATE;
    if(renderer)choice[REFLECT]=1;
}
static const char *profileName(){
 static const char *names[]={"4 MB   /   Zenith","8 MB   /   Eclipse","4 MB   /   RGB565","Custom"};
 if(renderer>=3)return renderer==3?"Accelerated":"Showcase";
 if(renderer)return renderer==1?"Prelit / Single pass":"Prelit / Hybrid";
 return names[choice[PRESET]];
}
static void drawPage(HDC dc){
 char line[180];
 SetBkMode(dc,TRANSPARENT);box(dc,0,0,640,480,night);
 for(int i=0;i<120;i++)SetPixel(dc,(i*347+35)%640,(i*i*29+3)%84,i%3?ink:dim);
 for(int j=0;j<19;j++){
   int r=19-j;int x=(int)sqrt(400.-r*r);
   box(dc,50-x,21+j*2,2*x,1,PALETTERGB(255,212-j*6,93+j));
 }
 box(dc,25,61,50,2,gold);
 typeAt(dc,90,14,"S O L S T I C E",gold,28,1);
 typeAt(dc,92,49,"B E N C H M A R K     E D I T I O N",dim,13,1);
 typeAt(dc,322,21,extended?"R   /   EXTENDED":"R   /   CLASSIC",ice,14,1);
 typeAt(dc,617,20,report?"FLIGHT REPORT":"FLIGHT SETUP",ice,17,1,1);
 typeAt(dc,617,46,flightLabels[city],city?ice:paper,14,1,1);
 box(dc,22,81,596,1,dim);
 if(!report){
   plan();
   for(int k=0;k<ROWS;k++){
     int x=k<8?22:326,y=98+(k%8)*32;
     int hit=k==focusRow;
     box(dc,x,y,292,29,hit?gold:ink);
     typeAt(dc,x+10,y+6,menu[k].label,hit?night:dim,15,hit);
     const char *v=renderer&&k==LIGHTS?"9 baked":renderer&&k==TEXCAP?"Adaptive":k==PRESET?profileName():k==FORMAT?(choice[k]?"VQ":"RGB565"):value(k);
     if(k==PARTICLES){sprintf(line,"%s%%",v);v=line;}
     if(k==BUDGET&&limit){sprintf(line,"%s KiB",v);v=line;}
     typeAt(dc,x+282,y+6,v,hit?night:paper,15,1,1);
   }
   sprintf(line,"%d maps     /     %.1f KiB textures     /     %.2f MiB incl. buffers + books",mapCount,estimate/1024.,required()/1048576.);
   typeAt(dc,24,368,line,limit&&estimate>limit?gold:ice,16,1);
   box(dc,23,398,594,2,ink);box(dc,23,398,required()>8388608?594:(int)(594.*required()/8388608),2,gold);
   typeAt(dc,24,419,renderer?"R    Change range       Prelit settings use the command line":"UP / DOWN    Select      LEFT / RIGHT    Adjust      TAB    Column     S    Scene     R    Range",dim);
   typeAt(dc,24,447,"ENTER    Start",gold,17,1);
   if(interactive)typeAt(dc,158,449,"F1 Original     F2 Hybrid     F3 Accelerated     F4 Showcase",ice,14,1);
   typeAt(dc,615,449,"ESC    Exit",paper,15,1,1);
 }else{
   sprintf(line,"%s     /     %s     /     %s     /     %d frames",profileName(),value(MODE),choice[FORMAT]?"VQ":"RGB565",measured);
   typeAt(dc,24,98,line,paper,17,1);
   if(measured&&elapsedTotal>0&&!fatal&&!failures&&!skipped){
     static const char *labels[]={"AVERAGE FPS","1% LOW FPS","MS / FRAME","ARCADE FPS","CANAL FPS","ORRERY FPS"};
     double metrics[6]={1000.*measured/elapsedTotal,lowFPS(slow,measured),elapsedTotal/measured,0,0,0};
     for(int k=0;k<3;k++)if(sectionMS[k]>0)metrics[k+3]=sectionN[k]*1000./sectionMS[k];
     for(int i=0;i<6;i++){
       int x=23+i%3*200,y=136+i/3*86;
       box(dc,x,y,193,79,ink);if(i>=3){sprintf(line,"%s FPS",segments[city][i-3]);strupr(line);}
       typeAt(dc,x+12,y+9,i>=3?line:labels[i],dim,14,1);
       sprintf(line,"%.2f",metrics[i]);typeAt(dc,x+10,y+29,line,i<3?gold:ice,35,1);
     }
     sprintf(line,"%.0f triangles/s     /     %d peak triangles     /     %.2f ms worst frame",triangles*1000./elapsedTotal,peakTris,peakMS);
     typeAt(dc,24,325,line,paper,16,1);
     sprintf(line,"%d resident maps     /     %.1f KiB local texture surfaces",mapCount,allocated/1024.);
     typeAt(dc,24,357,line,ice,16,1);
   }else{
     typeAt(dc,24,175,"Flight incomplete",gold,29,1);
     typeAt(dc,24,236,"Check memory, display mode and driver support in RUN.LOG.",paper,17);
   }
   typeAt(dc,24,406,runDir,dim);
   typeAt(dc,24,444,"ENTER    Close report",gold,17,1);
 }
}
static LRESULT CALLBACK panelProc(HWND w,UINT m,WPARAM p,LPARAM l){
 if(m==WM_PAINT){
   PAINTSTRUCT ps;HDC dc=BeginPaint(w,&ps),buf=CreateCompatibleDC(dc);
   struct Colors{WORD version,entries;PALETTEENTRY colors[25];} colors;
   colors.version=0x300;colors.entries=25;
   COLORREF base[]={night,ink,gold,ice,paper,dim};
   for(int k=0;k<25;k++){
      COLORREF c=k<6?base[k]:RGB(255,212-(k-6)*6,93+k-6);
      PALETTEENTRY &e=colors.colors[k];e.peRed=GetRValue(c);e.peGreen=GetGValue(c);e.peBlue=GetBValue(c);e.peFlags=0;
   }
   HPALETTE pal=CreatePalette((LOGPALETTE*)&colors),prior=SelectPalette(dc,pal,FALSE);
   RealizePalette(dc);HPALETTE memPal=SelectPalette(buf,pal,FALSE);
   HBITMAP bmp=CreateCompatibleBitmap(dc,640,480);HGDIOBJ old=SelectObject(buf,bmp);
   drawPage(buf);BitBlt(dc,0,0,640,480,buf,0,0,SRCCOPY);
   SelectObject(buf,old);DeleteObject(bmp);SelectPalette(buf,memPal,FALSE);SelectPalette(dc,prior,FALSE);DeleteObject(pal);DeleteDC(buf);EndPaint(w,&ps);return 0;
 }
 if(m==WM_ERASEBKGND)return 1;
 return DefWindowProcA(w,m,p,l);
}
static int panel(int results){
 WNDCLASSA wc;memset(&wc,0,sizeof(wc));wc.lpfnWndProc=panelProc;
 wc.hInstance=GetModuleHandle(NULL);wc.lpszClassName="SolsticePanel";
 if(!results&&!RegisterClassA(&wc))return 0;
 report=results;
 HWND w=CreateWindowA(wc.lpszClassName,"Solstice Benchmark",WS_POPUP|WS_VISIBLE,(GetSystemMetrics(SM_CXSCREEN)-640)/2,(GetSystemMetrics(SM_CYSCREEN)-480)/2,640,480,NULL,NULL,wc.hInstance,NULL);
 if(!w)return 0;
 SetForegroundWindow(w);SetFocus(w);ShowCursor(FALSE);UpdateWindow(w);
 DWORD start=GetTickCount();int ok=0;
 while(IsWindow(w)){
   MSG m;
   if(autoShow&&GetTickCount()-start>(DWORD)(results?4500:3000)){ok=1;break;}
   if(!PeekMessage(&m,NULL,0,0,PM_REMOVE)){Sleep(15);continue;}
   if(m.message==WM_QUIT||m.message==WM_CLOSE)break;
   if(m.message==WM_KEYDOWN){
     int key=(int)m.wParam;
     if(key==VK_ESCAPE)break;
     if(key==VK_RETURN){ok=1;break;}
     if(!results&&interactive&&key>=VK_F1&&key<=VK_F4){
       selectPath(key);InvalidateRect(w,NULL,FALSE);continue;
     }
     if(!results&&interactive&&renderer&&key=='R'){extended=!extended;InvalidateRect(w,NULL,FALSE);}
     if(!results&&!renderer&&!autoShow){
       if(key=='R')extended=!extended;
       if(key=='S')city=(city+1)%5;
       if(key==VK_UP)focusRow=(focusRow+ROWS-1)%ROWS;
       if(key==VK_DOWN)focusRow=(focusRow+1)%ROWS;
       if(key==VK_TAB)focusRow^=8;
       if(key==VK_LEFT||key==VK_RIGHT){
          int count=0;while(menu[focusRow].items[count])++count;
          if(!focusRow)count=3;
          change(focusRow,(choice[focusRow]+count+(key==VK_LEFT?-1:1))%count);
       }
       InvalidateRect(w,NULL,FALSE);
     }
   }
   TranslateMessage(&m);DispatchMessage(&m);
 }
 ShowCursor(TRUE);DestroyWindow(w);return ok;
}

