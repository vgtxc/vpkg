//lastEdit=>2026.12.05-18:36
//lastEdit=>2026.12.04-21:04
//creat:2026.11.15
/* =====================================================================
 * vpkg.c -- pure C port of vpkg.py (single file, no third-party library)
 * build  : gcc -O2 vpkg.c -o vpkg.exe
 *
 * 需求对应:
 *  2.1 单文件; 命名与 python 一致(仅 C 语法冲突处加下划线)
 *  2.2 无第三方库; 不使用 <windows.h>; 平台差异仅头部处理一次
 *  2.3 三大主函数 init_program / extra_config / extra_command
 *  3.1 list/kv_map/kvMap_info/kvMap_tool/kvMap_script 有序+idx+方法内置
 *  3.2 特殊处理统一 unique_handle(); 辅助函数统一 _func_aux
 *  3.2.3 无意义返回值统一 vpkg_retvalu
 *
 * 实现要点:
 *  A. 所有删除操作(aux_remove/aux_rmtree/clean)均采用"纯删除"语义:
 *     不产生 .vpkg_trash_* 隔离目录; 占用时仅重试, 失败直接报错。
 *  B. 长路径: Windows 转 L"\\?\C:\..." 宽字符, 走 CRT 宽字符接口。
 *  C. 分卷: 通用识别 .7z.NNN/.zip.NNN/.rar.NNN/.partNNN.rar, 只解压首卷。
 *  D. 日志: ANSI 转义序列; Win10+ 开启 VT, POSIX 用 isatty, 非终端自动降级。
 * ===================================================================== */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <stdbool.h>
#include <ctype.h>
#include <errno.h>
#include <wchar.h>
#include <time.h>
#include <stdint.h>
#include <sys/stat.h>
#include <sys/types.h>

/* ===================== 唯一的平台条件编译块 ===================== */
#ifdef _WIN32
#  include <direct.h>
#  include <io.h>
#  include <process.h>
#  define VPKG_OS_WIN 1
#  define usleep(us)                                                          \
    do{                                                                       \
        clock_t _e = clock() +                                                \
            (clock_t)((double)(us)/1000.0*CLOCKS_PER_SEC/1000.0);              \
        while(clock() < _e){ }                                                \
    }while(0)
#  define mkdir(p,m)        _mkdir(p)
#  define rmdir(p)          _rmdir(p)
#  define setenv(k,v,o)     _putenv_s((k),(v))
#  define fork()            (-1)
#  define execve(a,b,c)     (-1)
#  define _exit(x)          exit(x)
#  define waitpid(a,b,c)    (-1)
#  define WIFEXITED(x)      (0)
#  define WEXITSTATUS(x)    (-1)
#  define readlink(a,b,c)   (-1)
#  define isatty(fd)        (0)
   typedef int DIR;
   struct dirent { char d_name[260]; };
#  define opendir(p)        ((DIR*)0)
#  define readdir(d)        ((struct dirent*)0)
#  define closedir(d)       ((void)0)
#  ifndef environ
#    define environ         _environ
#  endif
#  ifndef VPKG_USECONDS_DEFINED
#    define VPKG_USECONDS_DEFINED 1
     typedef unsigned int useconds_t;
#  endif
   __declspec(dllimport) void* __stdcall GetStdHandle(unsigned long);
   __declspec(dllimport) int   __stdcall GetConsoleMode(void*, unsigned long*);
   __declspec(dllimport) int   __stdcall SetConsoleMode(void*, unsigned long);
#  define VPKG_STD_OUTPUT_HANDLE ((unsigned long)-11)
#  define VPKG_ENABLE_VT         0x0004UL
#else
#  include <dirent.h>
#  include <unistd.h>
#  include <sys/wait.h>
#  define VPKG_OS_WIN 0
#  define _spawnvpe(m,f,a,e)  (-1)
#  define _P_WAIT             0
#  define _putenv_s(k,v)      setenv((k),(v),1)
#  define _pgmptr             ((char*)0)
#  define _environ            environ
#  define _fullpath(b,p,n)    ((char*)0)
#  define _sleep(ms)          usleep((useconds_t)(ms)*1000)
#  define _wstat64(w,st)      (-1)
#  define _wmkdir(w)          (-1)
#  define _wrmdir(w)          (-1)
#  define _wremove(w)         (-1)
#  define _wrename(a,b)       (-1)
#  define _wfopen(w,m)        ((FILE*)0)
#  define _wfindfirst64(w,f)  (-1)
#  define _wfindnext64(h,f)   (-1)
#  define _findclose(h)       (-1)
#  define _A_SUBDIR           0x10
#  define _S_IFDIR            0040000
   struct _stat64 { int st_mode; };
   struct _wfinddata64_t { unsigned attrib; wchar_t name[260]; };
#  define GetStdHandle(x)        ((void*)0)
#  define GetConsoleMode(h,m)    (0)
#  define SetConsoleMode(h,m)    (0)
#  define VPKG_STD_OUTPUT_HANDLE ((unsigned long)0)
#  define VPKG_ENABLE_VT         0UL
extern char **environ;
#endif

static const int vpkg_os_win = VPKG_OS_WIN;

typedef struct list         list;
typedef struct kv_map       kv_map;
typedef struct kvMap_info   kvMap_info;
typedef struct kvMap_tool   kvMap_tool;
typedef struct kvMap_script kvMap_script;
typedef struct _func_aux_t  _func_aux_t;

extern const char *vpkg_retvalu;
extern kvMap_info   vpkg_info;
extern kvMap_tool   vpkg_tool;
extern kvMap_script vpkg_script;
extern list vpkg_conf_symbol, vpkg_info_kwOrder;
extern char *vpkg_root, *vpkg_root_system, *vpkg_root_tool,
            *vpkg_root_script, *vpkg_root_cache, *vpkg_root_extra, *vpkg_conf_path;

static void log_info(const char *fmt, ...);
static void log_warn(const char *fmt, ...);
static void log_erro(const char *fmt, ...);

/* =====================================================================
 * 01.基础数据结构: list
 * ===================================================================== */
struct list {
    char **v; int n, cap; int idx;
    const char *(*init)  (list *self);
    const char *(*append)(list *self, const char *valu);
    const char *(*insert)(list *self, int idx, const char *valu);
    const char *(*change)(list *self, int idx, const char *valu);
    int         (*find)  (list *self, const char *valu);
    const char *(*delete)(list *self, int idx);
    const char *(*print) (list *self);
    const char *(*clear) (list *self);
    const char *(*free)  (list *self);
};
static const char *list_init_impl(list *self){
    self->v=NULL; self->n=0; self->cap=0; self->idx=-1; return vpkg_retvalu;
}
static const char *list_append_impl(list *self,const char *valu){
    if(self->n==self->cap){
        self->cap=self->cap?self->cap*2:8;
        self->v=(char**)realloc(self->v,(size_t)self->cap*sizeof(char*));
    }
    size_t len=strlen(valu)+1;
    self->v[self->n]=(char*)malloc(len); memcpy(self->v[self->n],valu,len);
    self->idx=self->n; self->n++;
    return vpkg_retvalu;
}
static const char *list_insert_impl(list *self,int idx,const char *valu){
    if(idx<0||idx>self->n) return vpkg_retvalu;
    list_append_impl(self,valu);
    for(int i=self->n-1;i>idx;i--){ char*t=self->v[i]; self->v[i]=self->v[i-1]; self->v[i-1]=t; }
    self->idx=idx; return vpkg_retvalu;
}
static const char *list_change_impl(list *self,int idx,const char *valu){
    if(idx<0||idx>=self->n) return vpkg_retvalu;
    free(self->v[idx]);
    size_t len=strlen(valu)+1;
    self->v[idx]=(char*)malloc(len); memcpy(self->v[idx],valu,len);
    self->idx=idx; return vpkg_retvalu;
}
static int list_find_impl(list *self,const char *valu){
    for(int i=0;i<self->n;i++) if(!strcmp(self->v[i],valu)){ self->idx=i; return i; }
    self->idx=-1; return -1;
}
static const char *list_delete_impl(list *self,int idx){
    if(idx<0||idx>=self->n) return vpkg_retvalu;
    free(self->v[idx]);
    for(int i=idx;i<self->n-1;i++) self->v[i]=self->v[i+1];
    self->n--; self->idx=self->n?self->n-1:-1; return vpkg_retvalu;
}
static const char *list_print_impl(list *self){
    for(int i=0;i<self->n;i++) log_info("list[%d] -> %s",i,self->v[i]);
    return vpkg_retvalu;
}
static const char *list_clear_impl(list *self){
    for(int i=0;i<self->n;i++) free(self->v[i]);
    self->n=0; self->idx=-1; return vpkg_retvalu;
}
static const char *list_free_impl(list *self){
    list_clear_impl(self); free(self->v); self->v=NULL; self->cap=0; return vpkg_retvalu;
}
static list list_new(void){
    list l; l.v=NULL; l.n=l.cap=0; l.idx=-1;
    l.init=list_init_impl; l.append=list_append_impl; l.insert=list_insert_impl;
    l.change=list_change_impl; l.find=list_find_impl; l.delete=list_delete_impl;
    l.print=list_print_impl; l.clear=list_clear_impl; l.free=list_free_impl;
    return l;
}

/* =====================================================================
 * 01.基础数据结构: kv_map
 * ===================================================================== */
typedef struct { char *key; list valu; } kv_node;
struct kv_map {
    kv_node *v; int n, cap; int idx;
    const char *(*init)  (kv_map *self);
    const char *(*append)(kv_map *self,const char *key,const char *valu);
    const char *(*insert)(kv_map *self,int idx,const char *key,const char *valu);
    const char *(*change)(kv_map *self,const char *key,const char *valu);
    int         (*find)  (kv_map *self,const char *key);
    const char *(*delete)(kv_map *self,const char *key);
    const char *(*print) (kv_map *self);
    const char *(*free)  (kv_map *self);
    list       *(*at)    (kv_map *self,const char *key);
};
static const char *kv_map_init_impl(kv_map *self){
    self->v=NULL; self->n=0; self->cap=0; self->idx=-1; return vpkg_retvalu;
}
static const char *kv_map_append_impl(kv_map *self,const char *key,const char *valu){
    int i=self->find(self,key);
    if(i>=0){ self->v[i].valu.append(&self->v[i].valu,valu); self->idx=i; return vpkg_retvalu; }
    if(self->n==self->cap){
        self->cap=self->cap?self->cap*2:8;
        self->v=(kv_node*)realloc(self->v,(size_t)self->cap*sizeof(kv_node));
    }
    kv_node *e=&self->v[self->n];
    size_t len=strlen(key)+1;
    e->key=(char*)malloc(len); memcpy(e->key,key,len);
    e->valu=list_new(); e->valu.append(&e->valu,valu);
    self->idx=self->n; self->n++; return vpkg_retvalu;
}
static const char *kv_map_insert_impl(kv_map *self,int idx,const char *key,const char *valu){
    if(idx<0||idx>self->n) return vpkg_retvalu;
    kv_map_append_impl(self,key,valu);
    for(int i=self->n-1;i>idx;i--){ kv_node t=self->v[i]; self->v[i]=self->v[i-1]; self->v[i-1]=t; }
    self->idx=idx; return vpkg_retvalu;
}
static const char *kv_map_change_impl(kv_map *self,const char *key,const char *valu){
    int i=self->find(self,key);
    if(i<0) return kv_map_append_impl(self,key,valu);
    self->v[i].valu.clear(&self->v[i].valu);
    self->v[i].valu.append(&self->v[i].valu,valu);
    self->idx=i; return vpkg_retvalu;
}
static int kv_map_find_impl(kv_map *self,const char *key){
    for(int i=0;i<self->n;i++) if(!strcmp(self->v[i].key,key)){ self->idx=i; return i; }
    self->idx=-1; return -1;
}
static const char *kv_map_delete_impl(kv_map *self,const char *key){
    int i=self->find(self,key); if(i<0) return vpkg_retvalu;
    free(self->v[i].key); self->v[i].valu.free(&self->v[i].valu);
    for(int k=i;k<self->n-1;k++) self->v[k]=self->v[k+1];
    self->n--; self->idx=self->n?self->n-1:-1; return vpkg_retvalu;
}
static const char *kv_map_print_impl(kv_map *self){
    for(int i=0;i<self->n;i++)
        for(int j=0;j<self->v[i].valu.n;j++)
            log_info("kv_map[%d] %s -> %s",i,self->v[i].key,self->v[i].valu.v[j]);
    return vpkg_retvalu;
}
static const char *kv_map_free_impl(kv_map *self){
    for(int i=0;i<self->n;i++){ free(self->v[i].key); self->v[i].valu.free(&self->v[i].valu); }
    free(self->v); self->v=NULL; self->n=self->cap=0; self->idx=-1; return vpkg_retvalu;
}
static list *kv_map_at_impl(kv_map *self,const char *key){
    int i=self->find(self,key); return i<0?NULL:&self->v[i].valu;
}
static kv_map kv_map_new(void){
    kv_map m; m.v=NULL; m.n=m.cap=0; m.idx=-1;
    m.init=kv_map_init_impl; m.append=kv_map_append_impl; m.insert=kv_map_insert_impl;
    m.change=kv_map_change_impl; m.find=kv_map_find_impl; m.delete=kv_map_delete_impl;
    m.print=kv_map_print_impl; m.free=kv_map_free_impl; m.at=kv_map_at_impl;
    return m;
}

/* =====================================================================
 * 02.辅助:动态字符串 strbuf
 * ===================================================================== */
typedef struct { char *s; size_t n, cap; } strbuf;
static void sb_init(strbuf *t){ t->cap=64; t->n=0; t->s=(char*)malloc(t->cap); t->s[0]=0; }
static void sb_need(strbuf *t,size_t need){
    if(need+1<=t->cap) return;
    size_t c=t->cap?t->cap:64; while(c<need+1) c*=2;
    t->s=(char*)realloc(t->s,c); t->cap=c;
}
static void sb_addn(strbuf *t,const char*p,size_t n){ sb_need(t,t->n+n); memcpy(t->s+t->n,p,n); t->n+=n; t->s[t->n]=0; }
static void sb_add(strbuf *t,const char*p){ if(p) sb_addn(t,p,strlen(p)); }
static void sb_addf(strbuf *t,const char*fmt,...){
    va_list ap; va_start(ap,fmt);
    char buf[4096]; int n=vsnprintf(buf,sizeof buf,fmt,ap); va_end(ap);
    if(n>0) sb_addn(t,buf,(size_t)n);
}
static char *sb_take(strbuf*t){ char*p=t->s; t->s=NULL; t->n=t->cap=0; return p; }
static void sb_free(strbuf*t){ free(t->s); t->s=NULL; t->n=t->cap=0; }

/* =====================================================================
 * 02.辅助:字符串处理
 * ===================================================================== */
static char *aux_strdup(const char*p){ size_t n=strlen(p)+1; char*q=(char*)malloc(n); memcpy(q,p,n); return q; }
static char *aux_replace(const char*src,const char*rep,const char*with){
    strbuf o; sb_init(&o);
    size_t rl=strlen(rep), wl=strlen(with), i=0, n=strlen(src);
    if(!rl){ sb_add(&o,src); return sb_take(&o); }
    while(i<n){
        if(i+rl<=n && !memcmp(src+i,rep,rl)){ sb_addn(&o,with,wl); i+=rl; }
        else { sb_addn(&o,src+i,1); i++; }
    }
    return sb_take(&o);
}
static void aux_replace_in(char**slot,const char*rep,const char*with){
    char*r=aux_replace(*slot,rep,with); free(*slot); *slot=r;
}
static bool aux_endswith(const char*s,const char*suf){
    size_t a=strlen(s),b=strlen(suf); return a>=b && !memcmp(s+a-b,suf,b);
}
static bool aux_startswith(const char*s,const char*pre){ return !strncmp(s,pre,strlen(pre)); }
static char *aux_strip(const char*s){
    while(*s&&isspace((unsigned char)*s)) s++;
    const char*e=s+strlen(s);
    while(e>s&&isspace((unsigned char)e[-1])) e--;
    size_t n=(size_t)(e-s); char*r=(char*)malloc(n+1); memcpy(r,s,n); r[n]=0; return r;
}

/* =====================================================================
 * 02.辅助:路径处理
 * ===================================================================== */
