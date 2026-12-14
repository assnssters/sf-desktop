#include <windows.h>
#include "draw.h"
#include "screen.h"

enum { CAP=4096 };
static Canvas page={NULL,434,346};
static int visible_rows(void) { return max(1,(page.h-119)/28); }
static Rect save_button(void) { return (Rect){page.w-94,14,72,33}; }
static char note[CAP+1];
static int length,cursor,first,rows,starts[CAP+2];
static const WCHAR *file,*temp;
static const char *status;
static BOOL ram,readonly,changed;

static void log_message(const char *text) {
    DWORD n; WriteFile(GetStdHandle(STD_OUTPUT_HANDLE),text,lstrlenA(text),&n,NULL);
}
static void load(void) {
    static WCHAR custom[192],temp_path[192];
    ram=GetFileAttributesW(L"Z:\\.sfroot")==INVALID_FILE_ATTRIBUTES;
    file=ram?L"Z:\\tmp\\Notes.txt":L"C:\\Users\\root\\Documents\\Notes.txt";
    temp=ram?L"Z:\\tmp\\.sf-notes.tmp":L"C:\\Users\\root\\Documents\\.sf-notes.tmp";
    DWORD len=GetEnvironmentVariableW(L"SF_NOTEPAD_FILE",custom,192);
    if (len) {
        if (len>=184) { readonly=TRUE; status="Path too long"; return; }
        for (DWORD i=0;i<len;i++) temp_path[i]=custom[i];
        for (DWORD i=0;i<8;i++) temp_path[len+i]=L".sf-tmp"[i];
        file=custom; temp=temp_path;
    }
    HANDLE in=CreateFileW(file,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,0,NULL);
    if (in==INVALID_HANDLE_VALUE) {
        if (GetLastError()!=ERROR_FILE_NOT_FOUND) { readonly=TRUE; status="Cannot open note"; }
        return;
    }
    DWORD size=GetFileSize(in,NULL),n;
    if (size>CAP || !ReadFile(in,note,size,&n,NULL) || n!=size) readonly=TRUE;
    CloseHandle(in);
    for (DWORD i=0;i<size && !readonly;i++) {
        if (note[i]=='\r' && i+1<size && note[i+1]=='\n') continue;
        if (note[i]!='\n' && (note[i]<32 || note[i]>126)) { readonly=TRUE; break; }
        note[length++]=note[i];
    }
    if (readonly) { status="Unsupported note format or size"; length=0; }
    else { cursor=length; status="Saved"; log_message("[notes] loaded\n"); }
}
static void save(void) {
    if (readonly) return;
    HANDLE out=CreateFileW(temp,GENERIC_WRITE,0,NULL,CREATE_NEW,0,NULL);
    status="Could not save";
    if (out==INVALID_HANDLE_VALUE) return;
    DWORD n;
    BOOL ok=WriteFile(out,note,length,&n,NULL) && n==(DWORD)length && (ram || FlushFileBuffers(out));
    if (!CloseHandle(out) || !ok || !MoveFileExW(temp,file,MOVEFILE_REPLACE_EXISTING)) { DeleteFileW(temp); return; }
    changed=FALSE; status="Saved";
    log_message("[notes] saved\n");
}
static int advance(int pos) { return glyphs[BODY][note[pos]-32].advance; }
static int layout(void) {
    int caret=0,x=0;
    rows=1;
    for (int i=0;i<length;i++) {
        if (note[i]=='\n') { starts[rows++]=i+1; x=0; }
        else {
            if (x+advance(i)>(page.w-54)*64) { starts[rows++]=i; x=0; }
            x+=advance(i);
        }
        if (starts[rows-1]<=cursor) caret=rows-1;
    }
    starts[rows]=length;
    first=clamp(first,caret-visible_rows()+1,min(caret,max(0,rows-visible_rows())));
    return caret;
}
static int position(int row,int x) {
    if (row<0) return 0;
    if (row>=rows) return length;
    int i=starts[row];
    while (i<starts[row+1] && note[i]!='\n' && x>=advance(i)/2) x-=advance(i++);
    return i;
}
static int offset(int row) {
    int x=0;
    for (int i=starts[row];i<cursor;i++) x+=advance(i);
    return x;
}
static void paint(HWND h) {
    PAINTSTRUCT paint;
    HDC dc=BeginPaint(h,&paint);
    int W=page.w,H=page.h;
    Rect save=save_button();
    int caret=layout();
    box(page,0,0,W,H,0xfffcf5);
    box(page,0,0,W,61,0xfff5d9);
    char path[512];
    if (!WideCharToMultiByte(CP_UTF8,0,file,-1,path,sizeof(path),NULL,NULL)) path[0]=0;
    char *name=path;
    for (char *s=path;*s;s++) if (*s=='\\' || *s=='/') name=s+1;
    label(page,24,17,name,HEADING,0x543a1c,W-105);
    rounded(page,save.x,save.y,save.w,save.h,10,0xffc44f,256);
    centered(page,W-58,22,"Save",BOLD,0x4b3207);
    for (int row=first;row<first+visible_rows();row++) {
        int y=76+28*(row-first);
        box(page,24,y+22,W-48,1,0xf0e9da);
        if (row>=rows) continue;
        int x=0;
        for (int i=starts[row];i<starts[row+1] && note[i]!='\n';i++) {
            glyph(page,26+(x+32)/64,y,&glyphs[BODY][note[i]-32],INK);
            x+=advance(i);
        }
        if (row==caret && !readonly) box(page,24+(offset(row)+32)/64,y,2,19,0xd68a12);
    }
    if (!length && !readonly) label(page,30,76,"Write a note...",BODY,0x968874,W);
    label(page,24,H-32,ram?"Temporary   /   /tmp":"Documents",SMALL,SECONDARY,W);
    right(page,W-24,H-32,status?status:changed?"Unsaved changes":"New note",SMALL,SECONDARY);
    BITMAPINFO info={.bmiHeader={.biSize=sizeof(BITMAPINFOHEADER),.biWidth=W,.biHeight=-H,
                     .biPlanes=1,.biBitCount=32,.biCompression=BI_RGB}};
    if (SetDIBitsToDevice(dc,0,0,W,H,0,0,0,H,page.px,&info,DIB_RGB_COLORS)!=H) {
        log_message("[notes] SetDIBitsToDevice failed\n"); ExitProcess(3);
    }
    EndPaint(h,&paint);
}
static LRESULT CALLBACK proc(HWND h,UINT msg,WPARAM key,LPARAM arg) {
    if (msg==WM_SIZE && key!=SIZE_MINIMIZED) {
        RECT r;
        if (GetClientRect(h,&r) && r.right>=160 && r.bottom>=120 && r.right<=SF_MAX_WIDTH && r.bottom<=SF_MAX_HEIGHT) {
            void *next=HeapReAlloc(GetProcessHeap(),0,page.px,r.right*r.bottom*4);
            if (!next) return 0;
            page.px=next;
            page.w=r.right; page.h=r.bottom;
            InvalidateRect(h,NULL,FALSE);
        }
        return 0;
    }
    if (msg==WM_PAINT) { paint(h); return 0; }
    if (msg==WM_LBUTTONDOWN) {
        int x=LOWORD(arg),y=HIWORD(arg);
        if (contains(save_button(),x,y)) save();
        else if (y>=72 && y<72+visible_rows()*28) cursor=position(first+(y-72)/28,(x-26)*64);
        InvalidateRect(h,NULL,FALSE); return 0;
    }
    if (!readonly && (msg==WM_CHAR || msg==WM_KEYDOWN)) {
        int row=layout();
        if (msg==WM_KEYDOWN && key==19) save(); /* Ctrl+S */
        else if (msg==WM_KEYDOWN && key==VK_LEFT && (arg&(1<<24))) cursor=max(0,cursor-1);
        else if (msg==WM_KEYDOWN && key==VK_RIGHT && (arg&(1<<24))) cursor=min(length,cursor+1);
        else if (msg==WM_KEYDOWN && (key==VK_UP || key==VK_DOWN) && (arg&(1<<24)))
            cursor=position(row+(key==VK_UP?-1:1),offset(row));
        else if (msg==WM_KEYDOWN && key==VK_BACK && cursor) {
            for (int i=cursor;i<length;i++) note[i-1]=note[i];
            length--; cursor--; changed=TRUE; status=NULL;
        } else if ((msg==WM_KEYDOWN && key==VK_RETURN) || (msg==WM_CHAR && key>=32 && key<127)) {
            if (length==CAP) status="Note is full";
            else {
                for (int i=length;i>cursor;i--) note[i]=note[i-1];
                note[cursor++]=key==VK_RETURN?'\n':(char)key;
                length++; changed=TRUE; status=NULL;
            }
        } else return 0;
        InvalidateRect(h,NULL,FALSE); return 0;
    }
    if (msg==WM_DESTROY) { PostQuitMessage(0); return 0; }
    return DefWindowProcA(h,msg,key,arg);
}
void start(void) {
    page.px=HeapAlloc(GetProcessHeap(),0,page.w*page.h*4);
    if (!page.px) ExitProcess(1);
    load();
    WNDCLASSA cls={.lpfnWndProc=proc,.lpszClassName="SFNotes"};
    if (!RegisterClassA(&cls)) ExitProcess(1);
    HWND h=CreateWindowA("SFNotes","Notes",WS_OVERLAPPEDWINDOW,CW_USEDEFAULT,CW_USEDEFAULT,page.w,page.h+SF_TITLE_HEIGHT,NULL,NULL,NULL,NULL);
    if (!h) ExitProcess(2);
    ShowWindow(h,SW_SHOW); UpdateWindow(h);
    MSG msg;
    while (GetMessageA(&msg,NULL,0,0)>0) { TranslateMessage(&msg); DispatchMessageA(&msg); }
    log_message("[notes] WM_QUIT\n");
    ExitProcess(0);
}
