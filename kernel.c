typedef unsigned char u8; typedef unsigned short u16; typedef unsigned int u32;
void kmain(void);
__attribute__((section(".start"),naked)) void _start(void){
 __asm__("mov $0x10,%eax; mov %eax,%ds; mov %eax,%es; mov %eax,%ss; mov $0x90000,%esp; cld; mov $__bss,%edi; mov $__end,%ecx; sub %edi,%ecx; xor %eax,%eax; rep stosb; call kmain; 1: hlt; jmp 1b");
}
static void outb(u16 p,u8 v){__asm__ volatile("outb %0,%1"::"a"(v),"Nd"(p));}
static u8 inb(u16 p){u8 v;__asm__ volatile("inb %1,%0":"=a"(v):"Nd"(p));return v;}
static void outw(u16 p,u16 v){__asm__ volatile("outw %0,%1"::"a"(v),"Nd"(p));}
void *memset(void*d,int c,u32 n){u8*p=d;while(n--)*p++=c;return d;}
void *memcpy(void*d,const void*s,u32 n){u8*p=d;const u8*q=s;while(n--)*p++=*q++;return d;}
static int len(const char*s){int n=0;while(s[n])n++;return n;}
static int eq(const char*a,const char*b){while(*a&&*a==*b){a++;b++;}return *a==*b;}
static void scpy(char*d,const char*s,int max){int i=0;for(;s[i]&&i<max-1;i++)d[i]=s[i];d[i]=0;}

/* ---------- tela e serial ---------- */
#define VGA ((volatile u16*)0xb8000)
static int cur,serial;
static char *cap; static int caplen,capmax;
static void cursor(void){outb(0x3d4,14);outb(0x3d5,cur>>8);outb(0x3d4,15);outb(0x3d5,cur);}
static void cls(void){for(int i=0;i<2000;i++)VGA[i]=0x0720;cur=0;cursor();}
static void sput(char c){if(!serial)return;for(int i=0;i<100000&&(inb(0x3fd)&0x20)==0;i++);outb(0x3f8,c);}
static void putc_(char c){
 if(cap){if(caplen<capmax)cap[caplen++]=c;return;}
 if(c=='\n'){cur+=80-cur%80;sput('\r');sput('\n');}
 else if(c=='\b'){if(cur)VGA[--cur]=0x0720;sput('\b');sput(' ');sput('\b');}
 else{VGA[cur++]=0x0700|(u8)c;sput(c);}
 if(cur>=2000){for(int i=0;i<1920;i++)VGA[i]=VGA[i+80];for(int i=1920;i<2000;i++)VGA[i]=0x0720;cur-=80;}
 cursor();
}
static void puts_(const char*s){while(*s)putc_(*s++);}
static void num(int n){u32 u=n;if(n<0){putc_('-');u=-u;}char b[12];int i=0;do{b[i++]='0'+u%10;u/=10;}while(u);while(i)putc_(b[--i]);}

/* ---------- teclado (US e ABNT2 basico) ---------- */
static const char low[58]="\0\0331234567890-=\b\tqwertyuiop[]\n\0asdfghjkl;'`\0\\zxcvbnm,./\0*\0 ";
static const char up[58]="\0\033!@#$%^&*()_+\b\tQWERTYUIOP{}\n\0ASDFGHJKL:\"~\0|ZXCVBNM<>?\0*\0 ";
static int shift,abnt;
static char getc_(void){
 for(;;){
  if(serial&&(inb(0x3fd)&1)){char c=inb(0x3f8);if(c=='\r')c='\n';if(c==127)c='\b';return c;}
  if(!(inb(0x64)&1))continue;
  u8 s=inb(0x60);
  if(s==0x2a||s==0x36){shift=1;continue;}
  if(s==0xaa||s==0xb6){shift=0;continue;}
  if(abnt&&s==0x1b)return shift?'{':'[';
  if(abnt&&s==0x2b)return shift?'?':']';
  if(abnt&&s==0x29)return shift?'"':'\'';
  if(abnt&&s==0x73)return shift?'/':'/';
  if(abnt&&s==0x56)return shift?'|':'\\';
  if(abnt&&s==0x35)return shift?';':';';
  if(s<58){char c=shift?up[s]:low[s];if(c)return c;}
 }
}
static void readline(char*b,int max){
 int n=0;
 for(;;){char c=getc_();
  if(c=='\n'){putc_('\n');break;}
  if(c=='\b'){if(n){n--;putc_('\b');}}
  else if(c>=32&&n<max-1){b[n++]=c;putc_(c);}
 }
 b[n]=0;
}