static void aux_slash(char*s){ for(;*s;++s) if(*s=='\\') *s='/'; }
static char *aux_basename(const char*p){ const char*b=strrchr(p,'/'); return aux_strdup(b?b+1:p); }
static char *aux_dirname(const char*p){
    const char*b=strrchr(p,'/'); if(!b) return aux_strdup("");
    size_t n=(size_t)(b-p); char*r=(char*)malloc(n+1); memcpy(r,p,n); r[n]=0; return r;
}
static char *aux_join(const char*a,const char*b){
    strbuf t; sb_init(&t); sb_addf(&t,"%s/%s",a,b); return sb_take(&t);
}
static void aux_setstr(char**slot,const char*valu){ free(*slot); *slot=aux_strdup(valu); }
/* aux_sleep: 毫秒级等待; 平台实现以闭包封装于内部 */
static void aux_sleep(int ms){
    void vpkg_sleep_ms(unsigned m){
        if(vpkg_os_win){
            clock_t end=clock()+(clock_t)((double)m*CLOCKS_PER_SEC/1000.0);
            while(clock()<end){ }
        } else {
            usleep((useconds_t)m*1000);
        }
    }
    vpkg_sleep_ms((unsigned)ms);
}
static wchar_t *aux_widen(const char*p){
    size_t n=mbstowcs(NULL,p,0);
    if(n==(size_t)-1) n=strlen(p);
    wchar_t*w=(wchar_t*)malloc((n+1)*sizeof(wchar_t));
    size_t k=mbstowcs(w,p,n+1);
    if(k==(size_t)-1) w[0]=0;
    return w;
}
static wchar_t *aux_wlong(const char*path){
    if(!vpkg_os_win) return aux_widen(path);
    if(!path||!*path) return aux_widen("");
    char*tmp=aux_strdup(path); aux_slash(tmp);
    strbuf o; sb_init(&o);
    if(!strncmp(tmp,"//",2)){ sb_add(&o,"\\\\?\\UNC\\"); sb_add(&o,tmp+2); }
    else if(((tmp[0]>='A'&&tmp[0]<='Z')||(tmp[0]>='a'&&tmp[0]<='z'))&&tmp[1]==':'){
        sb_add(&o,"\\\\?\\"); sb_add(&o,tmp);
    } else {
        char*abs=_fullpath(NULL,tmp,32768);
        if(abs){ aux_slash(abs);
            if(!strncmp(abs,"//",2)){ sb_add(&o,"\\\\?\\UNC\\"); sb_add(&o,abs+2); }
            else { sb_add(&o,"\\\\?\\"); sb_add(&o,abs); }
            free(abs);
        } else sb_add(&o,tmp);
    }
    free(tmp);
    for(char*q=o.s;*q;++q) if(*q=='/') *q='\\';
    wchar_t*w=aux_widen(o.s);
    sb_free(&o);
    return w;
}

/* =====================================================================
 * 02.辅助:文件系统基础操作(长路径安全)
 * ===================================================================== */
static bool aux_exists(const char*p){
    if(!p||!*p) return false;
    if(vpkg_os_win){
        wchar_t*w=aux_wlong(p);
        struct _stat64 st; int r=_wstat64(w,&st);
        free(w); return r==0;
    }
    struct stat st; return stat(p,&st)==0;
}
static bool aux_isdir(const char*p){
    if(!p||!*p) return false;
    if(vpkg_os_win){
        wchar_t*w=aux_wlong(p);
        struct _stat64 st; int r=_wstat64(w,&st);
        free(w); return r==0 && (st.st_mode&_S_IFDIR);
    }
    struct stat st; if(stat(p,&st)) return false;
    return (st.st_mode&S_IFMT)==S_IFDIR;
}
static bool aux_mkdir_one(const char*p){
    if(aux_isdir(p)) return true;
    if(vpkg_os_win){
        wchar_t*w=aux_wlong(p);
        int r=_wmkdir(w);
        free(w);
        return r==0||aux_isdir(p);
    }
    return mkdir(p,0755)==0||aux_isdir(p);
}
static bool aux_makedirs(const char*p){
    if(!p||!*p) return false;
    if(aux_isdir(p)) return true;
    char*tmp=aux_strdup(p); aux_slash(tmp);
    size_t n=strlen(tmp); while(n>1&&tmp[n-1]=='/') tmp[--n]=0;
    for(char*q=tmp+1;*q;++q){
        if(*q=='/'){ *q=0; aux_mkdir_one(tmp); *q='/'; }
    }
    bool ok=aux_mkdir_one(tmp);
    free(tmp); return ok;
}

/* =====================================================================
 * ★ 02.辅助:目录枚举(必须在 aux_remove/aux_rmtree 之前定义)
 * ===================================================================== */
/* aux_scandir: 列出目录下的一级文件与一级子目录(全路径) */
static bool aux_scandir(const char*aim,list*files,list*dirs){
    files->clear(files); dirs->clear(dirs);
    if(vpkg_os_win){
        wchar_t*w=aux_wlong(aim);
        size_t wn=wcslen(w);
        wchar_t*wp=(wchar_t*)malloc((wn+3)*sizeof(wchar_t));
        wcscpy(wp,w); wcscat(wp,L"\\*");
        struct _wfinddata64_t fd;
        intptr_t h=_wfindfirst64(wp,&fd);
        free(wp); free(w);
        if(h==-1) return false;
        do{
            if(!wcscmp(fd.name,L".")||!wcscmp(fd.name,L"..")) continue;
            char name[8192];
            size_t k=wcstombs(name,fd.name,sizeof name-1);
            if(k==(size_t)-1) continue;
            name[k]=0;
            char*full=aux_join(aim,name);
            if(fd.attrib & _A_SUBDIR) dirs->append(dirs,full);
            else files->append(files,full);
            free(full);
        }while(_wfindnext64(h,&fd)==0);
        _findclose(h);
    } else {
        DIR*d=opendir(aim); if(!d) return false;
        struct dirent*e;
        while((e=readdir(d))){
            if(!strcmp(e->d_name,".")||!strcmp(e->d_name,"..")) continue;
            char*full=aux_join(aim,e->d_name);
            if(aux_isdir(full)) dirs->append(dirs,full); else files->append(files,full);
            free(full);
        }
        closedir(d);
    }
    return true;
}
/* aux_listdir: 列出目录下的一级条目名(不含 . 与 ..) */
static bool aux_listdir(const char*aim,list*names){
    names->clear(names);
    if(vpkg_os_win){
        wchar_t*w=aux_wlong(aim);
        size_t wn=wcslen(w);
        wchar_t*wp=(wchar_t*)malloc((wn+3)*sizeof(wchar_t));
        wcscpy(wp,w); wcscat(wp,L"\\*");
        struct _wfinddata64_t fd;
        intptr_t h=_wfindfirst64(wp,&fd);
        free(wp); free(w);
        if(h==-1) return false;
        do{
            if(!wcscmp(fd.name,L".")||!wcscmp(fd.name,L"..")) continue;
            char name[8192];
            size_t k=wcstombs(name,fd.name,sizeof name-1);
            if(k==(size_t)-1) continue;
            name[k]=0;
            names->append(names,name);
        }while(_wfindnext64(h,&fd)==0);
        _findclose(h);
    } else {
        DIR*d=opendir(aim); if(!d) return false;
        struct dirent*e;
        while((e=readdir(d))){
            if(!strcmp(e->d_name,".")||!strcmp(e->d_name,"..")) continue;
            names->append(names,e->d_name);
        }
        closedir(d);
    }
    return true;
}

/* =====================================================================
 * ★ 02.辅助:纯删除语义(必须在 aux_scandir 之后定义)
 * aux_remove / aux_rmtree / aux_clean_strict 均不产生 .vpkg_trash_*
 * ===================================================================== */
/* aux_remove: 删除单个文件(纯删除, 无隔离兜底) */
static bool aux_remove(const char*p){
    if(!aux_exists(p)) return true;
    for(int i=0;i<8;i++){
        if(vpkg_os_win){
            wchar_t*w=aux_wlong(p);
            int r=_wremove(w);
            free(w);
            if(r==0) return true;
        } else {
            if(remove(p)==0||errno==ENOENT) return true;
        }
        aux_sleep(100);
    }
    log_erro("erro->file busy, can not delete...>%s<",p);
    return false;
}
/* aux_rmtree: 递归删除目录树(纯删除, 无隔离兜底) */
static bool aux_rmtree(const char*aim){
    if(!aux_exists(aim)) return true;
    if(!aux_isdir(aim))  return aux_remove(aim);
    list f=list_new(), d=list_new();
    aux_scandir(aim,&f,&d);
    bool ok=true;
    for(int i=0;i<f.n&&ok;i++) if(!aux_remove(f.v[i])) ok=false;
    for(int i=0;i<d.n&&ok;i++) if(!aux_rmtree(d.v[i])) ok=false;
    f.free(&f); d.free(&d);
    if(!ok) return false;
    if(vpkg_os_win){
        wchar_t*w=aux_wlong(aim);
        int r=_wrmdir(w); free(w);
        if(r!=0 && errno!=ENOENT){ log_erro("erro->rmdir failed...>%s<",aim); return false; }
    } else {
        if(rmdir(aim)!=0 && errno!=ENOENT){ log_erro("erro->rmdir failed...>%s<",aim); return false; }
    }
    return true;
}
/* aux_real_rmtree: 与 aux_rmtree 语义相同(纯删除), 保留符号供 _func_aux 兼容 */
static bool aux_real_rmtree(const char*aim){
    return aux_rmtree(aim);
}
/* aux_purge_trash: 机会性回收历史 .vpkg_trash_* 残留(当前版本不再产生新 trash) */
static void aux_purge_trash(const char*root){
    if(!aux_isdir(root)) return;
    list f=list_new(), d=list_new();
    aux_scandir(root,&f,&d);
    for(int i=0;i<d.n;i++){
        char*b=aux_basename(d.v[i]);
        if(!strncmp(b,".vpkg_trash_",12)) aux_rmtree(d.v[i]);
        free(b);
    }
    for(int i=0;i<f.n;i++){
        char*b=aux_basename(f.v[i]);
        if(!strncmp(b,".vpkg_trash_",12)) aux_remove(f.v[i]);
        free(b);
    }
    f.free(&f); d.free(&d);
}
/* aux_clean_dir: 保证 aim_path 存在且为空(纯删除 + 重建 + 校验, 最多三轮) */
static bool aux_clean_dir(const char*aim_path){
    if(!aux_exists(aim_path)){
        bool ok=aux_makedirs(aim_path);
        if(ok) log_warn("warn->creat the dir...>%s<",aim_path);
        return ok;
    }
    for(int round=0;round<3;round++){
        if(aux_rmtree(aim_path)){
            aux_makedirs(aim_path);
            if(aux_isdir(aim_path)){
                list f=list_new(), d=list_new();
                aux_scandir(aim_path,&f,&d);
                int real=f.n+d.n;
                f.free(&f); d.free(&d);
                if(real==0){ log_warn("warn->clean the dir...>%s<",aim_path); return true; }
            }
        }
        aux_sleep(150);
    }
    log_erro("erro->clean dir failed, residual exists...>%s<",aim_path);
    return false;
}
/* aux_clean_strict: clean 命令专用(纯删除, 与 aux_clean_dir 语义一致) */
static bool aux_clean_strict(const char*aim_path){
    return aux_clean_dir(aim_path);
}

/* =====================================================================
 * ★ 原 extra_command 内的四个闭包, 现统一并入 _func_aux
 * (aux_get_stop_dir 依赖 aux_listdir, 故放在目录枚举之后)
 * ===================================================================== */
static void aux_get_file_and_dir(const char*aim_path,list*file_list,list*dir_list){
    *file_list=list_new(); *dir_list=list_new();
    aux_scandir(aim_path,file_list,dir_list);
}
static void aux_get_differ_item(list*listA,list*listB,list*out){
    *out=list_new();
    for(int i=0;i<listB->n;i++)
        if(listA->find(listA,listB->v[i])<0) out->append(out,listB->v[i]);
}
static char *aux_get_stop_dir(const char*aim_path){
    char*current=aux_strdup(aim_path);
    for(;;){
        list names=list_new(); aux_listdir(current,&names);
        list entries=list_new(), subdirs=list_new();
        for(int i=0;i<names.n;i++){
            if(names.v[i][0]=='.') continue;
            entries.append(&entries,names.v[i]);
            char*full=aux_join(current,names.v[i]);
            if(aux_isdir(full)) subdirs.append(&subdirs,names.v[i]);
            free(full);
        }
        bool go=(entries.n==1&&subdirs.n==1);
        if(go){ char*nx=aux_join(current,subdirs.v[0]); free(current); current=nx; }
        names.free(&names); entries.free(&entries); subdirs.free(&subdirs);
        if(!go) return current;
    }
}

/* =====================================================================
 * 02.辅助:文件读写 / 拷贝 / 移动
 * ===================================================================== */
static FILE *aux_fopen(const char*p,const char*mode){
    if(vpkg_os_win){
        wchar_t*w=aux_wlong(p);
        wchar_t wm[16]; size_t k=mbstowcs(wm,mode,15); wm[k]=0;
        FILE*f=_wfopen(w,wm);
        free(w); return f;
    }
    return fopen(p,mode);
}
static char *aux_read(const char*p){
    FILE*f=aux_fopen(p,"rb"); if(!f) return NULL;
    strbuf t; sb_init(&t); char buf[65536]; size_t k;
    while((k=fread(buf,1,sizeof buf,f))>0) sb_addn(&t,buf,k);
    fclose(f); return sb_take(&t);
}
static bool aux_write(const char*p,const char*content){
    char*par=aux_dirname(p); aux_makedirs(par); free(par);
    FILE*f=NULL;
    for(int i=0;i<12&&!f;i++){ f=aux_fopen(p,"wb"); if(!f) aux_sleep(120); }
    if(!f){ log_erro("erro->file busy, can not write...>%s<",p); return false; }
    size_t n=strlen(content); bool ok=fwrite(content,1,n,f)==n;
    fclose(f); return ok;
}
static bool aux_copyfile(const char*src,const char*dst){
    FILE*fi=aux_fopen(src,"rb"); if(!fi) return false;
    FILE*fo=NULL;
    for(int i=0;i<12&&!fo;i++){ fo=aux_fopen(dst,"wb"); if(!fo) aux_sleep(120); }
    if(!fo){ fclose(fi); log_erro("erro->file busy...>%s<",dst); return false; }
    char buf[65536]; size_t k; bool ok=true;
    while((k=fread(buf,1,sizeof buf,fi))>0) if(fwrite(buf,1,k,fo)!=k){ ok=false; break; }
    fclose(fi); fclose(fo); return ok;
}
static bool aux_copytree(const char*src,const char*dst){
    if(!aux_makedirs(dst)) return false;
    list f=list_new(), d=list_new();
    aux_scandir(src,&f,&d);
    bool ok=true;
    for(int i=0;i<f.n&&ok;i++){ char*b=aux_basename(f.v[i]); char*t=aux_join(dst,b); ok=aux_copyfile(f.v[i],t); free(b); free(t); }
    for(int i=0;i<d.n&&ok;i++){ char*b=aux_basename(d.v[i]); char*t=aux_join(dst,b); ok=aux_copytree(d.v[i],t); free(b); free(t); }
    f.free(&f); d.free(&d); return ok;
}
static bool aux_rename(const char*src,const char*dst){
    for(int i=0;i<10;i++){
        if(vpkg_os_win){
            wchar_t*ws=aux_wlong(src); wchar_t*wd=aux_wlong(dst);
            int r=_wrename(ws,wd);
            free(ws); free(wd);
            if(r==0) return true;
        } else {
            if(rename(src,dst)==0) return true;
        }
        aux_sleep(120);
    }
    if(aux_isdir(src)){ if(aux_copytree(src,dst)) return aux_rmtree(src); }
    else if(aux_copyfile(src,dst)) return aux_remove(src);
    log_erro("erro->move failed...>%s< -> >%s<",src,dst);
    return false;
}
static int aux_run(char *const argv[], char *const envp[]){
    if(vpkg_os_win){
        intptr_t rc=_spawnvpe(_P_WAIT,argv[0],
                              (const char *const *)argv,
                              (const char *const *)envp);
        return (int)rc;
    }
    pid_t pid=fork();
    if(pid<0) return -1;
    if(pid==0){ execve(argv[0],argv,envp?envp:environ); _exit(127); }
    int st=0; waitpid(pid,&st,0);
    return WIFEXITED(st)?WEXITSTATUS(st):-1;
}

/* =====================================================================
 * 02.辅助:list / kv_map / 分卷 通用处理
 * ===================================================================== */
static bool aux_list_has(list*l,const char*v){ return l->find(l,v)>=0; }
static const char *aux_kv_first(kv_map*m,const char*key){
    list*l=m->at(m,key); return (l&&l->n)?l->v[0]:"";
}
static const char *aux_kv_join(kv_map*m,const char*key){
    strbuf t; sb_init(&t);
    list*l=m->at(m,key);
    if(l) for(int i=0;i<l->n;i++){ if(i) sb_add(&t,";"); sb_add(&t,l->v[i]); }
    return sb_take(&t);
}
static bool aux_is_volume(const char*name){
    size_t n=strlen(name);
    if(n>9 && !memcmp(name+n-4,".rar",4)){
        const char*dot=name+n-4; const char*p=dot-1; int dig=0;
        while(p>name&&isdigit((unsigned char)*p)){ p--; dig++; }
        if(dig>=1 && (size_t)(p-name)+1>=5 && !memcmp(p-4,".part",5)) return true;
    }
    const char*dot=strrchr(name,'.');
    if(!dot||dot==name) return false;
    const char*p=dot+1; if(!*p) return false;
    for(const char*q=p;*q;++q) if(!isdigit((unsigned char)*q)) return false;
    size_t head=(size_t)(dot-name);
    if(head>=3 && !memcmp(dot-3,".7z",3))  return true;
    if(head>=4 && !memcmp(dot-4,".zip",4)) return true;
    if(head>=4 && !memcmp(dot-4,".rar",4)) return true;
    return false;
}
static char *aux_volume_first(const char*path){
    char*base=aux_basename(path);
    if(!aux_is_volume(base)){ free(base); return NULL; }
    char*dir=aux_dirname(path); char*first=NULL;
    size_t n=strlen(base);
    if(n>4 && !memcmp(base+n-4,".rar",4)){
        char*dot=base+n-4; char*p=dot-1;
        while(p>base&&isdigit((unsigned char)*p)) p--;
        size_t pre=(size_t)(p-base)+1;
        strbuf t; sb_init(&t); sb_addn(&t,base,pre); sb_add(&t,"001.rar");
        first=aux_join(dir,t.s); sb_free(&t);
    } else {
        char*dot=strrchr(base,'.');
        size_t pre=(size_t)(dot-base);
        strbuf t; sb_init(&t); sb_addn(&t,base,pre); sb_add(&t,".001");
        first=aux_join(dir,t.s); sb_free(&t);
    }
    free(base); free(dir);
    return first;
}

