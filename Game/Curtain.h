#pragma once
#include <algorithm>
#include <string>
#include <vector>
#include <windows.h>
#include <objidl.h>
namespace Gdiplus { using std::min; using std::max; }
#include <gdiplus.h>
#pragma comment(lib,"gdiplus.lib")

namespace alpine {
// The cover or the picture of a circuit while the program loads, which takes too long to answer Windows. Windows keeps a layered window by itself.
struct Curtain {
    HWND h{};
    HDC ink{};
    HBITMAP sheet{};
    SIZE size{};
    ULONG_PTR token{};
    static constexpr const wchar_t *kind=L"SereinCurtain";

    // whole covers the screen, otherwise a card in its middle. The lines stand in the lower right corner. Where the screen is narrower than the
    // picture, side says how much of what is lost goes on the left: nothing when a name stands there, half for a title in the middle.
    void open(const std::wstring &poster,float side,bool whole,const std::wstring &line,const std::wstring &below) {
        if(h) return;
        SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
        Gdiplus::GdiplusStartupInput input;
        if(!token && Gdiplus::GdiplusStartup(&token,&input,nullptr)!=Gdiplus::Ok) {token=0; return;}
        const int W=GetSystemMetrics(SM_CXSCREEN),H=GetSystemMetrics(SM_CYSCREEN);
        size={whole?W:std::min(960,W*2/3),0};
        size.cy=whole?H:size.cx*9/16;
        WNDCLASSW wc{};
        wc.lpfnWndProc=DefWindowProcW;
        wc.hInstance=GetModuleHandleW(nullptr);
        wc.hCursor=LoadCursor(nullptr,IDC_ARROW);
        wc.lpszClassName=kind;
        RegisterClassW(&wc);
        // In front of everything only until the window of the game is there, see belong().
        h=CreateWindowExW(WS_EX_LAYERED|WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE|WS_EX_TRANSPARENT|WS_EX_TOPMOST,kind,L"Lac Serein",WS_POPUP,(W-size.cx)/2,(H-size.cy)/2,size.cx,size.cy,nullptr,nullptr,wc.hInstance,nullptr);
        if(!h) return;
        BITMAPINFO info{};
        info.bmiHeader={sizeof(BITMAPINFOHEADER),size.cx,-size.cy,1,32,BI_RGB};
        void *bits=nullptr;
        HDC screen=GetDC(nullptr);
        ink=CreateCompatibleDC(screen);
        sheet=CreateDIBSection(screen,&info,DIB_RGB_COLORS,&bits,nullptr,0);
        ReleaseDC(nullptr,screen);
        if(!sheet) {close(); return;}
        SelectObject(ink,sheet);
        {
            using namespace Gdiplus;
            Bitmap canvas(size.cx,size.cy,size.cx*4,PixelFormat32bppPARGB,(BYTE*)bits);
            Graphics g(&canvas);
            g.Clear(Color(255,6,10,12));
            g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
            g.SetSmoothingMode(SmoothingModeAntiAlias);
            Image picture(poster.c_str());
            if(picture.GetLastStatus()==Ok && picture.GetWidth()) {
                // All words stand at the foot, so a wider screen loses the top.
                const float k=std::max(size.cx/float(picture.GetWidth()),size.cy/float(picture.GetHeight()));
                g.DrawImage(&picture,RectF(side*(size.cx-k*picture.GetWidth()),size.cy-k*picture.GetHeight(),k*picture.GetWidth(),k*picture.GetHeight()));
            }
            PrivateFontCollection fonts;
            fonts.AddFontFile(L"Serein/Serein.ttf");
            FontFamily family;
            int found=0;
            fonts.GetFamilies(1,&family,&found);
            if(found) {
                const float u=size.cy/1080.f;
                StringFormat right;
                right.SetAlignment(StringAlignmentFar);
                auto write=[&](const std::wstring &text,float y,float high,Color tone) {
                    GraphicsPath path;
                    path.AddString(text.c_str(),-1,&family,FontStyleRegular,high*u,PointF(size.cx-90*u,y*u),&right);
                    SolidBrush fill(tone);
                    g.FillPath(&fill,&path);
                };
                write(line,922,34,Color(255,249,252,252));
                write(below,976,34,Color(255,153,255,224));
            }
        }
        present(255);
        ShowWindow(h,SW_SHOWNOACTIVATE);
    }
    void present(BYTE strength) const {
        POINT from{};
        SIZE area=size;
        BLENDFUNCTION blend{AC_SRC_OVER,0,strength,AC_SRC_ALPHA};
        UpdateLayeredWindow(h,nullptr,nullptr,&area,ink,&from,0,&blend,ULW_ALPHA);
    }
    // Stays above the window of the game, but no longer above other programs. That window gets the keys.
    void belong() const {
        if(!h) return;
        HWND owner=nullptr;
        EnumThreadWindows(GetCurrentThreadId(),[](HWND w,LPARAM out)->BOOL {
            wchar_t name[32]{};
            GetClassNameW(w,name,32);
            if(wcscmp(name,L"RuntimeWindow")) return TRUE;
            *(HWND*)out=w;
            return FALSE;
        },LPARAM(&owner));
        if(!owner) return;
        SetForegroundWindow(owner);
        SetWindowLongPtrW(h,GWLP_HWNDPARENT,LONG_PTR(owner));
        SetWindowPos(h,HWND_NOTOPMOST,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE);
    }
    void close() {
        if(h) DestroyWindow(h);
        if(ink) DeleteDC(ink);
        if(sheet) DeleteObject(sheet);
        if(token) Gdiplus::GdiplusShutdown(token);
        h={}; ink={}; sheet={}; token=0;
    }
    // Waits until another process shows its own, so that the desktop does not flash up in between.
    static void handOver(DWORD process) {
        for(int k=0;k<300;k++) {
            for(HWND w=nullptr;(w=FindWindowExW(nullptr,w,kind,nullptr))!=nullptr;) {
                DWORD id=0;
                GetWindowThreadProcessId(w,&id);
                if(id==process && IsWindowVisible(w)) {Sleep(60); return;}
            }
            Sleep(20);
        }
    }
};
}