/* ---------- disquete (FDC + DMA 2) ---------- */
#define DMABUF ((u8*)0x8000)
static int fwait(u8 want){for(int i=0;i<3000000;i++)if((inb(0x3f4)&0xc0)==want)return 1;return 0;}
static int fsend(u8 v){if(!fwait(0x80))return 0;outb(0x3f5,v);return 1;}
static int frecv(void){if(!fwait(0xc0))return -1;return inb(0x3f5);}
static void delay(int n){while(n--)outb(0x80,0);}
static int fseek_(int cyl,int head){
 if(cyl){fsend(0x0f);fsend(head<<2);fsend(cyl);} else {fsend(0x07);fsend(0);}
 for(int i=0;i<100000;i++){delay(100);fsend(0x08);int st=frecv();if(st==0x80)continue;int c=frecv();if(st&0x20)return c==cyl;}
 return 0;
}
static void finit(void){
 outb(0x3f2,0);delay(100);outb(0x3f2,0x1c);delay(300000);
 for(int i=0;i<4;i++){fsend(0x08);frecv();frecv();}
 outb(0x3f7,0);fsend(0x03);fsend(0xdf);fsend(0x02);
}
static int sector(int lba,int wr){
 int c=lba/36,h=(lba/18)%2,s=lba%18+1;
 for(int t=0;t<3;t++){
  if(!fseek_(c,h)){finit();continue;}
  outb(0x0a,6);outb(0x0c,0);outb(0x04,0x00);outb(0x04,0x80);outb(0x81,0);
  outb(0x0c,0);outb(0x05,0xff);outb(0x05,0x01);outb(0x0b,wr?0x4a:0x46);outb(0x0a,2);
  fsend(wr?0xc5:0xe6);fsend(h<<2);fsend(c);fsend(h);fsend(s);fsend(2);fsend(18);fsend(0x1b);fsend(0xff);
  int r[7];for(int i=0;i<7;i++)r[i]=frecv();
  if(r[0]>=0&&!(r[0]&0xc0))return 1;
  finit();
 }
 return 0;
}

/* ---------- sistema de arquivos ---------- */
#define NF 48
#define FSZ 2000
#define FSLBA 1440
struct file{char name[40];int used,dir,size;char data[FSZ];};
static struct{u32 magic;struct file f[NF];}fs;
#define FSSEC ((sizeof(fs)+511)/512)
static char cwd[40]="/";
static int disk(int wr){
 finit();int ok=1;u8*p=(u8*)&fs;
 for(u32 i=0;i<FSSEC&&ok;i++){
  u32 off=i*512,n=sizeof(fs)-off;if(n>512)n=512;
  if(wr){memset(DMABUF,0,512);memcpy(DMABUF,p+off,n);ok=sector(FSLBA+i,1);}
  else{ok=sector(FSLBA+i,0);if(ok)memcpy(p+off,DMABUF,n);if(ok&&i==0&&fs.magic!=0x41525431)break;}
 }
 outb(0x3f2,0x0c);return ok;
}
static int path(const char*in,char*out){
 char t[128];int n=0;
 if(in[0]!='/'){scpy(t,cwd,40);n=len(t);}
 out[0]='/';int o=1;
 for(int pass=0;pass<2;pass++){
  const char*p=pass?in:t;if(!pass&&!n)continue;
  while(*p){
   while(*p=='/')p++;
   int l=0;while(p[l]&&p[l]!='/')l++;
   if(!l)break;
   if(l==2&&p[0]=='.'&&p[1]=='.'){while(o>1&&out[o-1]!='/')o--;if(o>1)o--;}
   else if(!(l==1&&p[0]=='.')){if(o+l+2>40)return 0;if(o>1)out[o++]='/';memcpy(out+o,p,l);o+=l;}
   p+=l;
  }
 }
 out[o]=0;return 1;
}
static struct file*find(const char*abs){for(int i=0;i<NF;i++)if(fs.f[i].used&&eq(fs.f[i].name,abs))return &fs.f[i];return 0;}
static int isdir(const char*a){struct file*f=find(a);return eq(a,"/")||(f&&f->dir);}
static const char*child(const char*dir,const char*name){
 int l=len(dir);if(l==1)l=0;
 for(int i=0;i<l;i++)if(name[i]!=dir[i])return 0;
 if(name[l]!='/'||!name[l+1])return 0;
 return name+l+1;
}
static struct file*create(const char*abs,int dir){
 struct file*f=find(abs);if(f)return f->dir==dir?f:0;
 char par[40];scpy(par,abs,40);int i=len(par)-1;while(i>0&&par[i]!='/')i--;par[i?i:1]=0;
 if(!isdir(par)||eq(abs,"/"))return 0;
 for(i=0;i<NF;i++)if(!fs.f[i].used){f=&fs.f[i];memset(f,0,sizeof*f);f->used=1;f->dir=dir;scpy(f->name,abs,40);return f;}
 return 0;
}
static struct file*get(const char*arg){char a[40];if(!path(arg,a))return 0;struct file*f=find(a);return f&&!f->dir?f:0;}