/* =====================================================================
 * ★ _func_aux:统一辅助函数结构体
 * ===================================================================== */
struct _func_aux_t {
    char *(*strdup)(const char*);
    char *(*replace)(const char*,const char*,const char*);
    void  (*replace_in)(char**,const char*,const char*);
    bool  (*endswith)(const char*,const char*);
    bool  (*startswith)(const char*,const char*);
    char *(*strip)(const char*);
    void  (*slash)(char*);
    char *(*basename)(const char*);
    char *(*dirname)(const char*);
    char *(*join)(const char*,const char*);
    void  (*setstr)(char**,const char*);
    bool  (*exists)(const char*);
    bool  (*isdir)(const char*);
    bool  (*makedirs)(const char*);
    bool  (*scandir)(const char*,list*,list*);
    bool  (*listdir)(const char*,list*);
    bool  (*rmtree)(const char*);
    bool  (*remove)(const char*);
    bool  (*copyfile)(const char*,const char*);
    bool  (*copytree)(const char*,const char*);
    bool  (*rename)(const char*,const char*);
    char *(*read)(const char*);
    bool  (*write)(const char*,const char*);
    int   (*run)(char*const[],char*const[]);
    bool  (*clean_dir)(const char*);
    void  (*get_file_and_dir)(const char*,list*,list*);
    void  (*get_differ_item)(list*,list*,list*);
    char *(*get_stop_dir)(const char*);
    bool  (*list_has)(list*,const char*);
    const char *(*kv_first)(kv_map*,const char*);
    const char *(*kv_join)(kv_map*,const char*);
    bool  (*is_volume)(const char*);
    char *(*volume_first)(const char*);
    void  (*purge_trash)(const char*);
    bool  (*real_rmtree)(const char*);
    bool  (*clean_strict)(const char*);
};
static _func_aux_t _func_aux = {
    aux_strdup, aux_replace, aux_replace_in, aux_endswith, aux_startswith, aux_strip,
    aux_slash, aux_basename, aux_dirname, aux_join, aux_setstr,
    aux_exists, aux_isdir, aux_makedirs, aux_scandir, aux_listdir,
    aux_rmtree, aux_remove, aux_copyfile, aux_copytree, aux_rename,
    aux_read, aux_write, aux_run,
    aux_clean_dir, aux_get_file_and_dir, aux_get_differ_item, aux_get_stop_dir,
    aux_list_has, aux_kv_first, aux_kv_join,
    aux_is_volume, aux_volume_first, aux_purge_trash,
    aux_real_rmtree, aux_clean_strict
};

/* =====================================================================
 * 03.日志封装(ANSI 彩色输出)
 * ===================================================================== */
static int g_color_mode = -1;
static void color_init(void){
    if(g_color_mode != -1) return;
    g_color_mode = 0;
    if(vpkg_os_win){
        void *h = GetStdHandle(VPKG_STD_OUTPUT_HANDLE);
        unsigned long mode = 0;
        if(h && h != (void*)(long)-1 && GetConsoleMode(h,&mode)){
            if(SetConsoleMode(h, mode | VPKG_ENABLE_VT)) g_color_mode = 1;
        }
    } else {
        if(isatty(1)) g_color_mode = 1;
    }
}
static void color_set(int ansi){
    color_init();
    if(g_color_mode == 1) printf("\033[%dm", ansi);
}
static void color_reset(void){
    if(g_color_mode == 1) fputs("\033[0m", stdout);
}
static void log_info(const char*fmt,...){
    va_list ap; color_set(32); fputs("[INFO] ",stdout);
    va_start(ap,fmt); vprintf(fmt,ap); va_end(ap);
    color_reset(); putchar('\n'); fflush(stdout);
}
static void log_warn(const char*fmt,...){
    va_list ap; color_set(34); fputs("[WARN] ",stdout);
    va_start(ap,fmt); vprintf(fmt,ap); va_end(ap);
    color_reset(); putchar('\n'); fflush(stdout);
}
static void log_erro(const char*fmt,...){
    va_list ap; color_set(31); fputs("[ERRO] ",stdout);
    va_start(ap,fmt); vprintf(fmt,ap); va_end(ap);
    color_reset(); putchar('\n'); fflush(stdout);
}

/* =====================================================================
 * 04.进阶数据结构: kvMap_info
 * ===================================================================== */
struct kvMap_info {
    kv_map data; int idx;
    const char *(*init)(kvMap_info*);
    const char *(*append)(kvMap_info*,const char*,const char*);
    const char *(*insert)(kvMap_info*,int,const char*,const char*);
    const char *(*change)(kvMap_info*,const char*,const char*);
    int         (*find)(kvMap_info*,const char*);
    const char *(*delete)(kvMap_info*,const char*);
    const char *(*print)(kvMap_info*);
    const char *(*extra)(kvMap_info*,const char*);
    const char *(*get)(kvMap_info*,const char*);
    bool        (*getbool)(kvMap_info*,const char*);
};
static const char *kvMap_info_init(kvMap_info*s){ s->data.init(&s->data); s->idx=-1; return vpkg_retvalu; }
static const char *kvMap_info_append(kvMap_info*s,const char*k,const char*v){ s->data.change(&s->data,k,v); s->idx=s->data.idx; return vpkg_retvalu; }
static const char *kvMap_info_insert(kvMap_info*s,int i,const char*k,const char*v){ s->data.insert(&s->data,i,k,v); s->idx=s->data.idx; return vpkg_retvalu; }
static const char *kvMap_info_change(kvMap_info*s,const char*k,const char*v){ s->data.change(&s->data,k,v); s->idx=s->data.idx; return vpkg_retvalu; }
static int kvMap_info_find(kvMap_info*s,const char*k){ int i=s->data.find(&s->data,k); s->idx=i; return i; }
static const char *kvMap_info_delete(kvMap_info*s,const char*k){ s->data.delete(&s->data,k); s->idx=s->data.idx; return vpkg_retvalu; }
static const char *kvMap_info_print(kvMap_info*s){
    for(int i=0;i<s->data.n;i++)
        log_info("vpkg_info[%d] %-12s -> %s",i,s->data.v[i].key,_func_aux.kv_first(&s->data,s->data.v[i].key));
    return vpkg_retvalu;
}
static const char *kvMap_info_get(kvMap_info*s,const char*k){ return _func_aux.kv_first(&s->data,k); }
static bool kvMap_info_getbool(kvMap_info*s,const char*k){ return !strcmp(s->get(s,k),"True"); }
static void aux_split_lines(const char*text,list*lines){
    const char*p=text;
    while(*p){
        const char*e=strchr(p,'\n'); size_t len=e?(size_t)(e-p):strlen(p);
        if(len&&p[len-1]=='\r') len--;
        char*raw=(char*)malloc(len+1); memcpy(raw,p,len); raw[len]=0;
        char*probe=raw; while(*probe&&isspace((unsigned char)*probe)) probe++;
        if(*probe!='#'){
            char*st=_func_aux.strip(raw);
            if(*st) lines->append(lines,raw);
            free(st);
        }
        free(raw);
        if(!e) break;
        p=e+1;
    }
}
static const char *kvMap_info_extra(kvMap_info*self,const char*text){
    list lines=list_new(); aux_split_lines(text,&lines);
    if(lines.n<2||strcmp(lines.v[0],"info->vpkg")||strcmp(lines.v[lines.n-1],"over->vpkg")){
        lines.free(&lines); return vpkg_retvalu;
    }
    kv_map kv=kv_map_new();
    for(int i=1;i<lines.n-1;i++){
        const char*ln=lines.v[i];
        const char*colon=strchr(ln,':');
        if(!_func_aux.startswith(ln,"    ")||!colon){
            log_erro("erro->func:<extra_config>...config file \"sftw\" syntax panic!!!");
            for(int k=0;k<lines.n;k++) log_warn("%s",lines.v[k]);
            kv.free(&kv); lines.free(&lines); return vpkg_retvalu;
        }
        size_t klen=(size_t)(colon-(ln+4));
        char*kb=(char*)malloc(klen+1); memcpy(kb,ln+4,klen); kb[klen]=0;
        char*k=_func_aux.strip(kb); free(kb);
        char*v=_func_aux.strip(colon+1);
        kv.change(&kv,k,v); free(k); free(v);
    }
    for(int i=0;i<vpkg_info_kwOrder.n;i++){
        const char*key=vpkg_info_kwOrder.v[i];
        if(kv.find(&kv,key)<0) continue;
        self->append(self,key,_func_aux.kv_first(&kv,key));
    }
    kv.free(&kv); lines.free(&lines);
    return vpkg_retvalu;
}
static kvMap_info kvMap_info_new(void){
    kvMap_info m; m.data=kv_map_new(); m.idx=-1;
    m.init=kvMap_info_init; m.append=kvMap_info_append; m.insert=kvMap_info_insert;
    m.change=kvMap_info_change; m.find=kvMap_info_find; m.delete=kvMap_info_delete;
    m.print=kvMap_info_print; m.extra=kvMap_info_extra; m.get=kvMap_info_get; m.getbool=kvMap_info_getbool;
    return m;
}

/* =====================================================================
 * 04.进阶数据结构: kvMap_tool
 * ===================================================================== */
typedef struct {
    char *platform,*name,*version,*website,*local_path,*symbol_excu;
    kv_map install, env_arg;
    bool install_statu;
} tool_node;
struct kvMap_tool {
    tool_node *v; int n, cap; int idx;
    const char *(*init)(kvMap_tool*);
    tool_node  *(*append)(kvMap_tool*,const char*);
    const char *(*insert)(kvMap_tool*,int,const char*);
    const char *(*change)(kvMap_tool*,const char*,const char*,const char*);
    int         (*find)(kvMap_tool*,const char*);
    const char *(*delete)(kvMap_tool*,const char*);
    const char *(*print)(kvMap_tool*);
    const char *(*extra)(kvMap_tool*,const char*);
    tool_node  *(*at)(kvMap_tool*,const char*);
    const char *(*free)(kvMap_tool*);
};
static const char *kvMap_tool_init(kvMap_tool*s){ s->v=NULL; s->n=s->cap=0; s->idx=-1; return vpkg_retvalu; }
static int kvMap_tool_find(kvMap_tool*s,const char*name){
    for(int i=0;i<s->n;i++) if(!strcmp(s->v[i].name,name)){ s->idx=i; return i; }
    s->idx=-1; return -1;
}
static tool_node *kvMap_tool_at(kvMap_tool*s,const char*name){ int i=s->find(s,name); return i<0?NULL:&s->v[i]; }
static tool_node *kvMap_tool_append(kvMap_tool*s,const char*name){
    int i=s->find(s,name); if(i>=0){ s->idx=i; return &s->v[i]; }
    if(s->n==s->cap){ s->cap=s->cap?s->cap*2:16; s->v=(tool_node*)realloc(s->v,(size_t)s->cap*sizeof(tool_node)); }
    tool_node*t=&s->v[s->n]; memset(t,0,sizeof *t);
    t->name=_func_aux.strdup(name); t->platform=_func_aux.strdup(""); t->version=_func_aux.strdup("");
    t->website=_func_aux.strdup(""); t->local_path=_func_aux.strdup(""); t->symbol_excu=_func_aux.strdup("");
    t->install=kv_map_new(); t->env_arg=kv_map_new(); t->install_statu=false;
    s->idx=s->n; s->n++; return t;
}
static const char *kvMap_tool_insert(kvMap_tool*s,int idx,const char*name){
    if(idx<0||idx>s->n) return vpkg_retvalu;
    kvMap_tool_append(s,name);
    for(int i=s->n-1;i>idx;i--){ tool_node t=s->v[i]; s->v[i]=s->v[i-1]; s->v[i-1]=t; }
    s->idx=idx; return vpkg_retvalu;
}
static const char *kvMap_tool_change(kvMap_tool*s,const char*name,const char*key,const char*valu){
    tool_node*t=kvMap_tool_append(s,name);
    if(!strcmp(key,"platform"))         _func_aux.setstr(&t->platform,valu);
    else if(!strcmp(key,"version"))     _func_aux.setstr(&t->version,valu);
    else if(!strcmp(key,"website"))     _func_aux.setstr(&t->website,valu);
    else if(!strcmp(key,"local_path"))  _func_aux.setstr(&t->local_path,valu);
    else if(!strcmp(key,"symbol_excu")) _func_aux.setstr(&t->symbol_excu,valu);
    return vpkg_retvalu;
}
static void tool_node_free(tool_node*t){
    free(t->platform); free(t->name); free(t->version); free(t->website);
    free(t->local_path); free(t->symbol_excu);
    t->install.free(&t->install); t->env_arg.free(&t->env_arg);
}
static const char *kvMap_tool_delete(kvMap_tool*s,const char*name){
    int i=s->find(s,name); if(i<0) return vpkg_retvalu;
    tool_node_free(&s->v[i]);
    for(int k=i;k<s->n-1;k++) s->v[k]=s->v[k+1];
    s->n--; s->idx=s->n?s->n-1:-1; return vpkg_retvalu;
}
static const char *kvMap_tool_print(kvMap_tool*s){
    for(int i=0;i<s->n;i++)
        log_info("vpkg_tool[%d] %-15s -> %-5s -> %s",i,s->v[i].name,
                 s->v[i].install_statu?"True":"False",s->v[i].website);
    return vpkg_retvalu;
}
static const char *kvMap_tool_free(kvMap_tool*s){
    for(int i=0;i<s->n;i++) tool_node_free(&s->v[i]);
    free(s->v); s->v=NULL; s->n=s->cap=0; s->idx=-1; return vpkg_retvalu;
}
static const char *kvMap_tool_extra(kvMap_tool*self,const char*text){
    list lines=list_new(); aux_split_lines(text,&lines);
    const char*hk[6]={"platform","name","version","website","local_path","symbol_excu"};
    if(lines.n<8||strcmp(lines.v[0],"info->tool")||strcmp(lines.v[lines.n-1],"over->tool")){
        if(lines.n&&!strcmp(lines.v[0],"info->tool")){
            log_erro("erro->func:<extra_config>...config file \"tool\" syntax panic!!!");
            for(int i=0;i<lines.n;i++) log_warn("%s",lines.v[i]);
        }
        lines.free(&lines); return vpkg_retvalu;
    }
    char*kv[6]={0}; bool ok=true;
    for(int j=0;j<6;j++){
        strbuf pre; sb_init(&pre); sb_addf(&pre,"    %s:",hk[j]);
        if(!_func_aux.startswith(lines.v[1+j],pre.s)){ ok=false; sb_free(&pre); break; }
        kv[j]=_func_aux.strip(lines.v[1+j]+pre.n); sb_free(&pre);
    }
    if(!ok){
        log_erro("erro->func:<extra_config>...config file \"tool\" syntax panic!!!");
        for(int i=0;i<lines.n;i++) log_warn("%s",lines.v[i]);
        for(int j=0;j<6;j++) free(kv[j]);
        lines.free(&lines); return vpkg_retvalu;
    }
    if(strcmp(kv[0],vpkg_info.get(&vpkg_info,"platform"))){
        log_warn("warn->%s...%s...not match system platform...%s!!!",kv[1],kv[0],vpkg_info.get(&vpkg_info,"platform"));
        for(int j=0;j<6;j++) free(kv[j]);
        lines.free(&lines); return vpkg_retvalu;
    }
    tool_node*t=self->append(self,kv[1]);
    _func_aux.setstr(&t->platform,kv[0]); _func_aux.setstr(&t->version,kv[2]);
    _func_aux.setstr(&t->website,kv[3]);  _func_aux.setstr(&t->local_path,kv[4]);
    _func_aux.setstr(&t->symbol_excu,kv[5]);
    t->install.free(&t->install); t->env_arg.free(&t->env_arg);
    const char*state=NULL;
    for(int i=7;i<lines.n-1;i++){
        char*st=_func_aux.strip(lines.v[i]);
        if(!strcmp(st,"init->install")){ state="install"; free(st); continue; }
        if(!strcmp(st,"over->install")){ state=NULL;      free(st); continue; }
        if(!strcmp(st,"init->env_arg")){ state="env_arg"; free(st); continue; }
        if(!strcmp(st,"over->env_arg")){ state=NULL;      free(st); continue; }
        char*eq=strchr(st,'=');
        if(state&&*st&&eq){
            *eq=0;
            char*k=_func_aux.strip(st), *v=_func_aux.strip(eq+1);
            kv_map*target=!strcmp(state,"install")?&t->install:&t->env_arg;
            target->append(target,k,v);
            free(k); free(v);
        }
        free(st);
    }
    for(int j=0;j<6;j++) free(kv[j]);
    lines.free(&lines);
    return vpkg_retvalu;
}
static kvMap_tool kvMap_tool_new(void){
    kvMap_tool m; m.v=NULL; m.n=m.cap=0; m.idx=-1;
    m.init=kvMap_tool_init; m.append=kvMap_tool_append; m.insert=kvMap_tool_insert;
    m.change=kvMap_tool_change; m.find=kvMap_tool_find; m.delete=kvMap_tool_delete;
    m.print=kvMap_tool_print; m.extra=kvMap_tool_extra; m.at=kvMap_tool_at; m.free=kvMap_tool_free;
    return m;
}

