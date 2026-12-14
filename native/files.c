#define _GNU_SOURCE
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>
#include "client.h"

enum { PATH_CAP=192 };
static int width=598,height=394,rows=8;
typedef struct { char name[PATH_CAP]; int kind; } Item;
static Item *items;
static int count,first,selected;
static char path[PATH_CAP],status[96];
static const char *const places[]={"/root","/root/Documents","/root/Downloads","/Windows","/tmp","/"};
static const char *const names[]={"Home","Documents","Downloads","Windows","Temporary","File system"};

static int compare(const void *a,const void *b) {
    const Item *left=a,*right=b;
    if ((left->kind==DT_DIR)!=(right->kind==DT_DIR)) return left->kind==DT_DIR?-1:1;
    return strcasecmp(left->name,right->name);
}
static void browse(const char *dir) {
    DIR *stream=opendir(dir);
    if (!stream) { snprintf(status,sizeof(status),"%s",strerror(errno)); return; }
    if (dir!=path) strcpy(path,dir);
    count=first=0; selected=-1; status[0]=0;
    for (;;) {
        errno=0;
        struct dirent *e=readdir(stream);
        if (!e) {
            if (errno) snprintf(status,sizeof(status),"%s",strerror(errno));
            break;
        }
        if (*e->d_name=='.' || strlen(e->d_name)>=PATH_CAP) continue;
        if (count%32==0) {
            Item *next=realloc(items,(count+32)*sizeof(*items));
            if (!next) { strcpy(status,"Out of memory"); break; }
            items=next;
        }
        strcpy(items[count].name,e->d_name);
        items[count++].kind=e->d_type;
    }
    closedir(stream);
    if (count>1) qsort(items,count,sizeof(*items),compare);
    printf("[files] %s (%d)\n",path,count); fflush(stdout);
}
static void parent(void) {
    char name[PATH_CAP]; strcpy(name,path);
    char *last=strrchr(name,'/');
    if (last) { last[last==name]=0; browse(name); }
}
static void open_item(int n) {
    if (n<0 || n>=count) return;
    selected=n;
    char name[PATH_CAP];
    if (snprintf(name,sizeof(name),"%s%s%s",path,path[1]?"/":"",items[n].name)>=PATH_CAP) {
        strcpy(status,"Path too long"); return;
    }
    struct stat st;
    if (stat(name,&st)<0) snprintf(status,sizeof(status),"%s",strerror(errno));
    else if (S_ISDIR(st.st_mode)) browse(name);
    else snprintf(status,sizeof(status),"%ld bytes   /   %04o",(long)st.st_size,st.st_mode&07777);
}
static void page(int delta) {
    first=clamp(first+delta*rows,0,count?(count-1)/rows*rows:0);
    status[0]=0; selected=-1;
}
static bool input(int x,int y,int key,unsigned state) {
    if (key==XK_BackSpace || (!key && contains((Rect){12,8,62,32},x,y))) parent();
    else if (key==XK_F5 || (!key && contains((Rect){width-88,8,76,32},x,y))) browse(path);
    else if (key==XK_Page_Up || (!key && contains((Rect){width-168,height-40,76,36},x,y))) page(-1);
    else if (key==XK_Page_Down || (!key && contains((Rect){width-88,height-40,76,36},x,y))) page(1);
    else if (key==XK_Up || key==XK_Down) {
        selected=clamp(selected+(key==XK_Up?-1:1),0,count-1);
        first=max(0,selected/rows*rows); status[0]=0;
    } else if (key==XK_Return) open_item(selected);
    else if (!key && x<150 && y>=64 && y<64+6*42) browse(places[(y-64)/42]);
    else if (!key && x>=150 && y>=52 && y<52+rows*38) open_item(first+(y-52)/38);
    else return false;
    return true;
}
static void paint(Canvas c) {
    width=c.w; height=c.h; rows=(c.h-90)/38;
    first=(selected>=0?selected:first)/rows*rows;
    box(c,0,0,c.w,c.h,PAPER);
    rounded(c,12,8,62,32,9,LILAC,256); centered(c,43,15,"Up",BOLD,VIOLET);
    rounded(c,c.w-88,8,76,32,9,LILAC,256); centered(c,c.w-50,15,"Reload",BOLD,VIOLET);
    label(c,90,14,path,MEDIUM,INK,c.w-100);
    box(c,0,47,c.w,1,RULE);
    box(c,0,48,150,c.h-48,0xf5f5fb);
    for (int i=0;i<6;i++) {
        int y=64+i*42;
        bool active=!strcmp(places[i],path);
        if (active) rounded(c,10,y,130,36,9,0xe7e3ff,256);
        label(c,24,y+9,names[i],BOLD,active?VIOLET:SECONDARY,145);
    }
    if (!count) centered(c,(c.w+150)/2,c.h/2-19,"This folder is empty",MEDIUM,SECONDARY);
    for (int i=first;i<count && i<first+rows;i++) {
        int y=52+(i-first)*38;
        bool dir=items[i].kind==DT_DIR;
        if (selected==i) rounded(c,160,y,c.w-170,37,9,LILAC,256);
        sprite(c,172,y+8,dir?IC_FILES:IC_DOC,20);
        label(c,203,y+9,items[i].name,MEDIUM,INK,c.w-95);
        right(c,c.w-22,y+10,dir?"Folder":items[i].kind==DT_LNK?"Link":"File",SMALL,SECONDARY);
    }
    box(c,150,c.h-39,c.w-150,1,RULE);
    char info[48]; snprintf(info,sizeof(info),"%d - %d   of   %d",count?first+1:0,min(first+rows,count),count);
    label(c,172,c.h-28,*status?status:info,SMALL,SECONDARY,c.w-173);
    centered(c,c.w-130,c.h-29,"Previous",BOLD,first?VIOLET:0x9c9fb4);
    centered(c,c.w-50,c.h-29,"Next",BOLD,first+rows<count?VIOLET:0x9c9fb4);
}
int main(void) {
    browse(places[0]);
    if (!*path) browse("/");
    return run_client((Client){"Files","sf-files",598,394,-1,paint,input,NULL,NULL});
}