/* ---------- pacotes ---------- */
struct api{void(*puts)(const char*);void(*putc)(char);void(*readline)(char*,int);void(*num)(int);};
static const struct api API={puts_,putc_,readline,num};
struct ent{char name[16];u32 lba,size;};
static u8 idx[512],pbuf[FSZ+512];
static void pkg(const char*op,const char*nome){
 char p[40]="/bin/";
 if(nome[0]&&len(nome)<16)scpy(p+5,nome,16);
 if(eq(op,"remove")){struct file*f=p[5]?find(p):0;if(f&&!f->dir){f->used=0;puts_("removido (use sync)\n");}else puts_("pacote nao instalado\n");return;}
 if(!eq(op,"list")&&!(eq(op,"install")&&p[5])){puts_("uso: pkg list | pkg install NOME | pkg remove NOME\n");return;}
 finit();
 if(!sector(0,0)||DMABUF[0]!='A'||DMABUF[1]!='P'||DMABUF[2]!='K'||DMABUF[3]!='G'){puts_("coloque o disquete de pacotes e repita\n");outb(0x3f2,0x0c);return;}
 memcpy(idx,DMABUF,512);
 struct ent*e=(struct ent*)(idx+8);u32 n=*(u32*)(idx+4);int achou=0;
 for(u32 i=0;i<n&&i<20;i++){
  if(eq(op,"list")){puts_(e[i].name);putc_('\n');achou=1;continue;}
  if(!eq(e[i].name,nome)||e[i].size>FSZ)continue;
  achou=1;int ok=1;
  for(u32 o=0;o<e[i].size&&ok;o+=512){ok=sector(e[i].lba+o/512,0);if(ok)memcpy(pbuf+o,DMABUF,512);}
  create("/bin",1);struct file*f=ok?create(p,0):0;
  if(f){memcpy(f->data,pbuf,e[i].size);f->size=e[i].size;puts_("instalado. recoloque o disquete do artOS e use sync\n");}
  else puts_("falha ao instalar\n");
 }
 if(!achou)puts_("pacote nao encontrado\n");
 outb(0x3f2,0x0c);
}
static void run(char*line,int boot);
static int depth;
static int exec_(const char*nome,int boot){
 char p[40]="/bin/";if(len(nome)>15)return 0;scpy(p+5,nome,16);
 struct file*f=find(p);if(!f||f->dir)return 0;
 if(cap||depth>2){puts_("pacotes nao aceitam > nem tanta recursao\n");return 1;}
 if(f->size>4&&f->data[0]=='A'&&f->data[1]=='P'&&f->data[2]=='P'&&f->data[3]=='1'){
  memset((void*)0x60000,0,4096);memcpy((void*)0x60000,f->data+4,f->size-4);
  ((void(*)(const struct api*))0x60000)(&API);return 1;}
 char t[FSZ+1];int size=f->size;memcpy(t,f->data,size);t[size]=0;
 depth++;
 for(int i=0,s=0;i<=size;i++)if(i==size||t[i]=='\n'){t[i]=0;if(i>s){char l[128];scpy(l,t+s,128);run(l,boot);}s=i+1;}
 depth--;return 1;
}

/* ---------- relogio ---------- */
static int cmos(int r){outb(0x70,r);return inb(0x71);}
static int bcd(int r){int v=cmos(r);return (cmos(11)&4)?v:(v>>4)*10+(v&15);}
static int now(void){while(cmos(10)&0x80);return bcd(4)*3600+bcd(2)*60+bcd(0);}
static void two(int v){putc_('0'+v/10%10);putc_('0'+v%10);}