/* =====================================================================
 * 04.进阶数据结构: kvMap_script
 * ===================================================================== */
typedef struct {
    char *platform,*name,*version,*website,*local_path,*content;
    bool install_statu;
} script_node;
struct kvMap_script {
    script_node *v; int n, cap; int idx;
    const char *(*init)(kvMap_script*);
    script_node*(*append)(kvMap_script*,const char*);
    const char *(*insert)(kvMap_script*,int,const char*);
    const char *(*change)(kvMap_script*,const char*,const char*,const char*);
    int         (*find)(kvMap_script*,const char*);
    const char *(*delete)(kvMap_script*,const char*);
    const char *(*print)(kvMap_script*);
    const char *(*extra)(kvMap_script*,const char*);
    script_node*(*at)(kvMap_script*,const char*);
    const char *(*write)(kvMap_script*,const char*);
    const char *(*free)(kvMap_script*);
};
static const char *kvMap_script_init(kvMap_script*s){ s->v=NULL; s->n=s->cap=0; s->idx=-1; return vpkg_retvalu; }
static int kvMap_script_find(kvMap_script*s,const char*name){
    for(int i=0;i<s->n;i++) if(!strcmp(s->v[i].name,name)){ s->idx=i; return i; }
    s->idx=-1; return -1;
}
static script_node *kvMap_script_at(kvMap_script*s,const char*name){ int i=s->find(s,name); return i<0?NULL:&s->v[i]; }
static script_node *kvMap_script_append(kvMap_script*s,const char*name){
    int i=s->find(s,name); if(i>=0){ s->idx=i; return &s->v[i]; }
    if(s->n==s->cap){ s->cap=s->cap?s->cap*2:16; s->v=(script_node*)realloc(s->v,(size_t)s->cap*sizeof(script_node)); }
    script_node*x=&s->v[s->n]; memset(x,0,sizeof *x);
    x->name=_func_aux.strdup(name); x->platform=_func_aux.strdup(""); x->version=_func_aux.strdup("");
    x->website=_func_aux.strdup(""); x->local_path=_func_aux.strdup(""); x->content=_func_aux.strdup("");
    x->install_statu=false;
    s->idx=s->n; s->n++; return x;
}
static const char *kvMap_script_insert(kvMap_script*s,int idx,const char*name){
    if(idx<0||idx>s->n) return vpkg_retvalu;
    kvMap_script_append(s,name);
    for(int i=s->n-1;i>idx;i--){ script_node t=s->v[i]; s->v[i]=s->v[i-1]; s->v[i-1]=t; }
    s->idx=idx; return vpkg_retvalu;
}
static const char *kvMap_script_change(kvMap_script*s,const char*name,const char*key,const char*valu){
    script_node*x=kvMap_script_append(s,name);
    if(!strcmp(key,"platform"))        _func_aux.setstr(&x->platform,valu);
    else if(!strcmp(key,"version"))    _func_aux.setstr(&x->version,valu);
    else if(!strcmp(key,"website"))    _func_aux.setstr(&x->website,valu);
    else if(!strcmp(key,"local_path")) _func_aux.setstr(&x->local_path,valu);
    else if(!strcmp(key,"content"))    _func_aux.setstr(&x->content,valu);
    return vpkg_retvalu;
}
static void script_node_free(script_node*x){
    free(x->platform); free(x->name); free(x->version); free(x->website);
    free(x->local_path); free(x->content);
}
static const char *kvMap_script_delete(kvMap_script*s,const char*name){
    int i=s->find(s,name); if(i<0) return vpkg_retvalu;
    script_node_free(&s->v[i]);
    for(int k=i;k<s->n-1;k++) s->v[k]=s->v[k+1];
    s->n--; s->idx=s->n?s->n-1:-1; return vpkg_retvalu;
}
static const char *kvMap_script_print(kvMap_script*s){
    for(int i=0;i<s->n;i++)
        log_info("vpkg_script[%d] %-15s -> %-5s -> %s",i,s->v[i].name,
                 s->v[i].install_statu?"True":"False",s->v[i].website);
    return vpkg_retvalu;
}
static const char *kvMap_script_free(kvMap_script*s){
    for(int i=0;i<s->n;i++) script_node_free(&s->v[i]);
    free(s->v); s->v=NULL; s->n=s->cap=0; s->idx=-1; return vpkg_retvalu;
}
static const char *kvMap_script_write(kvMap_script*s,const char*name){
    script_node*x=s->at(s,name);
    if(!x){ log_erro("erro->not exist script config...>%s<",name); return vpkg_retvalu; }
    if(_func_aux.write(x->local_path,x->content)){
        x->install_statu=_func_aux.exists(x->local_path);
        log_info("info->install script...>%s<",x->local_path);
    } else x->install_statu=false;
    return vpkg_retvalu;
}
static const char *kvMap_script_extra(kvMap_script*self,const char*text){
    list lines=list_new(); aux_split_lines(text,&lines);
    const char*hk[5]={"platform","name","version","website","local_path"};
    if(lines.n<7||strcmp(lines.v[0],"info->script")||strcmp(lines.v[lines.n-1],"over->script")){
        if(lines.n&&!strcmp(lines.v[0],"info->script")){
            log_erro("erro->func:<extra_config>...config file \"script\" syntax panic!!!");
            for(int i=0;i<lines.n;i++) log_warn("%s",lines.v[i]);
        }
        lines.free(&lines); return vpkg_retvalu;
    }
    char*kv[5]={0}; bool ok=true;
    for(int j=0;j<5;j++){
        strbuf pre; sb_init(&pre); sb_addf(&pre,"    %s:",hk[j]);
        if(!_func_aux.startswith(lines.v[1+j],pre.s)){ ok=false; sb_free(&pre); break; }
        kv[j]=_func_aux.strip(lines.v[1+j]+pre.n); sb_free(&pre);
    }
    if(!ok){
        log_erro("erro->func:<extra_config>...config file \"script\" syntax panic!!!");
        for(int i=0;i<lines.n;i++) log_warn("%s",lines.v[i]);
        for(int j=0;j<5;j++) free(kv[j]);
        lines.free(&lines); return vpkg_retvalu;
    }
    if(strcmp(kv[0],vpkg_info.get(&vpkg_info,"platform"))){
        log_warn("warn->%s...%s...not match system platform...%s!!!",kv[1],kv[0],vpkg_info.get(&vpkg_info,"platform"));
        for(int j=0;j<5;j++) free(kv[j]);
        lines.free(&lines); return vpkg_retvalu;
    }
    strbuf content; sb_init(&content);
    bool in_content=false;
    for(int i=6;i<lines.n-1;i++){
        char*st=_func_aux.strip(lines.v[i]);
        if(!strcmp(st,"init->content")){ in_content=true;  free(st); continue; }
        if(!strcmp(st,"over->content")){ in_content=false; free(st); continue; }
        free(st);
        if(in_content){
            const char*ln=lines.v[i];
            const char*body=strlen(ln)>=8?ln+8:ln;
            if(*body){ sb_add(&content,body); sb_add(&content,"\n"); }
        }
    }
    script_node*x=self->append(self,kv[1]);
    _func_aux.setstr(&x->platform,kv[0]); _func_aux.setstr(&x->version,kv[2]);
    _func_aux.setstr(&x->website,kv[3]);  _func_aux.setstr(&x->local_path,kv[4]);
    _func_aux.setstr(&x->content,content.s);
    sb_free(&content);
    for(int j=0;j<5;j++) free(kv[j]);
    lines.free(&lines);
    return vpkg_retvalu;
}
static kvMap_script kvMap_script_new(void){
    kvMap_script m; m.v=NULL; m.n=m.cap=0; m.idx=-1;
    m.init=kvMap_script_init; m.append=kvMap_script_append; m.insert=kvMap_script_insert;
    m.change=kvMap_script_change; m.find=kvMap_script_find; m.delete=kvMap_script_delete;
    m.print=kvMap_script_print; m.extra=kvMap_script_extra; m.at=kvMap_script_at;
    m.write=kvMap_script_write; m.free=kvMap_script_free;
    return m;
}

/* =====================================================================
 * 05.软件全局变量
 * ===================================================================== */
const char *vpkg_retvalu = "ugv_retvalu";
char *vpkg_root=NULL, *vpkg_root_system=NULL, *vpkg_root_tool=NULL,
     *vpkg_root_script=NULL, *vpkg_root_cache=NULL, *vpkg_root_extra=NULL,
     *vpkg_conf_path=NULL;
list vpkg_conf_symbol;
kvMap_info   vpkg_info;
kvMap_tool   vpkg_tool;
kvMap_script vpkg_script;
list vpkg_info_kwOrder, vpkg_tool_kwOrder, vpkg_script_kwOrder;
kv_map vpkg_infoFmt, vpkg_toolFmt, vpkg_scriptFmt;
list vpkg_cmd, vpkg_tool_basic;
kv_map vpkg_zip_ext, vpkg_download_proxy;
char *vpkg_conf = NULL;

/* =====================================================================
 * 06.软件内置默认配置(行表 + 运行时拼接, 完整 39 工具 + 3 脚本)
 * ===================================================================== */
