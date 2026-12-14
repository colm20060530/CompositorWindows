#pragma once
#include <windows.h>
#include <commctrl.h>
#include <algorithm>

// Keep the native combo and its list/keyboard behavior; paint its button in
// the same dark palette as the editor, including owner-drawn text controls.
namespace darkcombo {
constexpr UINT_PTR subclassID=0xD4C0;
inline void paintButton(HWND window,HDC dc){
    COMBOBOXINFO info{sizeof(info)};if(!GetComboBoxInfo(window,&info))return;RECT r=info.rcButton;if(r.right<=r.left||r.bottom<=r.top)return;
    bool enabled=IsWindowEnabled(window)!=FALSE;POINT cursor{};GetCursorPos(&cursor);ScreenToClient(window,&cursor);bool hot=enabled&&PtInRect(&r,cursor);
    COLORREF background=!enabled?RGB(42,42,42):hot?RGB(66,66,66):RGB(52,52,52);
    HBRUSH brush=CreateSolidBrush(background);FillRect(dc,&r,brush);DeleteObject(brush);
    HBRUSH border=CreateSolidBrush(enabled?RGB(96,96,96):RGB(65,65,65));FrameRect(dc,&r,border);DeleteObject(border);
    int cx=(r.left+r.right)/2,cy=(r.top+r.bottom)/2;int size=std::clamp(int((r.bottom-r.top)/5),3,6);
    POINT p[]={{cx-size,cy-size/2},{cx+size,cy-size/2},{cx,cy+(size+1)/2}};
    COLORREF ink=enabled?RGB(220,220,220):RGB(110,110,110);HPEN pen=CreatePen(PS_SOLID,1,ink);HBRUSH fill=CreateSolidBrush(ink);auto oldPen=SelectObject(dc,pen);auto oldBrush=SelectObject(dc,fill);Polygon(dc,p,3);SelectObject(dc,oldBrush);SelectObject(dc,oldPen);DeleteObject(fill);DeleteObject(pen);
}
inline LRESULT CALLBACK proc(HWND w,UINT m,WPARAM wp,LPARAM lp,UINT_PTR id,DWORD_PTR){
    if(m==WM_ERASEBKGND)return 1;
    if(m==WM_PRINTCLIENT){HDC dc=HDC(wp);int saved=SaveDC(dc);auto result=DefSubclassProc(w,m,wp,lp);if(saved)RestoreDC(dc,saved);paintButton(w,dc);return result;}
    if(m==WM_PAINT){PAINTSTRUCT ps{};HDC dc=BeginPaint(w,&ps);RECT r{};GetClientRect(w,&r);if(dc&&r.right>0&&r.bottom>0){HDC buffer=CreateCompatibleDC(dc);HBITMAP bitmap=buffer?CreateCompatibleBitmap(dc,r.right,r.bottom):nullptr;HDC target=bitmap?buffer:dc;auto old=bitmap?SelectObject(buffer,bitmap):nullptr;HBRUSH bg=CreateSolidBrush(RGB(30,30,30));FillRect(target,&r,bg);DeleteObject(bg);int saved=SaveDC(target);DefSubclassProc(w,WM_PRINTCLIENT,WPARAM(target),PRF_CLIENT);if(saved)RestoreDC(target,saved);paintButton(w,target);if(bitmap){BitBlt(dc,0,0,r.right,r.bottom,buffer,0,0,SRCCOPY);SelectObject(buffer,old);DeleteObject(bitmap);}if(buffer)DeleteDC(buffer);}EndPaint(w,&ps);return 0;}
    if(m==WM_NCDESTROY)RemoveWindowSubclass(w,proc,id);
    return DefSubclassProc(w,m,wp,lp);
}
inline void attach(HWND window){if(!window)return;wchar_t cls[32]{};GetClassNameW(window,cls,32);if(lstrcmpiW(cls,L"ComboBox")!=0)return;DWORD style=DWORD(GetWindowLongPtr(window,GWL_STYLE));if((style&3)!=CBS_DROPDOWNLIST)return;SetWindowSubclass(window,proc,subclassID,0);}
}