/* ---------- calculadora ---------- */
static const char*ex;static int err;
static int expr(void);
static int atom(void){
 while(*ex==' ')ex++;
 if(*ex=='-'){ex++;return -atom();}
 if(*ex=='('){ex++;int v=expr();if(*ex==')')ex++;else err=1;return v;}
 if(*ex<'0'||*ex>'9'){err=1;return 0;}
 u32 v=0;while(*ex>='0'&&*ex<='9')v=v*10+*ex++-'0';return v;
}
static int term(void){int v=atom();for(;;){while(*ex==' ')ex++;char o=*ex;if(o!='*'&&o!='/'&&o!='%')return v;ex++;int b=atom();
 if(o=='*')v*=b;else if(!b||(b==-1&&v==(int)0x80000000))err=1;else v=o=='/'?v/b:v%b;}}
static int expr(void){int v=term();while(*ex=='+'||*ex=='-'){char o=*ex++;int b=term();v=o=='+'?v+b:v-b;}return v;}

#include "cc.h"

/* ---------- comandos ---------- */
static const char*help=
"ls cd pwd mkdir     arquivos e pastas\n"
"cat touch rm cp mv  manipular arquivos\n"
"edit ARQ            editor (linha com . sozinho salva)\n"
"grep TXT ARQ        buscar texto\n"
"head wc ARQ         inicio / contagem\n"
"echo TXT > ARQ      gravar (> > acrescenta)\n"
"calc 2*(3+4)        calculadora inteira\n"
"cc                  abre o guia do compilador C\n"
"cc ARQ.c            compila e roda (ESC para laco)\n"
"date uptime free df uname clear\n"
"kbd abnt|us         layout do teclado\n"
"sync                SALVA no disquete\n"
"pkg list|install|remove  pacotes\n"
"reboot halt\n";