static const char *vpkg_conf_lines[] = {
    "# lastEdit=>2026.11.25-21:23",
    "# lastEdit=>2026.11.16-20:54",
    "# lastEdit=>2026.11.12-20:05",
    "# creat:2026.02.01",
    "# vpkg基本配置",
    "info->vpkg",
    "    platform: x64-win",
    "    name: vpkg",
    "    version: v.xxx",
    "    website: https://github.com/vgtxc/vpkg",
    "    autor: vgtxc",
    "    publish: None",
    "    description: A lightWight sftw manager!!!",
    "    switch_proxy: False",
    "    switch_downTool: wget",
    "over->vpkg",
    "# 基础软件: a7z",
    "info->tool",
    "    platform: x64-win",
    "    name: a7z",
    "    version: v26.04",
    "    website: https://www.7-zip.org/",
    "    local_path: {vpkg_tool}/<name>/<version>",
    "    symbol_excu: <local_path>/7za.exe",
    "    init->install",
    "        <local_path>=https://github.com/ip7z/7zip/releases/download/26.04/7z2604-extra.7z",
    "    over->install",
    "    init->env_arg",
    "        path=<local_path>",
    "    over->env_arg",
    "over->tool",
    "# 基础软件: aria2",
    "info->tool",
    "    platform: x64-win",
    "    name: aria2",
    "    version: v1.37.0",
    "    website: https://github.com/aria2/aria2",
    "    local_path: {vpkg_tool}/<name>/<version>",
    "    symbol_excu: <local_path>/aria2c.exe",
    "    init->install",
    "        <local_path>=https://github.com/aria2/aria2/releases/latest/download/aria2-1.37.0-win-64bit-build1.zip",
    "    over->install",
    "    init->env_arg",
    "        aria2_home=<local_path>",
    "        path=<local_path>",
    "    over->env_arg",
    "over->tool",
    "# 下载软件: wget",
    "info->tool",
    "    platform: x64-win",
    "    name: wget",
    "    version: v1.25.0",
    "    website: https://eternallybored.org/misc/wget/",
    "    local_path: {vpkg_tool}/<name>/<version>",
    "    symbol_excu: <local_path>/wget.exe",
    "    init->install",
    "        <local_path>=https://eternallybored.org/misc/wget/releases/wget-1.25.0-win64.zip",
    "    over->install",
    "    init->env_arg",
    "        wget_home=<local_path>",
    "        path=<local_path>",
    "    over->env_arg",
    "over->tool",
    "# 截图软件: fastCapture",
    "info->tool",
    "    platform: x64-win",
    "    name: fastCapture",
    "    version: v11.3",
    "    website: https://www.faststone.org/",
    "    local_path: {vpkg_tool}/<name>/<version>",
    "    symbol_excu: <local_path>/FSCapture.exe",
    "    init->install",
    "        <local_path>=https://www.faststonesoft.net/DN/FSCapture113.zip",
    "    over->install",
    "    init->env_arg",
    "        path=<local_path>",
    "    over->env_arg",
    "over->tool",
    "# 文本软件: sublime",
    "info->tool",
    "    platform: x64-win",
    "    name: sublime",
    "    version: v4215",
    "    website: https://www.sublimetext.com/",
    "    local_path: {vpkg_tool}/<name>/<version>",
    "    symbol_excu: <local_path>/sublime.exe",
    "    init->install",
    "        <local_path>=https://www.sublimetext.com/download_thanks?target=win-x64-portable#direct-downloads",
    "    over->install",
    "    init->env_arg",
    "        path=<local_path>",
    "    over->env_arg",
    "over->tool",
    "# 工具软件: 图像高分辨修复",
    "info->tool",
    "    platform: x64-win",
    "    name: ncnn_vulkan",
    "    version: v20250915",
    "    website: https://github.com/BtbN/FFmpeg-Builds",
    "    local_path: {vpkg_tool}/<name>/<version>",
    "    symbol_excu: <local_path>/waifu2x-ncnn-vulkan.exe",
    "    init->install",
    "        <local_path>=https://github.com/nihui/waifu2x-ncnn-vulkan/releases/download/20250915/waifu2x-ncnn-vulkan-20250915-windows.zip",
    "    over->install",
    "    init->env_arg",
    "        path=<local_path>",
    "    over->env_arg",
    "over->tool",
    "# 工具软件: 音频处理",
    "info->tool",
    "    platform: x64-win",
    "    name: ffmpeg",
    "    version: v.last",
    "    website: https://github.com/BtbN/FFmpeg-Builds",
    "    local_path: {vpkg_tool}/<name>/<version>",
    "    symbol_excu: <local_path>/bin/ffmpeg.exe",
    "    init->install",
    "        <local_path>=https://github.com/BtbN/FFmpeg-Builds/releases/download/latest/ffmpeg-master-latest-win64-gpl.zip",
    "    over->install",
    "    init->env_arg",
    "        path=<local_path>/bin",
    "    over->env_arg",
    "over->tool",
    "# 工具软件: 代码管理",
    "info->tool",
    "    platform: x64-win",
    "    name: git",
    "    version: v2.55.0",
    "    website: https://git-scm.com/",
    "    local_path: {vpkg_tool}/<name>/<version>",
    "    symbol_excu: <local_path>/bin/git.exe",
    "    init->install",
    "        <local_path>=https://github.com/git-for-windows/git/releases/download/v2.55.0.windows.5/PortableGit-2.55.0.5-64-bit.7z.exe",
    "    over->install",
    "    init->env_arg",
    "        path=<local_path>",
    "        path=<local_path>/bin",
    "    over->env_arg",
    "over->tool",
    "# 工具软件: 包管理",
    "info->tool",
    "    platform: x64-win",
    "    name: pixi",
    "    version: v.last",
    "    website: https://github.com/prefix-dev/pixi",
    "    local_path: {vpkg_tool}/<name>/<version>",
    "    symbol_excu: <local_path>/pixi.exe",
    "    init->install",
    "        <local_path>=https://github.com/prefix-dev/pixi/releases/latest/download/pixi-x86_64-pc-windows-msvc.zip",
    "    over->install",
    "    init->env_arg",
    "        path=<local_path>",
    "    over->env_arg",
    "over->tool",
    "# 工具软件: 编译",
    "info->tool",
    "    platform: x64-win",
    "    name: cmake",
    "    version: v4.5.0-rc1",
    "    website: https://github.com/Kitware/CMake",
    "    local_path: {vpkg_tool}/<name>/<version>",
    "    symbol_excu: <local_path>/bin/cmake.exe",
    "    init->install",
    "        <local_path>=https://github.com/Kitware/CMake/releases/download/v4.5.0-rc1/cmake-4.5.0-rc1-windows-x86_64.zip",
    "    over->install",
    "    init->env_arg",
    "        path=<local_path>/bin",
    "    over->env_arg",
    "over->tool",
    "# 工具软件: 编译",
    "info->tool",
    "    platform: x64-win",
    "    name: xmake",
    "    version: v3.1.1",
    "    website: https://github.com/xmake-io/xmake",
    "    local_path: {vpkg_tool}/<name>/<version>",
    "    symbol_excu: <local_path>/xmake.exe",
    "    init->install",
    "        <local_path>=https://github.com/xmake-io/xmake/releases/download/v3.1.1/xmake-v3.1.1.win64.zip",
    "    over->install",
    "    init->env_arg",
    "        path=<local_path>",
    "    over->env_arg",
    "over->tool",
    "# 工具软件: 包管理",
    "info->tool",
    "    platform: x64-win",
    "    name: vcpkg",
    "    version: v20261016",
    "    website: https://github.com/microsoft/vcpkg",
    "    local_path: {vpkg_tool}/<name>/<version>",
    "    symbol_excu: <local_path>/vcpkg.exe",
    "    init->install",
    "        <local_path>=https://github.com/microsoft/vcpkg/archive/refs/tags/2026.10.16.zip",
    "        <local_path>=https://github.com/microsoft/vcpkg-tool/releases/download/2026-09-26/vcpkg.exe",
    "    over->install",
    "    init->env_arg",
    "        path=<local_path>",
    "        vcpkg_root=<local_path>",
    "        vcpkg_default_triplet=x64-mingw-static",
    "        vcpkg_default_host_triplet=x64-mingw-static",
    "        X_VCPKG_ASSET_SOURCES=x-azurl,https://mirrors.tuna.tsinghua.edu.cn/vcpkg/assets/",
    "        VCPKG_BINARY_SOURCES=clear;x-https,https://mirrors.tuna.tsinghua.edu.cn/vcpkg-ce/cache/,readwrite",
    "    over->env_arg",
    "over->tool",
    "# 工具软件: 编译器, nodejs",
    "info->tool",
    "    platform: x64-win",
    "    name: nodejs",
    "    version: v26.8.2",
    "    website: https://nodejs.org",
    "    local_path: {vpkg_tool}/<name>/<version>",
    "    symbol_excu: <local_path>/node.exe",
    "    init->install",
    "        <local_path>=https://nodejs.org/dist/v26.8.2/node-v26.8.2-win-x64.zip",
    "    over->install",
    "    init->env_arg",
    "        path=<local_path>",
    "        path=<local_path>/node_modules",
    "        path=<local_path>/node_pkg",
    "        npm_config_prefix=<local_path>/npm_pkg",
    "        npm_config_cache=<local_path>/npm_cache",
    "    over->env_arg",
    "over->tool",
    "# 工具软件: 编译器, python",
    "info->tool",
    "    platform: x64-win",
    "    name: python",
    "    version: v3.15.2",
    "    website: https://www.python.org",
    "    local_path: {vpkg_tool}/<name>/<version>",
    "    symbol_excu: <local_path>/python.exe",
    "    init->install",
    "        <local_path>=https://www.python.org/ftp/python/3.15.2/python-3.15.2-embed-amd64.zip",
    "        <local_path>=https://bootstrap.pypa.io/get-pip.py",
    "    over->install",
    "    init->env_arg",
    "        path=<local_path>",
    "        path=<local_path>/Scripts",
    "    over->env_arg",
    "over->tool",
    "# 工具软件: 编译器, rust",
    "info->tool",
    "    platform: x64-win",
    "    name: rust",
    "    version: v1.98.1",
    "    website: https://rust-lang.org/",
    "    local_path: {vpkg_tool}/<name>/<version>",
    "    symbol_excu: <local_path>/rustup-init.exe",
    "    init->install",
    "        <local_path>=https://static.rust-lang.org/rustup/dist/x86_64-pc-windows-msvc/rustup-init.exe",
    "    over->install",
    "    init->env_arg",
    "        rustup_home=<local_path>/rustup_home",
    "        cargo_home=<local_path>/cargo_home",
    "        path=<local_path>",
    "        path=<local_path>/cargo_home/bin",
    "        path=<local_path>/rustup_home",
    "    over->env_arg",
    "over->tool",
    "# 工具软件: 编译器, java",
    "info->tool",
    "    platform: x64-win",
    "    name: java",
    "    version: v27",
    "    website: https://www.java.com",
    "    local_path: {vpkg_tool}/<name>/<version>",
    "    symbol_excu: <local_path>/bin/java.exe",
    "    init->install",
    "        <local_path>=https://download.oracle.com/java/27/latest/jdk-27_windows-x64_bin.zip",
    "    over->install",
    "    init->env_arg",
    "        path=<local_path>/bin",
    "    over->env_arg",
    "over->tool",
    "# 工具软件: 编译器, golang",
    "info->tool",
    "    platform: x64-win",
    "    name: golang",
    "    version: v1.27.3",
    "    website: https://golang.google.cn/",
    "    local_path: {vpkg_tool}/<name>/<version>",
    "    symbol_excu: <local_path>/bin/go.exe",
    "    init->install",
    "        <local_path>=https://go.dev/dl/go1.27.3.windows-amd64.zip",
    "    over->install",
    "    init->env_arg",
    "        go_root=<local_path>",
    "        path=<local_path>",
    "    over->env_arg",
    "over->tool",
    "# 工具软件: 编译器, zig",
    "info->tool",
    "    platform: x64-win",
    "    name: zig",
    "    version: v0.17.1",
    "    website: https://ziglang.org/",
    "    local_path: {vpkg_tool}/<name>/<version>",
    "    symbol_excu: <local_path>/zig.exe",
    "    init->install",
    "        <local_path>=https://ziglang.com.cn/download/0.17.1/zig-x86_64-windows-0.17.1.zip",
    "    over->install",
    "    init->env_arg",
    "        path=<local_path>",
    "    over->env_arg",
    "over->tool",
    "# 工具软件: 编译器, vlang",
    "info->tool",
    "    platform: x64-win",
    "    name: vlang",
    "    version: v0.5",
    "    website: https://vlang.io/",
    "    local_path: {vpkg_tool}/<name>/<version>",
    "    symbol_excu: <local_path>/v.exe",
    "    init->install",
    "        <local_path>=https://github.com/vlang/v/releases/latest/download/v_windows.zip",
    "    over->install",
    "    init->env_arg",
    "        path=<local_path>",
    "    over->env_arg",
    "over->tool",
    "# 工具软件: 编译器, lua",
    "info->tool",
    "    platform: x64-win",
    "    name: lua",
    "    version: v5.5.0",
    "    website: https://www.lua.org/",
    "    local_path: {vpkg_tool}/<name>/<version>",
    "    symbol_excu: <local_path>/lua55.exe",
    "    init->install",
    "        <local_path>=https://xget.xi-xu.me/sf/projects/luabinaries/files/5.5.0/Tools%20Executables/lua-5.5.0_Win64_bin.zip",
    "        <local_path>=https://xget.xi-xu.me/sf/projects/luabinaries/files/5.5.0/Windows%20Libraries/Static/lua-5.5.0_Win64_mingw6_lib.zip",
    "        <local_path>=https://luarocks.github.io/luarocks/releases/luarocks-3.13.0-windows-64.zip",
    "    over->install",
    "    init->env_arg",
    "        luarocks_config=<local_path>/config.lua",
    "        path=<local_path>",
    "    over->env_arg",
    "over->tool",
    "# 工具软件: 编译器, lua_onePro",
    "info->tool",
    "    platform: x64-win",
    "    name: lua_onePro",
    "    version: v5.5.1.0",
    "    website: https://github.com/OneLuaPro/OneLuaPro",
    "    local_path: {vpkg_tool}/<name>/<version>",
    "    symbol_excu: <local_path>/bin/lua.exe",
    "    init->install",
    "        <local_path>=https://github.com/OneLuaPro/OneLuaPro/releases/download/v5.5.1.0/OneLuaPro-5.5.1.0-x64.zip",
    "        <local_path>/src_code=https://github.com/OneLuaPro/OneLuaPro/archive/refs/tags/v5.5.1.0.zip",
    "    over->install",
    "    init->env_arg",
    "        path=<local_path>/bin",
    "    over->env_arg",
    "over->tool",
    "# 工具软件: 编译器, mingw_w64",
    "info->tool",
    "    platform: x64-win",
    "    name: mingw_w64",
    "    version: v16.2.0",
    "    website: https://github.com/niXman/mingw-builds-binaries",
    "    local_path: {vpkg_tool}/<name>/<version>",
    "    symbol_excu: <local_path>/bin/gcc.exe",
    "    init->install",
    "        <local_path>=https://github.com/niXman/mingw-builds-binaries/releases/download/16.2.0-rt_v14-rev1/x86_64-16.2.0-release-posix-seh-ucrt-rt_v14-rev1.7z",
    "    over->install",
    "    init->env_arg",
    "        path=<local_path>/bin",
    "    over->env_arg",
    "over->tool",
    "# 工具软件: 编译器, msvc_kit",
    "info->tool",
    "    platform: x64-win",
    "    name: msvc_kit",
    "    version: v.last",
    "    website: https://github.com/loonghao/msvc-kit",
    "    local_path: {vpkg_tool}/<name>/<version>",
    "    symbol_excu: <local_path>/msvc-kit-x86_64-windows.exe",
    "    init->install",
    "        <local_path>=https://github.com/loonghao/msvc-kit/releases/latest/download/msvc-kit-x86_64-windows.exe",
    "    over->install",
    "    init->env_arg",
    "        path=<local_path>",
    "    over->env_arg",
    "over->tool",
    "# 工具软件: 编译器, msvc_delphier",
    "info->tool",
    "    platform: x64-win",
    "    name: msvc_delphier",
    "    version: v.last",
    "    website: https://github.com/Delphier/MSVC",
    "    local_path: {vpkg_tool}/<name>/<version>",
    "    symbol_excu: <local_path>/setup_x64.bat",
    "    init->install",
    "        <local_path>=https://github.com/Delphier/MSVC/releases/download/v14.51.36231/MSVC-14.51.36231.7z",
    "    over->install",
    "    init->env_arg",
    "        path=<local_path>",
    "    over->env_arg",
    "over->tool",
    "# 工具软件: 编译器, msvc_chnlm",
    "info->tool",
    "    platform: x64-win",
    "    name: msvc_chnlm",
    "    version: v14.51.36260",
    "    website: https://github.com/Delphier/MSVC",
    "    local_path: {vpkg_tool}/<name>/<version>",
    "    symbol_excu: <local_path>/setup_x64.bat",
    "    init->install",
    "        <local_path>=https://github.com/CHNLM/PortableMSVC-GUI/releases/download/msvc-14.51.36260/PortableMSVC-14.51.36231.7z",
    "    over->install",
    "    init->env_arg",
    "        path=<local_path>",
    "    over->env_arg",
    "over->tool",
    "# 工具软件: 编译器, w64devkit",
    "info->tool",
    "    platform: x64-win",
    "    name: w64devkit",
    "    version: v2.11.0",
    "    website: https://github.com/skeeto/w64devkit",
    "    local_path: {vpkg_tool}/<name>/<version>",
    "    symbol_excu: <local_path>/bin/gcc.exe",
    "    init->install",
    "        <local_path>=https://github.com/skeeto/w64devkit/releases/download/v2.11.0/w64devkit-x64-2.11.0.7z.exe",
    "    over->install",
    "    init->env_arg",
    "        path=<local_path>/bin",
    "    over->env_arg",
    "over->tool",
    "# 工具软件: 编译器, mingw-lite",
    "info->tool",
    "    platform: x64-win",
    "    name: mingw-lite",
    "    version: v2.11.0",
    "    website: https://github.com/redpanda-cpp/mingw-lite",
    "    local_path: {vpkg_tool}/<name>/<version>",
    "    symbol_excu: <local_path>/bin/gcc.exe",
    "    init->install",
    "        <local_path>=https://github.com/redpanda-cpp/mingw-lite/releases/download/next-17-20261101-r0/mingw64-ucrt-next-17-20261101-r0.7z",
    "    over->install",
    "    init->env_arg",
    "        path=<local_path>/bin",
    "    over->env_arg",
    "over->tool",
    "# 工具软件: 编译器, llvm_mingw",
    "info->tool",
    "    platform: x64-win",
    "    name: llvm_mingw",
    "    version: v20260908",
    "    website: https://github.com/mstorsjo/llvm-mingw",
    "    local_path: {vpkg_tool}/<name>/<version>",
    "    symbol_excu: <local_path>/bin/gcc.exe",
    "    init->install",
    "        <local_path>=https://github.com/mstorsjo/llvm-mingw/releases/download/20260908/llvm-mingw-20260908-ucrt-x86_64.zip",
    "    over->install",
    "    init->env_arg",
    "        path=<local_path>/bin",
    "    over->env_arg",
    "over->tool",
    "# 工具软件: 编译器, llvm_msvc",
    "info->tool",
    "    platform: x64-win",
    "    name: llvm_msvc",
    "    version: v777.3.1",
    "    website: https://github.com/aftermathlabs/llvm-msvc",
    "    local_path: {vpkg_tool}/<name>/<version>",
    "    symbol_excu: <local_path>/bin/clang-cl.exe",
    "    init->install",
    "        <local_path>=https://github.com/aftermathlabs/llvm-msvc/releases/download/llvm-msvc-v777.3.1/windows-wrapper-llvm-msvc-PDB.zip.001",
    "        <local_path>=https://github.com/aftermathlabs/llvm-msvc/releases/download/llvm-msvc-v777.3.1/windows-wrapper-llvm-msvc-PDB.zip.002",
    "    over->install",
    "    init->env_arg",
    "        path=<local_path>/bin",
    "    over->env_arg",
    "over->tool",
    "# 工具软件: 编译器, llvm_winlibs",
    "info->tool",
    "    platform: x64-win",
    "    name: llvm_winlibs",
    "    version: v16.2.0",
    "    website: https://github.com/brechtsanders/winlibs_mingw",
    "    local_path: {vpkg_tool}/<name>/<version>",
    "    symbol_excu: <local_path>/bin/gcc.exe",
    "    init->install",
    "        <local_path>=https://github.com/brechtsanders/winlibs_mingw/releases/download/16.2.0posix-23.1.3-14.0.0-ucrt-r3/winlibs-x86_64-posix-seh-gcc-16.2.0-llvm-23.1.3-mingw-w64ucrt-14.0.0-r3.7z",
    "    over->install",
    "    init->env_arg",
    "        path=<local_path>/bin",
    "    over->env_arg",
    "over->tool",
    "# 工具软件: 编译器, mingw_winlibs",
    "info->tool",
    "    platform: x64-win",
    "    name: mingw_winlibs",
    "    version: v16.2.0",
    "    website: https://github.com/brechtsanders/winlibs_mingw",
    "    local_path: {vpkg_tool}/<name>/<version>",
    "    symbol_excu: <local_path>/bin/gcc.exe",
    "    init->install",
    "        <local_path>=https://github.com/brechtsanders/winlibs_mingw/releases/download/16.2.0posix-23.1.3-14.0.0-ucrt-r3/winlibs-x86_64-posix-seh-gcc-16.2.0-mingw-w64ucrt-14.0.0-r3.7z",
    "    over->install",
    "    init->env_arg",
    "        path=<local_path>/bin",
    "    over->env_arg",
    "over->tool",
    "# 工具软件: 编译器, llvm_qt",
    "info->tool",
    "    platform: x64-win",
    "    name: llvm_qt",
    "    version: v6.11.2",
    "    website: https://github.com/yuanpeirong/buildQt",
    "    local_path: {vpkg_tool}/<name>/<version>",
    "    symbol_excu: <local_path>/bin/qmake.exe",
    "    init->install",
    "        <local_path>=https://github.com/yuanpeirong/buildQt/releases/download/Qt6.11.2_rev0/Qt_6.11.2-static-Release_llvm-mingw22.1.8_64_UCRT.7z",
    "    over->install",
    "    init->env_arg",
    "        path=<local_path>/bin",
    "    over->env_arg",
    "over->tool",
    "# 工具软件: 编译器, mingw_qt",
    "info->tool",
    "    platform: x64-win",
    "    name: mingw_qt",
    "    version: v6.11.2",
    "    website: https://github.com/yuanpeirong/buildQt",
    "    local_path: {vpkg_tool}/<name>/<version>",
    "    symbol_excu: <local_path>/bin/qmake.exe",
    "    init->install",
    "        <local_path>=https://github.com/yuanpeirong/buildQt/releases/download/Qt6.11.2_rev0/Qt_6.11.2-static-Release_mingw1620_64_UCRT.7z",
    "    over->install",
    "    init->env_arg",
    "        path=<local_path>/bin",
    "    over->env_arg",
    "over->tool",
    "# 工具软件: 编译器, msvc_qt",
    "info->tool",
    "    platform: x64-win",
    "    name: msvc_qt",
    "    version: v6.11.2",
    "    website: https://github.com/yuanpeirong/buildQt",
    "    local_path: {vpkg_tool}/<name>/<version>",
    "    symbol_excu: <local_path>/bin/qmake.exe",
    "    init->install",
    "        <local_path>=https://github.com/yuanpeirong/buildQt/releases/download/Qt6.11.2_rev0/Qt_6.11.2-static-Release_msvc2026_64.7z",
    "    over->install",
    "    init->env_arg",
    "        path=<local_path>/bin",
    "    over->env_arg",
    "over->tool",
    "# 工具软件: 下载软件, motrix",
    "info->tool",
    "    platform: x64-win",
    "    name: motrix",
    "    version: v2.2.1",
    "    website: https://motrix.app/zh/",
    "    local_path: {vpkg_tool}/<name>/<version>",
    "    symbol_excu: <local_path>/Motrix.exe",
    "    init->install",
    "        <local_path>=https://dl.motrix.app/releases/Motrix-2.2.1-win.zip",
    "    over->install",
    "    init->env_arg",
    "        path=<local_path>",
    "    over->env_arg",
    "over->tool",
    "# 工具软件: 代理工具, Hiddify",
    "info->tool",
    "    platform: x64-win",
    "    name: Hiddify",
    "    version: v.last",
    "    website: https://github.com/hiddify/hiddify-app",
    "    local_path: {vpkg_tool}/<name>/<version>",
    "    symbol_excu: <local_path>/Hiddify.exe",
    "    init->install",
    "        <local_path>=https://github.com/hiddify/hiddify-app/releases/lastest/download/Hiddify-Windows-Portable-x64.zip",
    "    over->install",
    "    init->env_arg",
    "        path=<local_path>",
    "    over->env_arg",
    "over->tool",
    "# 工具软件: 代理工具, FlClash",
    "info->tool",
    "    platform: x64-win",
    "    name: FlClash",
    "    version: v0.9.2",
    "    website: https://github.com/chen08209/FlClash",
    "    local_path: {vpkg_tool}/<name>/<version>",
    "    symbol_excu: <local_path>/FlClash.exe",
    "    init->install",
    "        <local_path>=https://github.com/chen08209/FlClash/releases/download/v0.9.2/FlClash-0.9.2-windows-amd64.zip",
    "    over->install",
    "    init->env_arg",
    "        path=<local_path>",
    "    over->env_arg",
    "over->tool",
    "# 工具软件: 代理工具, v2rayN",
    "info->tool",
    "    platform: x64-win",
    "    name: v2rayN",
    "    version: v7.25.6",
    "    website: https://github.com/2dust/v2rayN",
    "    local_path: {vpkg_tool}/<name>/<version>",
    "    symbol_excu: <local_path>/v2rayN.exe",
    "    init->install",
    "        <local_path>=https://github.com/2dust/v2rayN/releases/download/7.25.6/v2rayN-windows-64.zip",
    "    over->install",
    "    init->env_arg",
    "        path=<local_path>",
    "    over->env_arg",
    "over->tool",
    "# 工具软件: 反编译工具, cheat_engine",
    "info->tool",
    "    platform: x64-win",
    "    name: cheat_engine",
    "    version: v7.7.0",
    "    website: https://www.cheatengine.org",
    "    local_path: {vpkg_tool}/<name>/<version>",
    "    symbol_excu: <local_path>/cheatEngine.exe",
    "    init->install",
    "        <local_path>=void",
    "    over->install",
    "    init->env_arg",
    "        path=<local_path>",
    "    over->env_arg",
    "over->tool",
    "# 脚本: 取消shell代理",
    "info->script",
    "    platform: x64-win",
    "    name: unproxy",
    "    version: 1.0",
    "    website: void",
    "    local_path: {vpkg_script}/unproxy.bat",
    "    init->content",
    "        @echo off",
    "        set http_proxy=",
    "        set https_proxy=",
    "        echo info->remove the proxy",
    "    over->content",
    "over->script",
    "# 脚本: 设置代理",
    "info->script",
    "    platform: x64-win",
    "    name: proxy_clash",
    "    version: v1.0",
    "    website: void",
    "    local_path: {vpkg_script}/proxy_clash.bat",
    "    init->content",
    "        @echo off",
    "        set http_proxy=127.0.0.1:7890",
    "        set https_proxy=127.0.0.1:7890",
    "        echo info->set the proxy to http://127.0.0.1:7890",
    "    over->content",
    "over->script",
    "# 脚本: 设置代理",
    "info->script",
    "    platform: x64-win",
    "    name: proxy_v2ray",
    "    version: v1.0",
    "    website: void",
    "    local_path: {vpkg_script}/proxy_v2ray.bat",
    "    init->content",
    "        @echo off",
    "        set http_proxy=127.0.0.1:7880",
    "        set https_proxy=127.0.0.1:7880",
    "        echo info->set the proxy to http://127.0.0.1:7880",
    "    over->content",
    "over->script",
};
static char *vpkg_conf_default = NULL;
static void vpkg_conf_default_build(void){
    strbuf t; sb_init(&t);
    for(size_t i=0;i<sizeof vpkg_conf_lines/sizeof vpkg_conf_lines[0];i++){
        sb_add(&t,vpkg_conf_lines[i]); sb_add(&t,"\n");
    }
    free(vpkg_conf_default); vpkg_conf_default=sb_take(&t);
}

