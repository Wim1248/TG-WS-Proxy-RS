#define UNICODE
#define _UNICODE
#include <windows.h>
#include <shellapi.h>
#include <commctrl.h>
#include <bcrypt.h>
#include <wchar.h>
extern void launch(unsigned short,const wchar_t*);
extern int status(void),initial_port(void);
extern void halt(void);
static BOOL russian;
#define TR(ru,en) (russian ? (ru) : (en))
static BOOL ui;
static wchar_t exePath[1024];
static HWND host,w,port,key,state,toggle,connectBtn,copyBtn;
static HFONT normal,title,bold,credit;
static NOTIFYICONDATA n;
static UINT task;
static int prev=-5,p,scale;
static wchar_t secret[35],url[200],cmd[1100];
static const wchar_t *settings=L"Software\\TgWsTray",*run=L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
static int px(int v){return MulDiv(v,scale,96);}
static HFONT font(int size,int weight){return CreateFont(-px(size),0,0,0,weight,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");}
#define BG RGB(20,24,31)
#define PANEL RGB(34,41,52)
#define INK RGB(235,240,249)
#define MUTED RGB(172,187,209)
#define ACCENT RGB(100,198,255)
static HBRUSH bg,field;
static void darkCaption(void){
 HMODULE mod=LoadLibraryExW(L"dwmapi.dll",NULL,LOAD_LIBRARY_SEARCH_SYSTEM32);
 if(!mod)return;
 typedef HRESULT (WINAPI *Attr)(HWND,DWORD,LPCVOID,DWORD);
 Attr set=(Attr)(void*)GetProcAddress(mod,"DwmSetWindowAttribute");
 if(set){
 BOOL on=TRUE;COLORREF color=BG;
 if(FAILED(set(w,20,&on,sizeof(on))))set(w,19,&on,sizeof(on));
 set(w,35,&color,sizeof(color));
 }
 FreeLibrary(mod);
}
static void box(HDC dc,RECT r,COLORREF fill,COLORREF border,int rad){
 SelectObject(dc,GetStockObject(DC_PEN));SelectObject(dc,GetStockObject(DC_BRUSH));
 SetDCPenColor(dc,border);SetDCBrushColor(dc,fill);
 RoundRect(dc,r.left,r.top,r.right,r.bottom,px(rad),px(rad));
}
static LRESULT paintButton(NMCUSTOMDRAW *d){
 if(d->dwDrawStage!=CDDS_PREPAINT)return CDRF_DODEFAULT;
 HWND btn=d->hdr.hwndFrom; int id=GetDlgCtrlID(btn);
 HDC dc=d->hdc; int saved=SaveDC(dc);RECT r=d->rc;
 BOOL hot=d->uItemState&CDIS_HOT,down=d->uItemState&CDIS_SELECTED;
 BOOL disabled=!IsWindowEnabled(btn),check=id==4||id==8;
 wchar_t caption[128];GetWindowText(btn,caption,128);
 FillRect(dc,&r,bg);SetBkMode(dc,TRANSPARENT);SelectObject(dc,normal);
 COLORREF fg=disabled?RGB(135,148,166):INK;
 if(check){
 int side=px(16),y=(r.bottom-side)/2;
 RECT sq={0,y,side,y+side};
 BOOL on=SendMessage(btn,BM_GETCHECK,0,0)==BST_CHECKED;
 box(dc,sq,on?ACCENT:PANEL,on||hot?ACCENT:MUTED,5);
 if(on){
 HPEN tick=CreatePen(PS_SOLID,px(2),BG);HGDIOBJ old=SelectObject(dc,tick);
 MoveToEx(dc,px(3),y+px(8),NULL);LineTo(dc,px(7),y+px(12));LineTo(dc,px(13),y+px(5));SelectObject(dc,old);DeleteObject(tick);
 }
 r.left+=px(24);
 }else{
 COLORREF fill=down?RGB(49,72,94):hot?RGB(51,63,80):PANEL;
 if(id==2&&!disabled){fill=down?RGB(73,161,219):hot?RGB(134,213,255):ACCENT;fg=RGB(10,30,45);SelectObject(dc,bold);}
 box(dc,r,fill,id==2&&!disabled?fill:RGB(60,73,92),12);
 }
 SetTextColor(dc,fg);
 DrawText(dc,caption,-1,&r,DT_SINGLELINE|DT_VCENTER|DT_NOPREFIX|(check?DT_LEFT:DT_CENTER));
 if((d->uItemState&CDIS_FOCUS)&&!(SendMessage(btn,WM_QUERYUISTATE,0,0)&UISF_HIDEFOCUS)){InflateRect(&r,-3,-3);DrawFocusRect(dc,&r);}
 RestoreDC(dc,saved);return CDRF_SKIPDEFAULT;
}
static HWND popup;
static int hotRow;
static const int commands[]={7,1,2,6};
static int rowY(int i){return px(8+28*i+(i==3?15:0));}
static BOOL available(int i){return i>=0&&i<4&&(i!=2||status()==2);}
static int hit(HWND h,LPARAM pos){
 RECT r;GetClientRect(h,&r);
 int x=(short)LOWORD(pos),y=(short)HIWORD(pos);
 if(x>=0&&x<r.right)for(int i=0;i<4;i++)
  if(y>=rowY(i)&&y<rowY(i)+px(28)&&available(i))return i;
 return -1;
}
static void hover(HWND h,int i){
 if(hotRow!=i){hotRow=i;InvalidateRect(h,NULL,FALSE);}
}
static void paintPopup(HWND h,HDC dc){
 RECT r;GetClientRect(h,&r);
 int saved=SaveDC(dc);
 HFONT face=font(13,400);
 SelectObject(dc,face);SetBkMode(dc,TRANSPARENT);
 HBRUSH brush=GetStockObject(DC_BRUSH);
 SetDCBrushColor(dc,RGB(32,32,32));FillRect(dc,&r,brush);
 LPCWSTR labels[]={TR(L"Открыть TG WS Proxy RS",L"Open TG WS Proxy RS"),status()>0?TR(L"Остановить",L"Stop"):TR(L"Запустить",L"Start"),TR(L"Подключить Telegram",L"Connect Telegram"),TR(L"Выход",L"Exit")};
 for(int i=0;i<4;i++){
  RECT line={0,rowY(i),r.right,rowY(i)+px(28)};
  if(i==hotRow&&available(i)){
   SetDCBrushColor(dc,RGB(54,54,54));FillRect(dc,&line,brush);
  }
  line.left=px(20);
  SetTextColor(dc,available(i)?RGB(250,250,250):RGB(138,138,138));
  DrawText(dc,labels[i],-1,&line,DT_SINGLELINE|DT_VCENTER|DT_NOPREFIX);
 }
 RECT sep={0,px(99),r.right,px(99)+1};
 SetDCBrushColor(dc,RGB(92,92,92));FillRect(dc,&sep,brush);
 RestoreDC(dc,saved);DeleteObject(face);
}
static void choose(HWND h,int i){
 if(!available(i))return;
 int cmd=commands[i];DestroyWindow(h);PostMessage(host,WM_COMMAND,cmd,0);
}
static LRESULT CALLBACK popupProc(HWND h,UINT m,WPARAM a,LPARAM b){
 switch(m){
 case WM_ERASEBKGND:return 1;
 case WM_PAINT:{PAINTSTRUCT ps;HDC dc=BeginPaint(h,&ps);paintPopup(h,dc);EndPaint(h,&ps);return 0;}
 case WM_PRINTCLIENT:paintPopup(h,(HDC)a);return 0;
 case WM_MOUSEMOVE:{
  TRACKMOUSEEVENT t={sizeof(t),TME_LEAVE,h,0};TrackMouseEvent(&t);
  hover(h,hit(h,b));return 0;}
 case WM_MOUSELEAVE:hover(h,-1);return 0;
 case WM_LBUTTONUP:case WM_RBUTTONUP:choose(h,hit(h,b));return 0;
 case WM_KEYDOWN:
  if(a==VK_ESCAPE){DestroyWindow(h);return 0;}
  if(a==VK_RETURN||a==VK_SPACE){choose(h,hotRow);return 0;}
  if(a==VK_DOWN||a==VK_UP||a==VK_HOME||a==VK_END){
   int i=hotRow,step=a==VK_UP?-1:1;
   if(a==VK_HOME)i=0;else if(a==VK_END)i=3;
   else do{i=i<0?(step>0?0:3):(i+step+4)%4;}while(!available(i));
   hover(h,i);return 0;
  }break;
 case WM_ACTIVATE:if(LOWORD(a)==WA_INACTIVE)PostMessage(h,WM_CLOSE,0,0);break;
 case WM_CANCELMODE:PostMessage(h,WM_CLOSE,0,0);return 0;
 case WM_DESTROY:popup=NULL;return 0;
 }
 return DefWindowProc(h,m,a,b);
}
static void openMenu(void){
 if(popup){DestroyWindow(popup);return;}
 HINSTANCE app=GetModuleHandle(NULL);
 static ATOM cls;
 if(!cls){
  WNDCLASS wc={0};wc.hInstance=app;wc.lpfnWndProc=popupProc;
  wc.lpszClassName=L"TgWsQuickMenu";wc.hCursor=LoadCursor(NULL,IDC_ARROW);
  wc.style=CS_DROPSHADOW;cls=RegisterClass(&wc);if(!cls)return;
 }
 POINT pt;GetCursorPos(&pt);
 MONITORINFO mi={.cbSize=sizeof(mi)};
 GetMonitorInfo(MonitorFromPoint(pt,MONITOR_DEFAULTTONEAREST),&mi);
 RECT area=mi.rcWork;
 int width=px(222),height=px(143),gap=px(5);
 int x=max(area.left+gap,min(pt.x,area.right-width-gap));
 int y=pt.y-height-gap;
 if(y<area.top)y=pt.y+gap;
 y=max(area.top+gap,min(y,area.bottom-height-gap));
 hotRow=-1;
 popup=CreateWindowEx(WS_EX_TOOLWINDOW|WS_EX_TOPMOST,MAKEINTATOM(cls),L"TG WS Proxy RS",WS_POPUP,x,y,width,height,host,NULL,app,NULL);
 if(!popup)return;
 HRGN round=CreateRoundRectRgn(0,0,width+1,height+1,px(17),px(17));
 if(!SetWindowRgn(popup,round,FALSE))DeleteObject(round);
 ShowWindow(popup,SW_SHOW);SetForegroundWindow(popup);SetFocus(popup);
}
static void paintDetails(HDC dc){
 if(!title)return;
 int saved=SaveDC(dc);
 SetBkMode(dc,TRANSPARENT);SetTextAlign(dc,TA_LEFT|TA_BASELINE);
 SelectObject(dc,title);SetTextColor(dc,INK);
 LPCWSTR name=L"TG WS Proxy RS",by=L"by @wim1248";
 SIZE size;GetTextExtentPoint32(dc,name,lstrlen(name),&size);
 TextOut(dc,px(24),px(43),name,lstrlen(name));
 SelectObject(dc,credit);SetTextColor(dc,RGB(154,164,179));
 TextOut(dc,px(24)+size.cx+px(11),px(43),by,lstrlen(by));
 RECT fields[]={{px(24),px(123),px(292),px(157)},{px(308),px(123),px(440),px(157)},{px(24),px(194),px(440),px(228)}};
 for(int i=0;i<3;i++)box(dc,fields[i],PANEL,RGB(60,73,92),12);
 RestoreDC(dc,saved);
}
static HWND control(LPCWSTR cls,LPCWSTR txt,int id,int x,int y,int width,int h,DWORD style,HFONT f){
 int left=px(x),top=px(y),cx=px(width),cy=px(h);
 if(id>=10&&id<=12){
  HDC dc=GetDC(w);HGDIOBJ old=SelectObject(dc,f);TEXTMETRIC tm;
  GetTextMetrics(dc,&tm);SelectObject(dc,old);ReleaseDC(w,dc);
  top+=(cy-tm.tmHeight)/2;cy=tm.tmHeight;
  left+=px(11);cx-=px(22);
 }
 HWND c=CreateWindowEx(0,cls,txt,WS_CHILD|WS_VISIBLE|style,left,top,cx,cy,w,(HMENU)(INT_PTR)id,GetModuleHandle(NULL),NULL);
 SendMessage(c,WM_SETFONT,(WPARAM)f,TRUE);
 if(id==10||id==11)SendMessage(c,EM_SETMARGINS,EC_LEFTMARGIN|EC_RIGHTMARGIN,0);
 return c;
}
static HWND button(LPCWSTR txt,int id,int x,int y,int width){return control(L"BUTTON",txt,id,x,y,width,36,WS_TABSTOP,normal);}
static BOOL enabled;
static void update(void);
typedef struct {int number;wchar_t text[35];} Settings;
static BOOL spawn(LPCWSTR arg){
 wchar_t line[1100];swprintf(line,1100,L"\"%ls\" %ls",exePath,arg);
 STARTUPINFO si={.cb=sizeof(si)};PROCESS_INFORMATION pi={0};
 if(!CreateProcess(exePath,line,NULL,NULL,FALSE,0,NULL,NULL,&si,&pi))return FALSE;
 CloseHandle(pi.hThread);CloseHandle(pi.hProcess);return TRUE;
}
static HWND panel(void){return FindWindow(L"TgWsSettings",NULL);}
static void openPanel(void){
 HWND other=panel();
 if(other){ShowWindow(other,SW_RESTORE);SetForegroundWindow(other);return;}
 if(!spawn(L"--settings"))MessageBox(NULL,TR(L"Не удалось открыть настройки.",L"Could not open settings."),L"TG WS Proxy RS",MB_ICONERROR);
}
static int current(void){return ui?(int)SendMessage(host,WM_APP+3,0,0):status();}
static void makeLink(void){
 swprintf(url,200,L"tg://proxy?server=127.0.0.1&port=%d&secret=%ls",p,secret);
}
static void loadValues(void){
 DWORD len=sizeof(p);RegGetValue(HKEY_CURRENT_USER,settings,L"Port",RRF_RT_REG_DWORD,NULL,&p,&len);
 len=sizeof(secret);RegGetValue(HKEY_CURRENT_USER,settings,L"Key",RRF_RT_REG_SZ,NULL,secret,&len);
 makeLink();
}
static void closeSettings(void){
 if(!w)return;

 KillTimer(w,2);
 DestroyWindow(w);
 w=port=key=state=toggle=connectBtn=copyBtn=NULL;
 if(field)DeleteObject(field);
 field=NULL;
 if(normal)DeleteObject(normal);
 if(title)DeleteObject(title);
 if(bold)DeleteObject(bold);
 if(credit)DeleteObject(credit);
 normal=title=bold=credit=NULL;PostQuitMessage(0);
}
static void show(void){
 if(!ui){openPanel();return;}
 if(!w){
 DWORD style=WS_CLIPCHILDREN|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX;
 RECT r={0,0,px(464),px(396)};AdjustWindowRect(&r,style,FALSE);
 w=CreateWindow(L"TgWsSettings",L"TG WS Proxy RS",style,CW_USEDEFAULT,CW_USEDEFAULT,r.right-r.left,r.bottom-r.top,NULL,NULL,GetModuleHandle(NULL),NULL);
 if(!w)return;


 darkCaption();field=CreateSolidBrush(PANEL);
 if(!normal)normal=font(15,400);
 title=font(25,650);bold=font(15,600);
 credit=font(13,400);
 state=control(L"STATIC",L"",0,24,56,420,26,0,bold);
 control(L"STATIC",TR(L"Локальный адрес",L"Local address"),0,24,100,200,22,0,bold);
 control(L"STATIC",TR(L"Порт",L"Port"),0,308,100,122,22,0,bold);
 control(L"STATIC",L"127.0.0.1",12,24,123,268,34,SS_LEFTNOWORDWRAP,normal);
 port=control(L"EDIT",L"",10,308,123,132,34,WS_TABSTOP|ES_NUMBER,normal);SetDlgItemInt(w,10,p,FALSE);
 control(L"STATIC",TR(L"Ключ MTProto",L"MTProto secret"),0,24,168,190,22,0,bold);
 control(L"BUTTON",TR(L"Показать",L"Show"),8,337,165,104,24,BS_AUTOCHECKBOX|WS_TABSTOP,normal);
 key=control(L"EDIT",secret,11,24,194,416,34,WS_TABSTOP|ES_PASSWORD|ES_AUTOHSCROLL,normal);
 control(L"BUTTON",TR(L"Запускать в трее при входе в Windows",L"Start in the system tray when I sign in"),4,24,237,416,28,BS_AUTOCHECKBOX|WS_TABSTOP,normal);CheckDlgButton(w,4,enabled);
 connectBtn=button(TR(L"Подключить Telegram",L"Connect Telegram"),2,24,282,204);copyBtn=button(TR(L"Копировать ссылку",L"Copy link"),3,236,282,204);
 toggle=button(TR(L"Остановить",L"Stop"),1,24,338,132);button(TR(L"В трей",L"Hide to tray"),5,164,338,132);button(TR(L"Выход",L"Exit"),6,304,338,136);

 prev=-5;update();
 }
 ShowWindow(w,SW_SHOWNORMAL);SetForegroundWindow(w);
}
void notify_status(void){PostMessage(host,WM_APP+2,0,0);}
static void update(void){
 int s=current();if(s==prev)return;prev=s;if(popup)InvalidateRect(popup,NULL,FALSE);
 if(!ui&&s==2&&!wcsstr(GetCommandLine(),L"--test")){
 RegSetKeyValue(HKEY_CURRENT_USER,settings,L"Port",REG_DWORD,&p,sizeof(p));
 RegSetKeyValue(HKEY_CURRENT_USER,settings,L"Key",REG_SZ,secret,sizeof(secret));}
 wchar_t msg[100];
 swprintf(msg,100,s==2?TR(L"Работает    •    127.0.0.1  /  %d",L"Running    •    127.0.0.1  /  %d"):s==1?TR(L"Запуск…",L"Starting…"):s<0?TR(L"Ошибка запуска. Проверьте, свободен ли порт.",L"Could not start. Check if the port is available."):TR(L"Прокси остановлен",L"Proxy stopped"),p);
 if(!ui){HWND other=panel();if(other)PostMessage(other,WM_APP+2,0,0);}
 if(ui&&state&&s==2){
  loadValues();SetDlgItemInt(w,10,p,FALSE);SetWindowText(key,secret);
 }
 if(state){SetWindowText(state,msg);SetWindowText(toggle,s>0?TR(L"Остановить",L"Stop"):TR(L"Запустить",L"Start"));
 SendMessage(port,EM_SETREADONLY,s>0,0);SendMessage(key,EM_SETREADONLY,s>0,0);EnableWindow(connectBtn,s==2);EnableWindow(copyBtn,s==2);
 InvalidateRect(state,NULL,TRUE);}
 if(ui)return;
 swprintf(n.szTip,128,L"TG WS Proxy RS — %ls",msg);Shell_NotifyIcon(NIM_MODIFY,&n);
 if(s<0&&!panel())show();
}
static void start(void){

 BOOL ok=TRUE;int v=p;wchar_t k[36]; if(key){v=GetDlgItemInt(w,10,&ok,FALSE);
 GetWindowText(key,k,36);}else wcscpy(k,secret);
 if(!ok||v<1||v>65535||wcslen(k)!=34||wcsncmp(k,L"dd",2)||wcsspn(k+2,L"0123456789abcdefABCDEF")!=32){
 show();MessageBox(w,TR(L"Введите порт от 1 до 65535 и ключ из dd и 32 шестнадцатеричных символов.",L"Enter a port from 1 to 65535 and a secret starting with dd followed by 32 hexadecimal characters."),TR(L"Проверьте настройки",L"Check your settings"),MB_ICONWARNING);return;}
 if(ui){
  Settings data={.number=v};wcscpy(data.text,k);
  COPYDATASTRUCT cd={1,sizeof(data),&data};
  SendMessage(host,WM_COPYDATA,(WPARAM)w,(LPARAM)&cd);SecureZeroMemory(&data,sizeof(data));return;
 }
 p=v;wcscpy(secret,k);
 swprintf(url,200,L"tg://proxy?server=127.0.0.1&port=%d&secret=%ls",p,secret);
 launch(p,secret+2);update();
}
static void action(int id){
 switch(id){
 case 1:if(ui){if(current()>0)PostMessage(host,WM_APP+4,0,0);else start();break;}if(status()>0){halt();update();}else start();break;
 case 2:if(current()==2 && (INT_PTR)ShellExecute(w,L"open",url,NULL,NULL,SW_SHOW)<=32)MessageBox(w,TR(L"Не удалось открыть Telegram. Скопируйте ссылку.",L"Could not open Telegram. Try copying the proxy link."),L"Telegram",MB_ICONWARNING);break;
 case 3:if(current()==2&&OpenClipboard(w)){
 SIZE_T len=(wcslen(url)+1)*2;HGLOBAL mem=GlobalAlloc(GMEM_MOVEABLE,len);
 if(mem){void *ptr=GlobalLock(mem);if(ptr){memcpy(ptr,url,len);GlobalUnlock(mem);EmptyClipboard();if(SetClipboardData(CF_UNICODETEXT,mem)){SetWindowText(copyBtn,TR(L"Скопировано",L"Copied"));SetTimer(w,2,1700,NULL);}else GlobalFree(mem);}else GlobalFree(mem);}
 CloseClipboard();}break;
 case 4:{BOOL on=IsDlgButtonChecked(w,4)==BST_CHECKED;
 LONG err=on?RegSetKeyValue(HKEY_CURRENT_USER,run,L"TgWsTray",REG_SZ,cmd,(wcslen(cmd)+1)*2):RegDeleteKeyValue(HKEY_CURRENT_USER,run,L"TgWsTray");
 if(!err)enabled=on;
 if(err){CheckDlgButton(w,4,!on);MessageBox(w,TR(L"Не удалось изменить автозагрузку.",L"Could not change the startup setting."),TR(L"Ошибка",L"Error"),MB_ICONERROR);}break;}
 case 5:closeSettings();break;
 case 6:if(ui){PostMessage(host,WM_COMMAND,6,0);closeSettings();}else{HWND other=panel();if(other)PostMessage(other,WM_CLOSE,0,0);DestroyWindow(host);}break;
 case 7:show();break;
 case 8:SendMessage(key,EM_SETPASSWORDCHAR,IsDlgButtonChecked(w,8)?0:0x25cf,0);InvalidateRect(key,NULL,TRUE);break;
 }
}
static LRESULT CALLBACK proc(HWND h,UINT m,WPARAM a,LPARAM b){
 if(h==host&&task&&m==task){Shell_NotifyIcon(NIM_ADD,&n);return 0;}
 switch(m){
 case WM_PAINT:{PAINTSTRUCT ps;HDC dc=BeginPaint(h,&ps);paintDetails(dc);EndPaint(h,&ps);return 0;}
 case WM_PRINTCLIENT:FillRect((HDC)a,&(RECT){0,0,px(464),px(396)},bg);paintDetails((HDC)a);return 0;
 case WM_APP+3:return status();
 case WM_APP+4:if(h==host&&status()>0){halt();update();}return 0;
 case WM_COPYDATA:{
  if(h!=host||!a||(HWND)a!=panel()||status()>0||!b)return FALSE;
  COPYDATASTRUCT *cd=(COPYDATASTRUCT*)b;
  if(cd->dwData!=1||cd->cbData!=sizeof(Settings)||!cd->lpData)return FALSE;
  Settings *v=(Settings*)cd->lpData;
  if(v->number<1||v->number>65535||v->text[34]!=0||wcsncmp(v->text,L"dd",2)||wcsspn(v->text+2,L"0123456789abcdefABCDEF")!=32)return FALSE;
  p=v->number;wcscpy(secret,v->text);start();return TRUE;}
 case WM_COMMAND:if(HIWORD(a)==BN_CLICKED)action(LOWORD(a));return 0;
 case WM_APP+2:update();return 0; case WM_TIMER:if(a==2){KillTimer(h,2);SetWindowText(copyBtn,TR(L"Копировать ссылку",L"Copy link"));}else update();return 0;
 case WM_NOTIFY:{NMHDR *hdr=(NMHDR*)b;if(hdr->code==NM_CUSTOMDRAW && hdr->idFrom>=1&&hdr->idFrom<=8)return paintButton((NMCUSTOMDRAW*)b);break;}
 case WM_CTLCOLORBTN:case WM_CTLCOLOREDIT:case WM_CTLCOLORSTATIC:{
 HWND child=(HWND)b;HDC dc=(HDC)a;BOOL edit=child==port||child==key||GetDlgCtrlID(child)==12;
 COLORREF fg=child==state?(prev==2?RGB(92,224,175):prev<0?RGB(255,136,135):MUTED):INK;
 SetTextColor(dc,fg);SetBkColor(dc,edit?PANEL:BG);return (LRESULT)(edit?field:bg);}
 case WM_CLOSE:closeSettings();return 0;
 case WM_SYSCOMMAND:if((a&0xfff0)==SC_MINIMIZE){closeSettings();return 0;}break;
 case WM_SIZE:if(a==SIZE_MINIMIZED&&h==w)PostMessage(h,WM_CLOSE,0,0);break;
 case WM_DESTROY:if(h==host){Shell_NotifyIcon(NIM_DELETE,&n);PostQuitMessage(0);}return 0;
 case WM_APP+1:
 if(b==WM_LBUTTONUP)show();
 if(b==WM_RBUTTONUP)openMenu();
 return 0;
 }
 return DefWindowProc(h,m,a,b);
}
void gui(void){
 russian=PRIMARYLANGID(GetUserDefaultUILanguage())==LANG_RUSSIAN;
 SetProcessDPIAware();
 HINSTANCE app=GetModuleHandle(NULL);
 GetModuleFileName(NULL,exePath,1024);
 int argc=0;LPWSTR *argv=CommandLineToArgvW(GetCommandLine(),&argc);
 ui=argc==2&&!wcscmp(argv[1],L"--settings");
 BOOL trayMode=argc>=2&&!wcscmp(argv[1],L"--tray");
 BOOL openNow=argc==3&&!wcscmp(argv[2],L"--open");
 LocalFree(argv);
 if(!ui&&!trayMode){
  HWND existing=FindWindow(L"TgWsTrayMain",NULL);
  if(existing)PostMessage(existing,WM_COMMAND,7,0);
  else if(!spawn(L"--tray --open"))MessageBox(NULL,TR(L"Не удалось запустить прокси.",L"Could not start the proxy."),L"TG WS Proxy RS",MB_ICONERROR);
  return;
 }
 HANDLE lock=CreateMutex(NULL,FALSE,ui?L"Local\\TgWsTrayUI":L"Local\\TgWsTrayInstance");
 if(GetLastError()==ERROR_ALREADY_EXISTS){if(ui){HWND handle=panel();if(handle)SetForegroundWindow(handle);return;}HWND old=FindWindow(L"TgWsTrayMain",NULL);if(old)PostMessage(old,WM_COMMAND,7,0);return;}
 HDC dc=GetDC(NULL);scale=GetDeviceCaps(dc,LOGPIXELSY);ReleaseDC(NULL,dc);
 WNDCLASS wc={0};wc.hInstance=app;wc.lpfnWndProc=proc;wc.lpszClassName=L"TgWsTrayMain";
 wc.hCursor=LoadCursor(NULL,IDC_ARROW);wc.hIcon=LoadIcon(app,MAKEINTRESOURCE(1));bg=CreateSolidBrush(BG);wc.hbrBackground=bg;RegisterClass(&wc);
 wc.lpszClassName=L"TgWsSettings";
 if(!RegisterClass(&wc))return;
 host=ui?FindWindow(L"TgWsTrayMain",NULL):CreateWindowEx(WS_EX_TOOLWINDOW,L"TgWsTrayMain",L"TG WS Proxy RS",WS_POPUP,0,0,0,0,NULL,NULL,app,NULL);
 if(!host)return;
 wchar_t exe[520],saved[1100]={0};GetModuleFileName(NULL,exe,520);swprintf(cmd,1100,L"\"%ls\" --tray",exe);
 DWORD len=sizeof(saved);
 enabled=RegGetValue(HKEY_CURRENT_USER,run,L"TgWsTray",RRF_RT_REG_SZ,NULL,saved,&len)==0&&!_wcsicmp(saved,cmd);
 if(ui){loadValues();show();}else{
 len=sizeof(p);if(RegGetValue(HKEY_CURRENT_USER,settings,L"Port",RRF_RT_REG_DWORD,NULL,&p,&len))p=initial_port();
 len=sizeof(secret);if(RegGetValue(HKEY_CURRENT_USER,settings,L"Key",RRF_RT_REG_SZ,NULL,secret,&len)){
 unsigned char bytes[16];if(BCryptGenRandom(NULL,bytes,16,BCRYPT_USE_SYSTEM_PREFERRED_RNG))return;
 wcscpy(secret,L"dd");for(int i=0;i<16;i++)swprintf(secret+2+i*2,3,L"%02x",bytes[i]);}
 task=RegisterWindowMessage(L"TaskbarCreated");n.cbSize=sizeof(n);n.hWnd=host;n.uID=1;n.uFlags=NIF_ICON|NIF_TIP|NIF_MESSAGE;n.hIcon=wc.hIcon;n.uCallbackMessage=WM_APP+1;
 BOOL tray=Shell_NotifyIcon(NIM_ADD,&n);
 start();
 if(!tray||openNow){
  if(status()==1){for(int i=0;i<60&&status()==1;i++)Sleep(10);}
  update();if(status()>=0)show();
 }
 }
 MSG msg;while(GetMessage(&msg,NULL,0,0)>0)if(msg.hwnd==popup||msg.hwnd==host||!state||!IsDialogMessage(w,&msg)){TranslateMessage(&msg);DispatchMessage(&msg);}
 UnregisterClass(L"TgWsTrayMain",app);UnregisterClass(wc.lpszClassName,app);
 DeleteObject(bg);if(field)DeleteObject(field);if(normal)DeleteObject(normal);if(credit)DeleteObject(credit);if(title)DeleteObject(title);if(bold)DeleteObject(bold);
 CloseHandle(lock);
}