static void editor(struct file*f){
 puts_("-- . salva | :l lista | :3 texto troca a linha 3 | :d3 apaga | :limpar --\n");
 int list=1;
 for(;;){
  if(list){int ln=1;for(int i=0;i<f->size;ln++){num(ln);puts_("| ");while(i<f->size&&f->data[i]!='\n')putc_(f->data[i++]);i++;putc_('\n');}list=0;}
  char l[128];readline(l,128);
  if(eq(l,"."))break;
  if(eq(l,":limpar")){f->size=0;continue;}
  if(eq(l,":l")){list=1;continue;}
  int at=f->size,old=0;const char*t=l;
  if(l[0]==':'){
   int del=l[1]=='d',i=1+del,v=0;while(l[i]>='0'&&l[i]<='9')v=v*10+l[i++]-'0';
   int s=0;for(int k=1;k<v&&s<f->size;s++)if(f->data[s]=='\n')k++;
   if(v<1||s>=f->size){puts_("linha nao existe\n");continue;}
   int e=s;while(e<f->size&&f->data[e]!='\n')e++;if(e<f->size)e++;
   at=s;old=e-s;t=del?0:l+i+(l[i]==' ');
  }
  int k=t?len(t)+1:0;
  if(f->size-old+k>FSZ){puts_("arquivo cheio\n");continue;}
  static char tail[FSZ];int rest=f->size-at-old;memcpy(tail,f->data+at+old,rest);
  if(k){memcpy(f->data+at,t,k-1);f->data[at+k-1]='\n';}
  memcpy(f->data+at+k,tail,rest);f->size=at+k+rest;
 }
}
static void run(char*line,int boot){
 char raw[128];scpy(raw,line,128);
 char*redir=0;int append=0;
 for(char*p=line;*p;p++)if(*p=='>' ){*p=0;redir=p+1;if(p[1]=='>'){append=1;redir++;}break;}
 char*a[4]={"" ,"","",""};int n=0;char*p=line;char rest[128]="";
 while(*p&&n<4){while(*p==' ')*p++=0;if(!*p)break;if(n==1)scpy(rest,p,128);a[n++]=p;while(*p&&*p!=' ')p++;}
 if(!n&&!redir)return;
 static char out[FSZ];if(redir){caplen=0;capmax=FSZ;}
 char dst[40]="";
 if(redir){while(*redir==' ')redir++;int l=len(redir);while(l&&redir[l-1]==' ')redir[--l]=0;
  if(!l||!path(redir,dst)||isdir(dst)){puts_("destino invalido\n");return;}cap=out;}
 char*c=a[0],x[40],y[40];struct file*f;
 int okx=path(n>1?a[1]:".",x);
 if(eq(c,"help"))puts_(help);
 else if(eq(c,"pkg"))pkg(a[1],a[2]);
 else if(eq(c,"clear"))cls();
 else if(eq(c,"echo")){int l=len(rest);while(l&&rest[l-1]==' ')rest[--l]=0;puts_(rest);putc_('\n');}
 else if(eq(c,"pwd")){puts_(cwd);putc_('\n');}
 else if(eq(c,"cd")){if(n<2)scpy(cwd,"/",40);else if(okx&&isdir(x))scpy(cwd,x,40);else puts_("cd: pasta nao existe\n");}
 else if(eq(c,"ls")){
  if(!okx||!isdir(x))puts_("ls: pasta nao existe\n");
  else for(int i=0;i<NF;i++)if(fs.f[i].used){const char*s=child(x,fs.f[i].name);if(!s)continue;int deep=0;for(const char*q=s;*q;q++)if(*q=='/')deep=1;
   if(deep)continue;puts_(s);if(fs.f[i].dir)putc_('/');else{puts_("  ");num(fs.f[i].size);}putc_('\n');}}
 else if(eq(c,"mkdir")){if(n<2||!okx||find(x)||!create(x,1))puts_("mkdir: falhou\n");}
 else if(eq(c,"touch")){if(n<2||!okx||!create(x,0))puts_("touch: falhou\n");}
 else if(eq(c,"rm")){f=n>1&&okx?find(x):0;int cheio=0;
  if(f&&f->dir)for(int i=0;i<NF;i++)if(fs.f[i].used&&child(x,fs.f[i].name))cheio=1;
  if(!f||cheio||eq(x,cwd))puts_("rm: nao existe, pasta em uso ou nao vazia\n");else f->used=0;}
 else if(eq(c,"cp")||eq(c,"mv")){f=n>2?get(a[1]):0;struct file*d=0;
  if(f&&path(a[2],y)){if(isdir(y)){const char*b=x+len(x);while(b>x&&b[-1]!='/')b--;int l=len(y);
     if(l+len(b)+2<=40){if(l>1)y[l++]='/';scpy(y+l,b,40-l);}}
   d=create(y,0);}
  if(!d)puts_("cp/mv: falhou\n");else if(d!=f){memcpy(d->data,f->data,FSZ);d->size=f->size;if(c[0]=='m')f->used=0;}}
 else if(eq(c,"cat")){if((f=get(a[1])))for(int i=0;i<f->size;i++)putc_(f->data[i]);else puts_("cat: arquivo nao existe\n");}
 else if(eq(c,"head")){if((f=get(a[1]))){int l=0;for(int i=0;i<f->size&&l<10;i++){putc_(f->data[i]);l+=f->data[i]=='\n';}}else puts_("head: arquivo nao existe\n");}
 else if(eq(c,"wc")){if((f=get(a[1]))){int l=0,w=0,in=0;for(int i=0;i<f->size;i++){char k=f->data[i];l+=k=='\n';if(k==' '||k=='\n')in=0;else if(!in){in=1;w++;}}
   num(l);puts_(" linhas ");num(w);puts_(" palavras ");num(f->size);puts_(" bytes\n");}else puts_("wc: arquivo nao existe\n");}
 else if(eq(c,"grep")){f=n>2?get(a[2]):0;if(!f)puts_("uso: grep TEXTO ARQ\n");else{int s=0,m=len(a[1]);
   for(int i=0;i<=f->size;i++)if(i==f->size||f->data[i]=='\n'){for(int j=s;j+m<=i;j++){int k=0;while(k<m&&f->data[j+k]==a[1][k])k++;
       if(k==m){for(int q=s;q<i;q++)putc_(f->data[q]);putc_('\n');break;}}s=i+1;}}}
 else if(eq(c,"edit")){if(n<2||!okx||!(f=create(x,0)))puts_("edit: falhou\n");else editor(f);}
 else if(eq(c,"cc")){
  if(n<2)puts_("mini C do artOS\n 1) edit prog.c   2) escreva e termine com .   3) cc prog.c\n"
   "tem: int, vetores, funcoes, if, while, for, break, continue, return\n"
   "     printf (%d %c), puts, putchar, getchar, readint\n"
   "nao tem: ponteiros, struct, float, bibliotecas\n"
   "exemplo pronto: cc /home/ola.c\n");
  else if(!(f=get(a[1])))puts_("cc: arquivo nao existe\n");
  else if(cap)puts_("cc nao aceita >\n");
  else{static char src[FSZ+1];memcpy(src,f->data,f->size);src[f->size]=0;cc_run(src);}}
 else if(eq(c,"calc")){char e[128];scpy(e,raw+4,128);ex=e;err=0;int v=expr();while(*ex==' ')ex++;if(err||*ex)puts_("calc: expressao invalida");else num(v);putc_('\n');}
 else if(eq(c,"date")){while(cmos(10)&0x80);two(bcd(7));putc_('/');two(bcd(8));puts_(" /20");two(bcd(9));putc_(' ');two(bcd(4));putc_(':');two(bcd(2));putc_(':');two(bcd(0));putc_('\n');}
 else if(eq(c,"uptime")){int s=(now()-boot+86400)%86400;num(s/60);puts_(" min ");num(s%60);puts_(" s\n");}
 else if(eq(c,"free")){int kb=cmos(0x17)|cmos(0x18)<<8;num(kb+1024);puts_(" KB de RAM detectados (max. 64 MB)\n");}
 else if(eq(c,"df")){int u=0;for(int i=0;i<NF;i++)u+=fs.f[i].used;num(u);putc_('/');num(NF);puts_(" entradas usadas, 2000 bytes por arquivo\n");}
 else if(eq(c,"uname"))puts_("artOS 0.1 i386\n");
 else if(eq(c,"kbd")){if(eq(a[1],"abnt"))abnt=1;else if(eq(a[1],"us"))abnt=0;else puts_("uso: kbd abnt|us\n");}
 else if(eq(c,"sync")){finit();if(sector(0,0)&&DMABUF[0]=='A'&&DMABUF[1]=='P'&&DMABUF[2]=='K'){puts_("este e o disquete de pacotes: troque pelo do artOS\n");}else{puts_("gravando...\n");puts_(disk(1)?"salvo no disquete\n":"ERRO: disco protegido ou com defeito\n");}}
 else if(eq(c,"reboot")){while(inb(0x64)&2);outb(0x64,0xfe);}
 else if(eq(c,"halt")){outw(0x604,0x2000);puts_("pode desligar o computador\n");for(;;)__asm__("hlt");}
 else if(n&&!exec_(c,boot)){puts_(c);puts_(": comando nao encontrado (digite help)\n");}
 if(cap){cap=0;f=create(dst,0);
  if(!f){puts_("nao foi possivel gravar\n");return;}
  if(!append)f->size=0;
  int k=caplen;if(k>FSZ-f->size){k=FSZ-f->size;puts_("aviso: arquivo cortado\n");}
  memcpy(f->data+f->size,out,k);f->size+=k;}
}