/* =====================================================================
 * 00.初始化: init_program
 * ===================================================================== */
static const char *init_program(void){
    char exe[8192]; exe[0]=0;
    if(vpkg_os_win){
        if(_pgmptr){ strncpy(exe,_pgmptr,sizeof exe-1); exe[sizeof exe-1]=0; }
    } else {
        ssize_t n=readlink("/proc/self/exe",exe,sizeof exe-1);
        if(n<0) n=0;
        exe[n]=0;
    }
    _func_aux.slash(exe);
    free(vpkg_root); vpkg_root=_func_aux.dirname(exe);
    free(vpkg_conf_path); vpkg_conf_path=_func_aux.join(vpkg_root,"vpkg.cnf");

    vpkg_conf_symbol=list_new();
    vpkg_conf_symbol.append(&vpkg_conf_symbol,"info->vpkg");
    vpkg_conf_symbol.append(&vpkg_conf_symbol,"info->tool");
    vpkg_conf_symbol.append(&vpkg_conf_symbol,"info->script");

    _func_aux.setstr(&vpkg_root_system,"{vpkg_root}/{platform}");
    _func_aux.setstr(&vpkg_root_tool,"{vpkg_root_system}/tool");
    _func_aux.setstr(&vpkg_root_script,"{vpkg_root_system}/script");
    _func_aux.setstr(&vpkg_root_cache,"{vpkg_root_system}/cache");
    _func_aux.setstr(&vpkg_root_extra,"{vpkg_root_system}/cache/extra_dir");

    vpkg_info_kwOrder=list_new();
    const char*ik[]={"platform","name","version","website","autor","publish",
                     "description","switch_proxy","switch_downTool"};
    const char*iv[]={"x64-win","vpkg","v20261112","https://github.com/vgtxc/vpkg","vgtxc",
                     "20261112","A lightWight portable software package manager!!!","False","wget"};
    for(int i=0;i<9;i++) vpkg_info_kwOrder.append(&vpkg_info_kwOrder,ik[i]);
    vpkg_infoFmt=kv_map_new();
    for(int i=0;i<9;i++) vpkg_infoFmt.append(&vpkg_infoFmt,ik[i],iv[i]);
    vpkg_info=kvMap_info_new();
    for(int i=0;i<9;i++) vpkg_info.append(&vpkg_info,ik[i],iv[i]);

    vpkg_tool_kwOrder=list_new();
    const char*tk[]={"platform","name","version","website","local_path","symbol_excu",
                     "install","env_arg","install_statu"};
    for(int i=0;i<9;i++) vpkg_tool_kwOrder.append(&vpkg_tool_kwOrder,tk[i]);
    vpkg_toolFmt=kv_map_new();
    for(int i=0;i<9;i++) vpkg_toolFmt.append(&vpkg_toolFmt,tk[i],"");
    vpkg_tool=kvMap_tool_new();

    vpkg_script_kwOrder=list_new();
    const char*sk[]={"platform","name","version","website","local_path","content","install_statu"};
    for(int i=0;i<7;i++) vpkg_script_kwOrder.append(&vpkg_script_kwOrder,sk[i]);
    vpkg_scriptFmt=kv_map_new();
    for(int i=0;i<7;i++) vpkg_scriptFmt.append(&vpkg_scriptFmt,sk[i],"");
    vpkg_script=kvMap_script_new();

    vpkg_tool_basic=list_new();
    vpkg_tool_basic.append(&vpkg_tool_basic,"a7z");
    vpkg_tool_basic.append(&vpkg_tool_basic,"aria2");
    vpkg_cmd=list_new();
    const char*cmds[]={"help","list","install","remove","shell","excu","gen_conf",
                       "clean_cache","clean_script","clean"};
    for(int i=0;i<10;i++) vpkg_cmd.append(&vpkg_cmd,cmds[i]);

    vpkg_zip_ext=kv_map_new();
    const char*single[]={".7z",".zip",".rar",".7z.exe"};
    for(int i=0;i<4;i++) vpkg_zip_ext.append(&vpkg_zip_ext,"single_file",single[i]);
    char buf[64];
    for(int i=1;i<=6;i++){ snprintf(buf,sizeof buf,".7z.%03d",i);      vpkg_zip_ext.append(&vpkg_zip_ext,"multi_7z",buf); }
    for(int i=1;i<=6;i++){ snprintf(buf,sizeof buf,".zip.%03d",i);     vpkg_zip_ext.append(&vpkg_zip_ext,"multi_zip",buf); }
    for(int i=1;i<=6;i++){ snprintf(buf,sizeof buf,".part%03d.rar",i); vpkg_zip_ext.append(&vpkg_zip_ext,"multi_rar",buf); }
    const char*defext[]={".7z",".zip",".rar",".7z.exe",".7z.001",".zip.001",".part001.rar"};
    for(int i=0;i<7;i++) vpkg_zip_ext.append(&vpkg_zip_ext,"default",defext[i]);
    for(int i=0;i<4;i++) vpkg_zip_ext.append(&vpkg_zip_ext,"filter",single[i]);
    const char*mk[]={"multi_7z","multi_zip","multi_rar"};
    for(int g=0;g<3;g++){
        list*l=vpkg_zip_ext.at(&vpkg_zip_ext,mk[g]);
        for(int i=0;i<l->n;i++) vpkg_zip_ext.append(&vpkg_zip_ext,"filter",l->v[i]);
    }

    vpkg_download_proxy=kv_map_new();
    const char*px[][2]={
        {"https://github.com/","gh/"},{"https://gist.github.com/","gist/"},
        {"https://gitlab.com/","gl/"},{"https://gitea.com/","gitea/"},
        {"https://codeberg.org/","codeberg/"},{"https://sourceforge.net/","sf/"},
        {"https://android.googlesource.com/","aosp/"},{"https://huggingface.co/","hf/"},
        {"https://civitai.com/","civitai/"},{"https://registry.npmjs.org/","npm/"},
        {"https://pypi.org/","pypi/"},{"https://repo.anaconda.com/","conda/"},
        {"https://conda.anaconda.org/","conda/community/"},{"https://repo1.maven.org/","maven/"},
        {"https://downloads.apache.org/","apache/"},{"https://plugins.gradle.org/","gradle/"},
        {"https://github.com/Homebrew/","homebrew/"},{"https://rubygems.org/","rubygems/"},
        {"https://cran.r-project.org/","cran/"},{"https://www.cpan.org/","cpan/"},
        {"https://tug.ctan.org/","ctan/"},{"https://proxy.golang.org/","golang/"},
        {"https://api.nuget.org/","nuget/"},{"https://crates.io/","crates/"},
        {"https://repo.packagist.org/","packagist/"},{"https://dl.flathub.org/","flathub/"},
        {"https://deb.debian.org/","debian/"},{"https://archive.ubuntu.com/","ubuntu/"},
        {"https://mirrors.kernel.org/fedora/","fedora/"},{"https://download.rockylinux.org/","rocky/"},
        {"https://download.opensuse.org/","opensuse/"},{"https://geo.mirror.pkgbuild.com/","arch/"},
        {"https://arxiv.org/","arxiv/"},{"https://f-droid.org/","fdroid/"},
        {"https://updates.jenkins.io/","jenkins/"},
    };
    for(size_t i=0;i<sizeof px/sizeof px[0];i++){
        strbuf t; sb_init(&t); sb_addf(&t,"https://xget.xi-xu.me/%s",px[i][1]);
        vpkg_download_proxy.append(&vpkg_download_proxy,px[i][0],t.s); sb_free(&t);
    }
    vpkg_conf_default_build();
    return vpkg_retvalu;
}

/* =====================================================================
 * 01.配置解析: extra_config
 * ===================================================================== */
static const char *extra_config(void){

    char *_resolve(const char*text,const char*platform,const char*name,
                   const char*version,const char*local_path){
        char*cur=_func_aux.strdup(text);
        const char*ph[11]={"{vpkg_root}","{vpkg_system}","{vpkg_tool}","{vpkg_script}",
                           "{vpkg_cache}","<platform>","<name>","<version>",
                           "<website>","<local_path>","<symbol_excu>"};
        const char*vl[11]={vpkg_root,vpkg_root_system,vpkg_root_tool,vpkg_root_script,
                           vpkg_root_cache,platform,name,version,version,local_path,local_path};
        for(int i=0;i<11;i++) _func_aux.replace_in(&cur,ph[i],vl[i]);
        return cur;
    }

    const char *_item_match(void){
        char*user=_func_aux.exists(vpkg_conf_path)?_func_aux.read(vpkg_conf_path):NULL;
        if(!user) user=_func_aux.strdup("");
        strbuf merged; sb_init(&merged);
        sb_add(&merged,vpkg_conf_default); sb_add(&merged,"\n"); sb_add(&merged,user);
        free(user);
        list lines=list_new();
        {
            char*p=merged.s;
            while(*p){
                char*e=strchr(p,'\n'); size_t len=e?(size_t)(e-p):strlen(p);
                if(len&&p[len-1]=='\r') len--;
                char*raw=(char*)malloc(len+1); memcpy(raw,p,len); raw[len]=0;
                char*probe=raw; while(*probe&&isspace((unsigned char)*probe)) probe++;
                if(*probe=='#') *raw=0;
                char*st=_func_aux.strip(raw);
                if(*st) lines.append(&lines,raw);
                free(st); free(raw);
                if(!e) break;
                p=e+1;
            }
        }
        sb_free(&merged);
        list splits=list_new();
        for(int i=0;i<lines.n;i++){
            char*st=_func_aux.strip(lines.v[i]);
            if(_func_aux.list_has(&vpkg_conf_symbol,st)){
                char b[32]; snprintf(b,sizeof b,"%d",i); splits.append(&splits,b);
            }
            free(st);
        }
        { char b[32]; snprintf(b,sizeof b,"%d",lines.n); splits.append(&splits,b); }
        for(int b=0;b+1<splits.n;b++){
            int lo=atoi(splits.v[b]), hi=atoi(splits.v[b+1]);
            if(hi<=lo) continue;
            strbuf block; sb_init(&block);
            for(int i=lo;i<hi;i++){ sb_add(&block,lines.v[i]); sb_add(&block,"\n"); }
            char*head=_func_aux.strip(lines.v[lo]);
            if(!strcmp(head,"info->vpkg"))        vpkg_info.extra(&vpkg_info,block.s);
            else if(!strcmp(head,"info->tool"))   vpkg_tool.extra(&vpkg_tool,block.s);
            else if(!strcmp(head,"info->script")) vpkg_script.extra(&vpkg_script,block.s);
            free(head); sb_free(&block);
        }
        lines.free(&lines); splits.free(&splits);
        return vpkg_retvalu;
    }

    const char *_item_extra(void){
        for(int i=0;i<vpkg_tool.n;i++){
            tool_node*t=&vpkg_tool.v[i];
            char*new_lp=_resolve(t->local_path,t->platform,t->name,t->version,t->local_path);
            char*new_sym=_resolve(t->symbol_excu,t->platform,t->name,t->version,new_lp);
            free(t->local_path); t->local_path=new_lp;
            free(t->symbol_excu); t->symbol_excu=new_sym;
            kv_map*maps[2]={&t->install,&t->env_arg};
            for(int m=0;m<2;m++){
                kv_map*mp=maps[m];
                for(int a=0;a<mp->n;a++){
                    char*nk=_resolve(mp->v[a].key,t->platform,t->name,t->version,new_lp);
                    free(mp->v[a].key); mp->v[a].key=nk;
                    for(int bb=0;bb<mp->v[a].valu.n;bb++){
                        char*nv=_resolve(mp->v[a].valu.v[bb],t->platform,t->name,t->version,new_lp);
                        free(mp->v[a].valu.v[bb]); mp->v[a].valu.v[bb]=nv;
                    }
                }
            }
        }
        for(int i=0;i<vpkg_script.n;i++){
            script_node*s=&vpkg_script.v[i];
            const char*ph[8]={"{vpkg_root}","{vpkg_system}","{vpkg_tool}","{vpkg_script}",
                              "{vpkg_cache}","<platform>","<name>","<version>"};
            const char*vl[8]={vpkg_root,vpkg_root_system,vpkg_root_tool,vpkg_root_script,
                              vpkg_root_cache,s->platform,s->platform,s->platform};
            for(int k=0;k<8;k++) _func_aux.replace_in(&s->local_path,ph[k],vl[k]);
        }
        return vpkg_retvalu;
    }

    const char *_item_check(void){
        const char *unique_handle(void){
            tool_node*pixi=vpkg_tool.at(&vpkg_tool,"pixi");
            if(!pixi) return vpkg_retvalu;
            script_node*s=vpkg_script.append(&vpkg_script,"prefix");
            _func_aux.setstr(&s->platform,"x64-win");
            _func_aux.setstr(&s->version,"1.0");
            _func_aux.setstr(&s->website,"void");
            char*lp=_func_aux.join(vpkg_root_script,"prefix.bat");
            _func_aux.setstr(&s->local_path,lp); free(lp);
            strbuf c; sb_init(&c);
            sb_addf(&c,"@echo off\ncall %s shell --manifest-path %s/pixi.toml",
                    pixi->symbol_excu,pixi->local_path);
            _func_aux.setstr(&s->content,c.s); sb_free(&c);
            s->install_statu=_func_aux.exists(s->local_path);
            if(pixi->install_statu){
                if(!s->install_statu)
                    log_warn("warn->pixi installed but prefix script miss...>%s<",s->local_path);
                pixi->install_statu=s->install_statu;
            }
            return vpkg_retvalu;
        }
        const char*platform=vpkg_info.get(&vpkg_info,"platform");
        for(int i=vpkg_tool.n-1;i>=0;i--)
            if(strcmp(vpkg_tool.v[i].platform,platform)) vpkg_tool.delete(&vpkg_tool,vpkg_tool.v[i].name);
        for(int i=vpkg_script.n-1;i>=0;i--)
            if(strcmp(vpkg_script.v[i].platform,platform)) vpkg_script.delete(&vpkg_script,vpkg_script.v[i].name);
        _func_aux.makedirs(vpkg_root_system);
        const char*ds[3]={vpkg_root_cache,vpkg_root_tool,vpkg_root_script};
        for(int i=0;i<3;i++)
            if(!_func_aux.exists(ds[i])){ _func_aux.makedirs(ds[i]); log_warn("info->creat dir...>%s<",ds[i]); }
        for(int i=0;i<vpkg_tool.n;i++)   vpkg_tool.v[i].install_statu=_func_aux.exists(vpkg_tool.v[i].symbol_excu);
        for(int i=0;i<vpkg_script.n;i++) vpkg_script.v[i].install_statu=_func_aux.exists(vpkg_script.v[i].local_path);
        unique_handle();
        return vpkg_retvalu;
    }

    const char *_vpkg_root_extra(void){
        const char*platform=vpkg_info.get(&vpkg_info,"platform");
        char*t;
        t=_func_aux.join(vpkg_root,platform);         _func_aux.setstr(&vpkg_root_system,t); free(t);
        t=_func_aux.join(vpkg_root_system,"tool");    _func_aux.setstr(&vpkg_root_tool,t);   free(t);
        t=_func_aux.join(vpkg_root_system,"script");  _func_aux.setstr(&vpkg_root_script,t); free(t);
        t=_func_aux.join(vpkg_root_system,"cache");   _func_aux.setstr(&vpkg_root_cache,t);  free(t);
        t=_func_aux.join(vpkg_root_cache,"extra_dir");_func_aux.setstr(&vpkg_root_extra,t);  free(t);
        return vpkg_retvalu;
    }

    const char *_install_script(void){
        for(int i=0;i<vpkg_script.n;i++){
            script_node*s=&vpkg_script.v[i];
            if(s->install_statu) continue;
            vpkg_script.write(&vpkg_script,s->name);
        }
        return vpkg_retvalu;
    }

    if(!_func_aux.exists(vpkg_conf_path)) log_warn("warn->config file miss...>%s<",vpkg_conf_path);
    _item_match();
    _vpkg_root_extra();
    _item_extra();
    _item_check();
    _install_script();
    return vpkg_retvalu;
}

