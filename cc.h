/* mini C: compila direto para codigo de maquina i386, numa passada */
#define CODE ((u8*)0x40000)
#define CMAX 0x8000
#define GLOB ((int*)0x50000)
static const char*sp_;static int line_,pos,nsym,nloc,nglob,loop_top,brk,tick;
static char tk[128];static int tt,tv,tl;
static struct sym{char n[16];int kind,val,size;}sym[128];
static void*jb[5],*cj[5];
static void cerr(const char*m){puts_("cc: linha ");num(line_);puts_(": ");puts_(m);putc_('\n');__builtin_longjmp(cj,1);}
static void rterr(const char*m){puts_("\n[programa parado: ");puts_(m);puts_("]\n");__builtin_longjmp(jb,1);}
static int esc_(char c){if(c=='\\'){c=*sp_++;if(c=='n')return '\n';if(c=='t')return ' ';}return c;}
static void next(void){
 for(;;){
  while(*sp_==' '||*sp_=='\n'||*sp_=='\t'){if(*sp_=='\n')line_++;sp_++;}
  if(*sp_=='#'||(*sp_=='/'&&sp_[1]=='/')){while(*sp_&&*sp_!='\n')sp_++;continue;}
  if(*sp_=='/'&&sp_[1]=='*'){sp_+=2;while(*sp_&&!(*sp_=='*'&&sp_[1]=='/'))if(*sp_++=='\n')line_++;if(*sp_)sp_+=2;continue;}
  break;
 }
 char c=*sp_;int n=0;
 if(!c){tt=0;tk[0]=0;return;}
 if(c>='0'&&c<='9'){tt=1;tv=0;while(*sp_>='0'&&*sp_<='9')tv=(u32)tv*10+*sp_++-'0';tk[0]=0;return;}
 #define ALFA(c) (((c)|32)>='a'&&((c)|32)<='z'||(c)=='_')
 if(ALFA(c)){tt=2;while(ALFA(*sp_)||(*sp_>='0'&&*sp_<='9')){if(n<15)tk[n++]=*sp_;sp_++;}tk[n]=0;return;}
 if(c=='"'){tt=3;sp_++;while(*sp_&&*sp_!='"'&&*sp_!='\n'){char k=esc_(*sp_++);if(n<126)tk[n++]=k;}
   if(*sp_!='"')cerr("string sem fechar");sp_++;tk[n]=0;tl=n;return;}
 if(c=='\''){sp_++;tt=1;tv=esc_(*sp_++);if(*sp_++!='\'')cerr("caractere invalido");tk[0]=0;return;}
 tt=4;tk[0]=c;tk[1]=0;sp_++;
 static const char*two_[]={"==","!=","<=",">=","&&","||","++","--","+=","-="};
 for(int i=0;i<10;i++)if(two_[i][0]==c&&two_[i][1]==*sp_){tk[1]=*sp_++;tk[2]=0;break;}
}
static int is(const char*s){return (tt==2||tt==4)&&eq(tk,s);}
static int acc(const char*s){if(!is(s))return 0;next();return 1;}
static void need(const char*s){if(!acc(s)){puts_("cc: esperava ");puts_(s);putc_('\n');cerr("erro de sintaxe");}}
static void e1(int b){if(pos>=CMAX)cerr("programa grande demais");CODE[pos++]=b;}
static void e4(u32 v){for(int i=0;i<4;i++)e1(v>>(i*8));}
static void op(const char*b,int n){while(n--)e1((u8)*b++);}
#define OP(s) op(s,sizeof(s)-1)
static int jmp_(int code){if(code==0xe9)e1(0xe9);else{e1(0x0f);e1(code);}e4(0);return pos-4;}
static void patch(int at,int to){int r=to-(at+4);memcpy(CODE+at,&r,4);}
static void jback(int to){int a=jmp_(0xe9);patch(a,to);}
static void callc(void*f){e1(0xb8);e4((u32)f);OP("\xff\xd0");}
static void popn(int n){OP("\x81\xc4");e4(n*4);}
static void imm(u32 v){e1(0xb8);e4(v);}
static int rdiv(int a,int b){if(!b)rterr("divisao por zero");return b==-1?-(u32)a:a/b;}
static int hdiv(int b,int a){return rdiv(a,b);}
static int hmod(int b,int a){if(!b)rterr("divisao por zero");return b==-1?0:a%b;}
static void hbound(void){rterr("indice fora do vetor");}
static void htick(void){
 u32 esp;__asm__("mov %%esp,%0":"=r"(esp));if(esp<0x78000)rterr("recursao demais");
 if(++tick&1023)return;
 if(serial&&(inb(0x3fd)&1)&&inb(0x3f8)==27)rterr("ESC");
 if((inb(0x64)&0x21)==1&&inb(0x60)==1)rterr("ESC");
}
static void hputs(const char*s){puts_(s);}
static void hnum(int n){num(n);}
static void hputc(int c){putc_(c);}
static int hgetc(void){return (u8)getc_();}
static int hread(void){char l[16];readline(l,16);int i=0,neg=0,v=0;while(l[i]==' ')i++;if(l[i]=='-'){neg=1;i++;}while(l[i]>='0'&&l[i]<='9')v=v*10+l[i++]-'0';return neg?-v:v;}
static struct sym*look(const char*n){for(int i=nsym-1;i>=0;i--)if(eq(sym[i].n,n))return &sym[i];return 0;}
static struct sym*add(const char*n,int kind,int val,int size){if(nsym>=128)cerr("nomes demais");struct sym*s=&sym[nsym++];scpy(s->n,n,16);s->kind=kind;s->val=val;s->size=size;return s;}
static void expression(void);
static void str_(void){int j=jmp_(0xe9),at=pos;for(int i=0;i<=tl;i++)e1(tk[i]);patch(j,pos);e1(0x68);e4((u32)(CODE+at));callc(hputs);popn(1);}
static void loadv(struct sym*s){if(s->kind==1){e1(0xa1);e4((u32)&GLOB[s->val]);}else{OP("\x8b\x85");e4(s->val);}}
static void storev(struct sym*s){if(s->kind==1){e1(0xa3);e4((u32)&GLOB[s->val]);}else{OP("\x89\x85");e4(s->val);}}
static void builtin_printf(void){
 need("(");if(tt!=3)cerr("printf precisa de um texto");
 char f[128];scpy(f,tk,128);next();char seg[128];int n=0;
 for(int i=0;;i++){
  if(f[i]&&!(f[i]=='%'&&(f[i+1]=='d'||f[i+1]=='c'||f[i+1]=='%'))){seg[n++]=f[i];continue;}
  if(f[i]&&f[i+1]=='%'){seg[n++]='%';i++;continue;}
  if(n){int j=jmp_(0xe9),at=pos;for(int k=0;k<n;k++)e1(seg[k]);e1(0);patch(j,pos);e1(0x68);e4((u32)(CODE+at));callc(hputs);popn(1);n=0;}
  if(!f[i])break;
  need(",");expression();e1(0x50);callc(f[++i]=='d'?(void*)hnum:(void*)hputc);popn(1);
 }
 need(")");
}
static void primary(void){
 if(tt==1){imm(tv);next();return;}
 if(acc("(")){expression();need(")");return;}
 if(acc("-")){primary();OP("\xf7\xd8");return;}
 if(acc("!")){primary();OP("\x85\xc0\x0f\x94\xc0\x0f\xb6\xc0");return;}
 if(tt!=2)cerr("esperava um valor");
 char n[16];scpy(n,tk,16);next();
 if(eq(n,"printf")){builtin_printf();return;}
 if(eq(n,"puts")){need("(");if(tt!=3)cerr("puts precisa de um texto");str_();next();need(")");imm('\n');e1(0x50);callc(hputc);popn(1);return;}
 if(eq(n,"putchar")){need("(");expression();need(")");e1(0x50);callc(hputc);popn(1);return;}
 if(eq(n,"readint")||eq(n,"getchar")){need("(");need(")");callc(n[0]=='r'?(void*)hread:(void*)hgetc);return;}
 struct sym*s=look(n);if(!s)cerr("nome nao declarado");
 if(acc("(")){if(s->kind!=3)cerr("nao e funcao");int a=0;if(!acc(")")){do{expression();e1(0x50);a++;}while(acc(","));need(")");}
  if(a!=s->size)cerr("numero errado de argumentos");int at=pos;e1(0xe8);e4(s->val-(at+5));popn(a);return;}
 if(s->kind==3)cerr("falta ( na funcao");
 if(s->kind==4){need("[");expression();need("]");
  e1(0x3d);e4(s->size);OP("\x72\x07");callc(hbound);
  if(acc("=")){e1(0x50);expression();e1(0x59);OP("\x89\x04\x8d");e4((u32)&GLOB[s->val]);}
  else{OP("\x8b\x04\x85");e4((u32)&GLOB[s->val]);}
  return;}
 if(acc("=")){expression();storev(s);return;}
 if(is("+=")||is("-=")){int m=tk[0]=='-';next();expression();if(m)OP("\xf7\xd8");OP("\x89\xc1");loadv(s);OP("\x01\xc8");storev(s);return;}
 loadv(s);
 if(is("++")||is("--")){int m=tk[0]=='-';next();e1(0x50);e1(m?0x48:0x40);storev(s);e1(0x58);}
}
static const char*ops[]={"||","&&","==","!=","<","<=",">",">=","+","-","*","/","%"};
static const int prec[]={1,2,3,3,4,4,4,4,5,5,6,6,6};
static void binary(int min){
 primary();
 for(;;){
  int o=-1;for(int i=0;i<13;i++)if(tt==4&&eq(tk,ops[i])){o=i;break;}
  if(o<0||prec[o]<min)return;
  next();
  if(o<2){OP("\x85\xc0");int j=jmp_(o?0x84:0x85);binary(prec[o]+1);patch(j,pos);OP("\x85\xc0\x0f\x95\xc0\x0f\xb6\xc0");continue;}
  e1(0x50);binary(prec[o]+1);OP("\x89\xc1\x58");
  if(o<8){static const u8 cc[]={0x94,0x95,0x9c,0x9e,0x9f,0x9d};OP("\x39\xc8\x0f");e1(cc[o-2]);OP("\xc0\x0f\xb6\xc0");}
  else if(o==8)OP("\x01\xc8");else if(o==9)OP("\x29\xc8");else if(o==10)OP("\x0f\xaf\xc1");
  else{e1(0x50);e1(0x51);callc(o==11?(void*)hdiv:(void*)hmod);popn(2);}
 }
}
static void expression(void){binary(1);}
static int cond_(void){expression();OP("\x85\xc0");return jmp_(0x84);}
static void decl(int local){
 do{if(tt!=2)cerr("esperava um nome");char n[16];scpy(n,tk,16);next();
  if(acc("[")){if(tt!=1||tv<1||tv>4000||nglob+tv>4000)cerr("tamanho de vetor invalido");add(n,4,nglob,tv);nglob+=tv;next();need("]");}
  else if(local){struct sym*s=add(n,2,-4*++nloc,0);if(acc("="))expression();else imm(0);storev(s);}
  else{if(nglob>=4000)cerr("globais demais");add(n,1,nglob++,0);if(acc("=")){int neg=acc("-");if(tt!=1)cerr("global so aceita numero");GLOB[nglob-1]=neg?-tv:tv;next();}}
 }while(acc(","));
 need(";");
}
static void statement(void){
 if(acc("{")){int m=nsym;while(!acc("}")){if(!tt)cerr("falta }");statement();}nsym=m;return;}
 if(acc(";"))return;
 if(acc("int")||acc("char")){decl(1);return;}
 if(acc("if")){need("(");int j=cond_();need(")");statement();if(acc("else")){int k=jmp_(0xe9);patch(j,pos);statement();patch(k,pos);}else patch(j,pos);return;}
 if(is("while")||is("for")){
  int isfor=tk[0]=='f',ot=loop_top,ob=brk,m=nsym,out=-1;next();need("(");
  if(isfor){if(acc("int"))decl(1);else{if(!is(";"))expression();need(";");}}
  int top=pos;callc(htick);
  if(!isfor||!is(";"))out=cond_();
  if(isfor){need(";");int body=jmp_(0xe9),step=pos;if(!is(")"))expression();jback(top);patch(body,pos);top=step;}
  need(")");loop_top=top;brk=0;statement();jback(top);
  if(out>=0)patch(out,pos);
  while(brk){int prev;memcpy(&prev,CODE+brk,4);patch(brk,pos);brk=prev;}
  loop_top=ot;brk=ob;nsym=m;return;}
 if(is("break")||is("continue")){int b=tk[0]=='b';next();need(";");if(loop_top<0)cerr("fora de um laco");
  if(b){int a=jmp_(0xe9);memcpy(CODE+a,&brk,4);brk=a;}else jback(loop_top);return;}
 if(acc("return")){if(!is(";"))expression();need(";");OP("\xc9\xc3");return;}
 expression();need(";");
}
static void compile(void){
 pos=nsym=nglob=0;line_=1;loop_top=-1;brk=0;memset(GLOB,0,16000);
 next();
 while(tt){
  if(!acc("int")&&!acc("void")&&!acc("char"))cerr("esperava int ou void");
  if(tt!=2)cerr("esperava um nome");
  const char*save=sp_;int sl=line_;char n[16];scpy(n,tk,16);next();
  if(!is("(")){sp_=save;line_=sl;tt=2;scpy(tk,n,16);decl(0);continue;}
  next();struct sym*f=add(n,3,pos,0);int m=nsym,np=0;nloc=0;
  if(!acc("void")&&!is(")"))do{if(!acc("int")&&!acc("char"))cerr("parametro sem tipo");if(tt!=2)cerr("esperava um nome");add(tk,2,0,0);np++;next();}while(acc(","));
  need(")");f->size=np;for(int i=0;i<np;i++)sym[m+i].val=8+4*(np-1-i);
  OP("\x55\x89\xe5\x81\xec");int frame=pos;e4(0);callc(htick);
  if(!is("{"))cerr("esperava {");statement();
  imm(0);OP("\xc9\xc3");int sz=nloc*4;memcpy(CODE+frame,&sz,4);nsym=m;
 }
}
static void cc_run(const char*src){
 sp_=src;tick=0;
 if(__builtin_setjmp(cj))return;
 compile();
 struct sym*m=look("main");if(!m||m->kind!=3||m->size){puts_("cc: falta a funcao int main()\n");return;}
 if(__builtin_setjmp(jb))return;
 ((int(*)(void))(CODE+m->val))();
}