void kmain(void){
 outb(0x3f9,0);outb(0x3fb,0x80);outb(0x3f8,1);outb(0x3f9,0);outb(0x3fb,3);outb(0x3fa,0xc7);outb(0x3fc,3);
 serial=inb(0x3fd)!=0xff;
 cls();
 puts_("            _    ___  ____\n  __ _ _ __| |_ / _ \\/ ___|\n / _` | '__| __| | | \\___ \\\n| (_| | |  | |_| |_| |___) |\n \\__,_|_|   \\__|\\___/|____/\n\n");
 puts_("artOS 0.1 (i386)\ncarregando arquivos...\n");
 int ok=disk(0);
 if(!ok||fs.magic!=0x41525431){
  memset(&fs,0,sizeof fs);fs.magic=0x41525431;
  create("/home",1);create("/tmp",1);
  struct file*f=create("/home/leiame",0);
  const char*t="Bem-vindo ao artOS.\nDigite help. Use sync antes de desligar.\n";
  f->size=len(t);memcpy(f->data,t,f->size);
  f=create("/home/ola.c",0);
  t="int main() {\n  int i;\n  for (i = 1; i <= 3; i++)\n    printf(\"ola artOS %d\\n\", i);\n  return 0;\n}\n";
  f->size=len(t);memcpy(f->data,t,f->size);
  if(!ok)puts_("aviso: nao li o disquete, usando so a memoria\n");
 }
 puts_("digite help para ver os comandos\n\n");
 int boot=now();char line[128];
 for(;;){puts_("root@artos:");puts_(cwd);puts_("# ");readline(line,128);run(line,boot);}
}