/* =====================================================================
 * 02.命令解析: extra_command
 * ===================================================================== */
static const char *extra_command(int argc,char **argv){

    bool _check_basic_sftw_statu(void){
        bool ok=true;
        for(int i=0;i<vpkg_tool_basic.n;i++){
            tool_node*t=vpkg_tool.at(&vpkg_tool,vpkg_tool_basic.v[i]);
            if(!t||!t->install_statu){ ok=false; log_erro("erro->lack of basic sftw...>%s<",vpkg_tool_basic.v[i]); }
        }
        return ok;
    }
    void _get_cli_arg(const char**cmd_type,list*cmd_valu){
        *cmd_valu=list_new();
        if(argc==1){ *cmd_type=vpkg_retvalu; return; }
        *cmd_type=argv[1];
        for(int i=2;i<argc;i++) cmd_valu->append(cmd_valu,argv[i]);
    }
    bool _system_run_cmd(char*const cmd[]){
        int rc=_func_aux.run(cmd,NULL);
        if(rc!=0){
            strbuf j; sb_init(&j);
            for(int i=0;cmd[i];i++){ if(i) sb_add(&j," "); sb_add(&j,cmd[i]); }
            log_erro("erro->_system_run_cmd...%s",j.s); sb_free(&j);
        }
        return rc==0;
    }
    bool _file_download(const char*file_url,const char*out_dir){
        char*real_url=_func_aux.strdup(file_url);
        if(vpkg_info.getbool(&vpkg_info,"switch_proxy")){
            for(int i=0;i<vpkg_download_proxy.n;i++){
                const char*pre=vpkg_download_proxy.v[i].key;
                if(strstr(real_url,pre))
                    _func_aux.replace_in(&real_url,pre,_func_aux.kv_first(&vpkg_download_proxy,pre));
            }
        }
        const char*sel=vpkg_info.get(&vpkg_info,"switch_downTool");
        tool_node*aria2=vpkg_tool.at(&vpkg_tool,"aria2"), *wget=vpkg_tool.at(&vpkg_tool,"wget");
        char*cmd[8]={0}; int cn=0;
        strbuf dirarg; sb_init(&dirarg);
        if(aria2&&aria2->install_statu&&!strcmp(sel,"aria2")){
            sb_addf(&dirarg,"--dir=%s",out_dir);
            cmd[cn++]=aria2->symbol_excu; cmd[cn++]=real_url; cmd[cn++]=dirarg.s;
            cmd[cn++]=(char*)"--allow-overwrite=true"; cmd[cn++]=(char*)"--max-connection-per-server=16";
        }
        if(wget&&wget->install_statu&&!strcmp(sel,"wget")){
            cn=0;
            cmd[cn++]=wget->symbol_excu; cmd[cn++]=(char*)"-P"; cmd[cn++]=(char*)out_dir; cmd[cn++]=real_url;
        }
        cmd[cn]=NULL;
        if(!cn){ log_erro("erro->no download tool (aria2 or wget)..."); sb_free(&dirarg); free(real_url); return false; }
        strbuf j; sb_init(&j);
        for(int i=0;cmd[i];i++){ if(i) sb_add(&j," "); sb_add(&j,cmd[i]); }
        log_info("info->running command...\n\t%s",j.s); sb_free(&j);
        int rc=_func_aux.run(cmd,NULL);
        if(rc!=0) log_erro("erro->download failed (code=%d): %s",rc,file_url);
        sb_free(&dirarg); free(real_url);
        return rc==0;
    }
    bool _file_unzip(const char*file_path,const char*out_dir){
        tool_node*a7z=vpkg_tool.at(&vpkg_tool,"a7z");
        if(!a7z){ log_erro("erro->unzip failed, a7z missing..."); return false; }
        strbuf o; sb_init(&o); sb_addf(&o,"-o%s",out_dir);
        char*cmd[6]={a7z->symbol_excu,(char*)"x",(char*)file_path,o.s,(char*)"-y",NULL};
        log_info("info->running command...\n\t%s x %s %s -y",cmd[0],file_path,o.s);
        int rc=_func_aux.run(cmd,NULL);
        if(rc!=0) log_erro("erro->unzip failed (code=%d): %s",rc,file_path);
        sb_free(&o);
        return rc==0;
    }
    const char *_cmd_help(list*cmd_valu){
        (void)cmd_valu;
        log_warn("info->vpkg sftw info start!!!");
        vpkg_info.print(&vpkg_info);
        log_warn("info->vpkg usage...>vpkg [command] [argument]<");
        for(int i=0;i<vpkg_cmd.n;i++) log_info("\tsupport command: %s",vpkg_cmd.v[i]);
        log_warn("info->vpkg sftw info end!!!");
        return vpkg_retvalu;
    }
    const char *_cmd_list(list*cmd_valu){
        (void)cmd_valu;
        const char*dash="\t----------------------------------------";
        log_warn("info->list software install status!!!");
        log_info("%s",dash);
        log_info("\t%-15s->%-15s->%-10s","tool_name","install_status","website");
        log_info("%s",dash);
        for(int i=0;i<vpkg_tool.n;i++){
            tool_node*t=&vpkg_tool.v[i];
            if(t->install_statu) log_info("\t%-15s->%-15s->%-10s",t->name,"True",t->website);
            else                 log_erro("\t%-15s->%-15s->%-10s",t->name,"False",t->website);
        }
        log_info("\n");
        log_info("%s",dash);
        log_info("\t%-15s->%-15s->%-10s","script_name","install_status","website");
        log_info("%s",dash);
        for(int i=0;i<vpkg_script.n;i++){
            script_node*s=&vpkg_script.v[i];
            if(s->install_statu) log_info("\t%-15s->%-15s->%-10s",s->name,"True",s->website);
            else                 log_erro("\t%-15s->%-15s->%-10s",s->name,"False",s->website);
        }
        log_info("%s",dash);
        return vpkg_retvalu;
    }
    const char *_cmd_shell(list*cmd_valu){
        (void)cmd_valu;
        kv_map shell_var=kv_map_new();
        const char*path_key="PATH";
        char**base_env = vpkg_os_win ? _environ : environ;
        for(char**e=base_env;*e;e++){
            char*eq=strchr(*e,'='); if(!eq) continue;
            size_t kl=(size_t)(eq-*e);
            char*k=(char*)malloc(kl+1); memcpy(k,*e,kl); k[kl]=0;
            char*v=_func_aux.strdup(eq+1); _func_aux.slash(v);
            shell_var.append(&shell_var,k,v);
            bool ispath=(kl==4);
            if(ispath){ const char*pw="path"; for(int i=0;i<4;i++) if(tolower((unsigned char)k[i])!=pw[i]) ispath=false; }
            if(ispath) path_key=shell_var.v[shell_var.find(&shell_var,k)].key;
            free(k); free(v);
        }
        for(int i=0;i<vpkg_tool.n;i++){
            tool_node*t=&vpkg_tool.v[i];
            if(!t->install_statu) continue;
            for(int a=0;a<t->env_arg.n;a++){
                const char*key=t->env_arg.v[a].key;
                char*val=(char*)_func_aux.kv_join(&t->env_arg,key);
                const char*exist=NULL;
                for(int m=0;m<shell_var.n&&!exist;m++){
                    const char*ek=shell_var.v[m].key;
                    if(strlen(ek)!=strlen(key)) continue;
                    bool same=true;
                    for(size_t z=0;z<strlen(key);z++)
                        if(tolower((unsigned char)ek[z])!=tolower((unsigned char)key[z])){ same=false; break; }
                    if(same) exist=ek;
                }
                if(exist){
                    strbuf nv; sb_init(&nv);
                    sb_addf(&nv,"%s;%s",_func_aux.kv_first(&shell_var,exist),val);
                    shell_var.change(&shell_var,exist,nv.s); sb_free(&nv);
                } else shell_var.append(&shell_var,key,val);
                free(val);
            }
        }
        {
            if(shell_var.find(&shell_var,path_key)<0) shell_var.append(&shell_var,path_key,"");
            strbuf nv; sb_init(&nv);
            sb_addf(&nv,"%s;%s",_func_aux.kv_first(&shell_var,path_key),vpkg_root_script);
            shell_var.change(&shell_var,path_key,nv.s); sb_free(&nv);
        }
        if(vpkg_os_win){
            char**envp=(char**)malloc((size_t)(shell_var.n+1)*sizeof(char*));
            for(int i=0;i<shell_var.n;i++){
                strbuf it; sb_init(&it);
                sb_addf(&it,"%s=%s",shell_var.v[i].key,_func_aux.kv_first(&shell_var,shell_var.v[i].key));
                envp[i]=sb_take(&it);
            }
            envp[shell_var.n]=NULL;
            char*cmd[4]={(char*)"cmd",(char*)"/k",(char*)"title vpkg && prompt (vpkg) $P$G",NULL};
            _func_aux.run(cmd,envp);
            for(int i=0;i<shell_var.n;i++) free(envp[i]);
            free(envp); shell_var.free(&shell_var);
            exit(0);
        }
        shell_var.free(&shell_var);
        return vpkg_retvalu;
    }
    const char *_cmd_clean_cache(list*cmd_valu){
        (void)cmd_valu;
        log_warn("info->clean cache dir!!!");
        _func_aux.purge_trash(vpkg_root_cache);
        _func_aux.clean_dir(vpkg_root_cache);
        _func_aux.makedirs(vpkg_root_extra);
        log_info("info->clean_cache success...>%s<",vpkg_root_cache);
        return vpkg_retvalu;
    }
    const char *_cmd_clean_script(list*cmd_valu){
        (void)cmd_valu;
        log_warn("info->clean script dir!!!");
        _func_aux.purge_trash(vpkg_root_script);
        _func_aux.clean_dir(vpkg_root_script);
        for(int i=0;i<vpkg_script.n;i++){
            script_node*s=&vpkg_script.v[i];
            s->install_statu=false;
            vpkg_script.write(&vpkg_script,s->name);
        }
        log_info("info->clean_script success...>%s<",vpkg_root_script);
        return vpkg_retvalu;
    }
    const char *_cmd_clean(list*cmd_valu){
        (void)cmd_valu;
        log_warn("info->clean cache dir (strict mode)!!!");
        _func_aux.clean_strict(vpkg_root_cache);
        _func_aux.makedirs(vpkg_root_extra);
        log_info("info->clean success...>%s<",vpkg_root_cache);
        return vpkg_retvalu;
    }
    const char *_cmd_install(const char*tool_name){

        const char *_install_script(const char*script_name){
            return vpkg_script.write(&vpkg_script,script_name);
        }
        const char *_install_sftw(const char*tname){
            tool_node*t=vpkg_tool.at(&vpkg_tool,tname); if(!t) return vpkg_retvalu;
            const char*cache_dir=vpkg_root_cache;
            char*extra_dir=_func_aux.join(cache_dir,"extra_dir");

            _func_aux.purge_trash(cache_dir);
            if(!_func_aux.clean_dir(cache_dir)){
                log_erro("erro->abort install %s, cache not clean",tname);
                free(extra_dir); return vpkg_retvalu;
            }
            _func_aux.makedirs(extra_dir);
            list cache_init_file, tmpd;
            _func_aux.get_file_and_dir(cache_dir,&cache_init_file,&tmpd); tmpd.free(&tmpd);

            for(int a=0;a<t->install.n;a++){
                const char*install_dir=t->install.v[a].key;
                list*url_list=&t->install.v[a].valu;
                _func_aux.makedirs(install_dir);
                if(!_func_aux.clean_dir(install_dir)){
                    log_erro("erro->abort install %s, install dir not clean",tname);
                    cache_init_file.free(&cache_init_file); free(extra_dir);
                    return vpkg_retvalu;
                }
                for(int bb=0;bb<url_list->n;bb++){
                    if(!_file_download(url_list->v[bb],cache_dir)){
                        log_erro("erro->abort install %s, download failed",tname);
                        cache_init_file.free(&cache_init_file); free(extra_dir);
                        return vpkg_retvalu;
                    }
                }
                list cache_over_file, tmpd2, download_file_list;
                _func_aux.get_file_and_dir(cache_dir,&cache_over_file,&tmpd2); tmpd2.free(&tmpd2);
                _func_aux.get_differ_item(&cache_init_file,&cache_over_file,&download_file_list);
                list pack_file=list_new(), move_file=list_new();
                list*defext=vpkg_zip_ext.at(&vpkg_zip_ext,"default");
                for(int i=0;i<download_file_list.n;i++){
                    char*file=_func_aux.basename(download_file_list.v[i]);
                    bool ispack=false;
                    for(int e=0;e<defext->n;e++) if(_func_aux.endswith(file,defext->v[e])){ ispack=true; break; }
                    if(!ispack && _func_aux.is_volume(file)) ispack=true;
                    if(ispack) pack_file.append(&pack_file,download_file_list.v[i]);
                    else       move_file.append(&move_file,download_file_list.v[i]);
                    free(file);
                }
                list done=list_new();
                for(int i=0;i<pack_file.n;i++){
                    char*vf=_func_aux.volume_first(pack_file.v[i]);
                    char*target=vf?vf:_func_aux.strdup(pack_file.v[i]);
                    bool dup=false;
                    for(int k=0;k<done.n;k++) if(!strcmp(done.v[k],target)){ dup=true; break; }
                    if(dup){ free(target); continue; }
                    done.append(&done,target);
                    if(!_func_aux.exists(target)){
                        log_erro("erro->volume first part miss...>%s<",target);
                        free(target); continue;
                    }
                    if(!_func_aux.clean_dir(extra_dir)){
                        log_erro("erro->extra_dir not clean, skip unzip...>%s<",target);
                        free(target); continue;
                    }
                    _file_unzip(target,extra_dir);
                    char*unpack_dir=_func_aux.get_stop_dir(extra_dir);
                    _func_aux.copytree(unpack_dir,install_dir);
                    free(unpack_dir); free(target);
                }
                done.free(&done);
                for(int i=0;i<move_file.n;i++){
                    char*file=_func_aux.basename(move_file.v[i]);
                    char*nf=_func_aux.join(install_dir,file);
                    _func_aux.rename(move_file.v[i],nf);
                    free(nf); free(file);
                }
                pack_file.free(&pack_file); move_file.free(&move_file);
                download_file_list.free(&download_file_list); cache_over_file.free(&cache_over_file);
            }
            cache_init_file.free(&cache_init_file); free(extra_dir);
            return vpkg_retvalu;
        }
        const char *unique_handle(const char*tname){
            if(!strcmp(tname,"pixi")){
                log_info("info->install DLC(init home) for...>pixi<");
                tool_node*t=vpkg_tool.at(&vpkg_tool,"pixi");
                char*cmd[4]={t->symbol_excu,(char*)"init",t->local_path,NULL};
                _system_run_cmd(cmd);
                script_node*s=vpkg_script.append(&vpkg_script,"prefix");
                _func_aux.setstr(&s->platform,"x64-win");
                _func_aux.setstr(&s->version,"1.0");
                _func_aux.setstr(&s->website,"void");
                char*lp=_func_aux.join(vpkg_root_script,"prefix.bat");
                _func_aux.setstr(&s->local_path,lp); free(lp);
                strbuf c; sb_init(&c);
                sb_addf(&c,"@echo off\ncall %s shell --manifest-path %s/pixi.toml",t->symbol_excu,t->local_path);
                _func_aux.setstr(&s->content,c.s); sb_free(&c);
                s->install_statu=false;
                _install_script("prefix");
            }
            if(!strcmp(tname,"python")){
                log_info("info->install DLC(pip) for...>python<");
                tool_node*t=vpkg_tool.at(&vpkg_tool,tname);
                const char*path_install=t->install.n?t->install.v[0].key:"";
                char*file_pth=_func_aux.strdup(""), *file_pip=_func_aux.strdup(""), *file_py=_func_aux.strdup("");
                list fs, ds; _func_aux.get_file_and_dir(path_install,&fs,&ds); ds.free(&ds);
                for(int i=0;i<fs.n;i++){
                    if(_func_aux.endswith(fs.v[i],"._pth"))      _func_aux.setstr(&file_pth,fs.v[i]);
                    if(_func_aux.endswith(fs.v[i],"get-pip.py")) _func_aux.setstr(&file_pip,fs.v[i]);
                    if(_func_aux.endswith(fs.v[i],"python.exe")) _func_aux.setstr(&file_py,fs.v[i]);
                }
                fs.free(&fs);
                if(*file_pth){
                    char*txt=_func_aux.read(file_pth);
                    if(txt){ char*nc=_func_aux.replace(txt,"#import site","import site"); _func_aux.write(file_pth,nc); free(nc); free(txt); }
                }
                if(*file_pth&&*file_pip&&*file_py){ char*cmd[3]={file_py,file_pip,NULL}; _system_run_cmd(cmd); }
                free(file_pth); free(file_pip); free(file_py);
            }
            if(!strcmp(tname,"rust")){
                log_info("info->install DLC for...>rust<");
                tool_node*t=vpkg_tool.at(&vpkg_tool,"rust");
                const char*ru=_func_aux.kv_first(&t->env_arg,"rustup_home");
                const char*ca=_func_aux.kv_first(&t->env_arg,"cargo_home");
                if(vpkg_os_win){
                    if(*ru) _putenv_s("rustup_home",ru);
                    if(*ca) _putenv_s("cargo_home",ca);
                } else {
                    if(*ru) setenv("rustup_home",ru,1);
                    if(*ca) setenv("cargo_home",ca,1);
                }
                char*cmd[2]={t->symbol_excu,NULL};
                _system_run_cmd(cmd);
            }
            if(!strcmp(tname,"lua")){
                log_info("info->install DLC(luarocks config.lua) for...>lua<");
                const char*lua_ver="5.5.0";
                tool_node*t=vpkg_tool.at(&vpkg_tool,"lua");
                char*lua_root=t->local_path;
                char*lua_include=_func_aux.join(lua_root,"include");
                char*lua_excu_copy=_func_aux.join(lua_root,"lua.exe");
                if(!_func_aux.exists(lua_excu_copy)) _func_aux.copyfile(t->symbol_excu,lua_excu_copy);
                tool_node*mg=vpkg_tool.at(&vpkg_tool,"mingw-lite");
                if(!mg){
                    log_erro("erro->mingw-lite not found in repo, cannot configure luarocks!!!");
                    free(lua_include); free(lua_excu_copy); return vpkg_retvalu;
                }
                char*mingw_root=mg->local_path;
                bool mingw_statu=mg->install_statu;
                char*mingw_to_lua=_func_aux.join(lua_root,"mingw-lite");
                strbuf cfg; sb_init(&cfg);
                sb_addf(&cfg,"lua_version = \"%s\"\n",lua_ver);
                sb_add(&cfg,"rocks_trees = {\n");
                sb_addf(&cfg,"\t{name = \"user\",root = \"%s\",},\n",lua_root);
                sb_add(&cfg,"}\n");
                sb_add(&cfg,"variables = {\n");
                sb_addf(&cfg,"\tCC = \"%s/bin/gcc.exe\",\n",mingw_to_lua);
                sb_addf(&cfg,"\tCXX = \"%s/bin/g++.exe\",\n",mingw_to_lua);
                sb_addf(&cfg,"\tLD = \"%s/bin/gcc.exe\",\n",mingw_to_lua);
                sb_addf(&cfg,"\tAR = \"%s/bin/ar.exe\",\n",mingw_to_lua);
                sb_addf(&cfg,"\tLUA = \"%s\",\n",lua_excu_copy);
                sb_addf(&cfg,"\tLUA_BINDIR = \"%s\",\n",lua_root);
                sb_addf(&cfg,"\tLUA_INCDIR = \"%s\",\n",lua_include);
                sb_addf(&cfg,"\tLUA_LIBDIR = \"%s\",\n",lua_root);
                sb_addf(&cfg,"\tLUA_VERSION = \"%s\",\n",lua_ver);
                sb_add(&cfg,"\tLINKFLAGS = \"-shared\",\n}");
                script_node*s=vpkg_script.append(&vpkg_script,"luarocks_config");
                _func_aux.setstr(&s->platform,"x64-win");
                _func_aux.setstr(&s->version,"v1.0");
                _func_aux.setstr(&s->website,"void");
                char*lp=_func_aux.join(lua_root,"config.lua");
                _func_aux.setstr(&s->local_path,lp); free(lp);
                _func_aux.setstr(&s->content,cfg.s); sb_free(&cfg);
                s->install_statu=false;
                _install_script("luarocks_config");
                if(!mingw_statu){
                    _install_sftw("mingw-lite");
                    mg=vpkg_tool.at(&vpkg_tool,"mingw-lite");
                    if(mg&&_func_aux.exists(mg->local_path)&&!_func_aux.exists(mingw_to_lua))
                        _func_aux.rename(mg->local_path,mingw_to_lua);
                } else if(_func_aux.exists(mingw_root)&&!_func_aux.exists(mingw_to_lua)){
                    _func_aux.copytree(mingw_root,mingw_to_lua);
                }
                free(lua_include); free(lua_excu_copy); free(mingw_to_lua);
            }
            if(!strcmp(tname,"vcpkg")){
                log_info("info->install DLC(vcpkg.exe) for...>vcpkg<");
                tool_node*t=vpkg_tool.at(&vpkg_tool,"vcpkg");
                char*bat=_func_aux.join(t->local_path,"bootstrap-vcpkg.bat");
                char*cmd[4];
                if(vpkg_os_win){ cmd[0]=(char*)"cmd"; cmd[1]=(char*)"/c"; cmd[2]=bat; cmd[3]=NULL; }
                else { cmd[0]=bat; cmd[1]=NULL; }
                _system_run_cmd(cmd); free(bat);
            }
            if(!strcmp(tname,"msvc_kit")){
                log_info("info->install DLC(msvc_kit) for...>msvc_kit<");
                tool_node*t=vpkg_tool.at(&vpkg_tool,"msvc_kit");
                char*cp=_func_aux.join(t->local_path,"msvc_kit.exe");
                if(!_func_aux.exists(cp)) _func_aux.copyfile(t->symbol_excu,cp);
                char*cmd[8]={cp,(char*)"bundle",(char*)"--accept-license",
                             (char*)"--arch",(char*)"x64",(char*)"--output",t->local_path,NULL};
                _system_run_cmd(cmd); free(cp);
            }
            if(!strcmp(tname,"msvc_delphier")||!strcmp(tname,"msvc_chnlm")){
                log_info("info->install DLC(msvc_kit) for...>%s<",tname);
                tool_node*t=vpkg_tool.at(&vpkg_tool,tname);
                char*cp=_func_aux.join(t->local_path,"msvc_env.bat");
                if(!_func_aux.exists(cp)) _func_aux.copyfile(t->symbol_excu,cp);
                free(cp);
            }
            return vpkg_retvalu;
        }
        const char *_run(const char*tname){
            log_info("info->cheak the repo for aim sftw...");
            if(!tname||!*tname||!strcmp(tname,vpkg_retvalu)){
                log_erro("erro->command \"install\" argu is empty..."); return vpkg_retvalu;
            }
            tool_node*t=vpkg_tool.at(&vpkg_tool,tname);
            if(!t){ log_erro("erro->platform...>%s<...the repo not contain...>%s<",
                             vpkg_info.get(&vpkg_info,"platform"),tname); return vpkg_retvalu; }
            log_info("info->check the basic sftw...");
            if(!_check_basic_sftw_statu()){
                strbuf j; sb_init(&j); sb_add(&j,"[");
                for(int i=0;i<vpkg_tool_basic.n;i++){ if(i) sb_add(&j,", "); sb_add(&j,vpkg_tool_basic.v[i]); }
                sb_add(&j,"]");
                log_erro("erro->lack of basic sftw...>%s<",j.s); sb_free(&j);
                return vpkg_retvalu;
            }
            if(t->install_statu){ log_info("info->the sftw >%s< already install!!!",tname); return vpkg_retvalu; }
            _install_sftw(tname);
            unique_handle(tname);
            t=vpkg_tool.at(&vpkg_tool,tname);
            if(!t||!_func_aux.exists(t->symbol_excu)){ log_erro("erro->install faild...>%s<",tname); return vpkg_retvalu; }
            if(!strcmp(tname,"pixi")){
                script_node*ps=vpkg_script.at(&vpkg_script,"prefix");
                if(!ps||!_func_aux.exists(ps->local_path)){
                    log_erro("erro->install faild(prefix script)...>%s<",tname); return vpkg_retvalu;
                }
                ps->install_statu=true;
            }
            t->install_statu=true;
            log_info("info->install success...>%s<",tname);
            return vpkg_retvalu;
        }
        _run(tool_name);
        return vpkg_retvalu;
    }
    const char *_cmd_remove(const char*tool_name){
        const char *unique_handle(const char*tname){
            if(!strcmp(tname,"pixi")){
                script_node*s=vpkg_script.at(&vpkg_script,"prefix");
                if(s){
                    if(_func_aux.exists(s->local_path)) _func_aux.remove(s->local_path);
                    s->install_statu=false;
                }
            }
            return vpkg_retvalu;
        }
        if(_func_aux.list_has(&vpkg_tool_basic,tool_name)){
            log_erro("erro->can not remove the basic sftw...>%s<",tool_name); return vpkg_retvalu;
        }
        tool_node*t=vpkg_tool.at(&vpkg_tool,tool_name);
        if(!t){ log_erro("erro->repo not exist...>%s<",tool_name); return vpkg_retvalu; }
        if(!t->install_statu){ log_erro("erro->not install the sftw...>%s<",tool_name); return vpkg_retvalu; }
        char*install_path=_func_aux.strdup(t->local_path);
        char*father=_func_aux.dirname(install_path);
        _func_aux.rmtree(install_path);
        if(_func_aux.exists(father)){
            list nm=list_new(); _func_aux.listdir(father,&nm);
            if(nm.n==0) _func_aux.rmtree(father);
            nm.free(&nm);
        }
        unique_handle(tool_name);
        t=vpkg_tool.at(&vpkg_tool,tool_name);
        if(t) t->install_statu=false;
        log_warn("warn->success remove sftw...>%s<",tool_name);
        free(install_path); free(father);
        return vpkg_retvalu;
    }
    bool _cmd_excu(list*cmd_valu){
        if(!cmd_valu->n){ log_erro("erro->command \"excu\" argument is empty..."); return false; }
        const char*tool_name=cmd_valu->v[0];
        char**cmd=(char**)malloc((size_t)(cmd_valu->n+4)*sizeof(char*));
        int cn=0;
        tool_node*t=vpkg_tool.at(&vpkg_tool,tool_name);
        script_node*s=vpkg_script.at(&vpkg_script,tool_name);
        if(t){
            cmd[cn++]=t->symbol_excu;
            for(int i=1;i<cmd_valu->n;i++) cmd[cn++]=cmd_valu->v[i];
        } else if(s){
            if(vpkg_os_win){ cmd[cn++]=(char*)"cmd"; cmd[cn++]=(char*)"/k"; }
            else cmd[cn++]=(char*)"sh";
            cmd[cn++]=s->local_path;
            for(int i=1;i<cmd_valu->n;i++) cmd[cn++]=cmd_valu->v[i];
        } else {
            log_erro("erro->platform...>%s<...repo not exist...>%s<",
                     vpkg_info.get(&vpkg_info,"platform"),tool_name);
            free(cmd); return false;
        }
        cmd[cn]=NULL;
        strbuf j; sb_init(&j);
        for(int i=0;cmd[i];i++){ if(i) sb_add(&j," "); sb_add(&j,cmd[i]); }
        log_info("info->running command...\n\t%s",j.s); sb_free(&j);
        int rc=_func_aux.run(cmd,NULL);
        if(rc!=0) log_erro("erro->running command...erro exit!!!");
        free(cmd);
        return rc==0;
    }
    const char *_cmd_gen_conf(list*cmd_valu){
        (void)cmd_valu;
        char*out=_func_aux.join(vpkg_root,"tmp.cnf");
        _func_aux.write(out,vpkg_conf_default);
        log_warn("warn->export conf to...>%s<",out);
        free(out);
        return vpkg_retvalu;
    }

    const char*cmd_type; list cmd_valu;
    _get_cli_arg(&cmd_type,&cmd_valu);
    {
        strbuf j; sb_init(&j); sb_add(&j,"[");
        for(int i=0;i<cmd_valu.n;i++){ if(i) sb_add(&j,", "); sb_addf(&j,"'%s'",cmd_valu.v[i]); }
        sb_add(&j,"]");
        log_warn("warn->func extra_command: %s...%s",cmd_type,j.s); sb_free(&j);
    }
    if(!_func_aux.list_has(&vpkg_cmd,cmd_type)){
        log_erro("erro->vpkg not support command...>%s<",cmd_type);
        cmd_valu.free(&cmd_valu); return vpkg_retvalu;
    }
    const char*first=cmd_valu.n?cmd_valu.v[0]:vpkg_retvalu;
    if(!strcmp(cmd_type,"help"))         _cmd_help(&cmd_valu);
    if(!strcmp(cmd_type,"list"))         _cmd_list(&cmd_valu);
    if(!strcmp(cmd_type,"install"))      _cmd_install(first);
    if(!strcmp(cmd_type,"remove"))       _cmd_remove(first);
    if(!strcmp(cmd_type,"shell"))        _cmd_shell(&cmd_valu);
    if(!strcmp(cmd_type,"excu"))         _cmd_excu(&cmd_valu);
    if(!strcmp(cmd_type,"gen_conf"))     _cmd_gen_conf(&cmd_valu);
    if(!strcmp(cmd_type,"clean_cache"))  _cmd_clean_cache(&cmd_valu);
    if(!strcmp(cmd_type,"clean_script")) _cmd_clean_script(&cmd_valu);
    if(!strcmp(cmd_type,"clean"))        _cmd_clean(&cmd_valu);
    cmd_valu.free(&cmd_valu);
    return vpkg_retvalu;
}

/* =====================================================================
 * main
 * ===================================================================== */
int main(int argc,char **argv){
    init_program();
    log_info("info->vpkg local_path...>%s<",vpkg_root);
    log_info("info->vpkg config_file path...>%s<",vpkg_conf_path);
    log_info("info->vpkg config_file exist...>%s<",_func_aux.exists(vpkg_conf_path)?"True":"False");
    extra_config();
    // log_info("info->vpkg_info:");
    // vpkg_info.print(&vpkg_info);
    extra_command(argc,argv);
    return 0;
}