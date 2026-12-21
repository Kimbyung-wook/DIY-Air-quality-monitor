/* 격자 라우터 (0.1 mm, 겹침을 허용한 뒤 값을 올려 풀어 가는 PathFinder 방식). route_pcb.py가 컴파일하고 부름.
 * 입력: W H L NN NW / 폭 반지름 NW개 / 묶음마다: 기본 폭 번호, 좁힌 폭 번호, 판(plane) 여부 / 도형 (묶음 층 종류 x0 y0 x1 y1 r 간격 그룹 구멍반지름)
 * 종류 0 = SMD 패드, 1 = 구멍 패드, 2 = 막힘 (구리 간격), 3 = 금지 영역 (간격 0), 4 = 비도금 구멍
 * 출력: V 묶음 x y | S 묶음 층 폭번호 x0 y0 x1 y1 | U 묶음 그룹 (못 이음) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#define G 0.1
static double CLR=0.2;
#define VR 0.3
#define VH 0.15
#define H2H 0.45
#define EPS 0.012
#define MAXW 6
typedef struct {int net,lay,kind,grp; double x0,y0,x1,y1,r,clr,hole;} Shape;
typedef struct {int c; unsigned char l,w,via;} Cell;   /* 지나간 칸 */
static int W,H,L,NN,NW,N,NS; static double hw[MAXW];
static Shape *sh; static int *mainw,*neck,*plane;
static int *own[MAXW][4],*ownv; static unsigned short *occ[MAXW][4],*occv; static float *hist[4],*histv;
static Cell **path; static int *plen; static int *unr;
static int *mark; static int mk=0;
static double sdist(Shape*s,double x,double y){double dx=fmax(fmax(s->x0-x,x-s->x1),0),dy=fmax(fmax(s->y0-y,y-s->y1),0);
  double d=sqrt(dx*dx+dy*dy); if(d==0){d=-fmin(fmin(x-s->x0,s->x1-x),fmin(y-s->y0,s->y1-y));} return d-s->r;}
static void claim(int*a,int c,int net){ if(a[c]==0)a[c]=net; else if(a[c]!=net)a[c]=-1; }
static void statics(void){
  for(int i=0;i<NS;i++){Shape*s=&sh[i]; double R=1.3+s->r; int cx0=(int)((s->x0-R)/G),cx1=(int)((s->x1+R)/G)+1,cy0=(int)((s->y0-R)/G),cy1=(int)((s->y1+R)/G)+1;
    if(cx0<0)cx0=0; if(cy0<0)cy0=0; if(cx1>=W)cx1=W-1; if(cy1>=H)cy1=H-1;
    int id=s->kind<=1&&s->net>0?s->net:-1;
    for(int y=cy0;y<=cy1;y++)for(int x=cx0;x<=cx1;x++){int c=y*W+x; double d=sdist(s,x*G,y*G);
      for(int l=0;l<L;l++){ if(!(s->lay>>l&1))continue;
        for(int w=0;w<NW;w++) if(d<hw[w]+s->clr+(s->kind==3?0:EPS)) claim(own[w][l],c,id);
      }
      double vd=VR+s->clr+(s->kind==3?0:EPS);
      if(s->kind==0){ if(d<VR+0.05)claim(ownv,c,-1); else if(d<vd)claim(ownv,c,id);}        /* 패드 위 비아 금지 (땜납이 빠짐) */
      else if(d<vd)claim(ownv,c,s->kind==1?-1:-1);
      if(s->hole>0){double hx=(s->x0+s->x1)/2,hy=(s->y0+s->y1)/2; if(hypot(x*G-hx,y*G-hy)<s->hole+VH+H2H+EPS)claim(ownv,c,-1);}
    }}
}
static int DN[MAXW][MAXW+1],*DO[MAXW][MAXW+1],VN[MAXW+1],*VO[MAXW+1];
static int disc(double r,int**o){int n=0,k=(int)(r/G)+1; *o=malloc(sizeof(int)*(2*k+1)*(2*k+1)*2); for(int y=-k;y<=k;y++)for(int x=-k;x<=k;x++)if(hypot(x*G,y*G)<r-1e-9){(*o)[2*n]=x;(*o)[2*n+1]=y;n++;} return n;}
static void stamp1(unsigned short*a,int c,int n,int*o,int d){int cx=c%W,cy=c/W; for(int i=0;i<n;i++){int x=cx+o[2*i],y=cy+o[2*i+1]; if(x<0||y<0||x>=W||y>=H)continue; int q=y*W+x; if(mark[q]==mk)continue; mark[q]=mk; a[q]+=d;}}
static void stamp(int net,int d){ Cell*p=path[net]; int n=plen[net];
  for(int l=0;l<L;l++)for(int w=0;w<NW;w++){mk++; for(int i=0;i<n;i++){ if(p[i].via)stamp1(occ[w][l],p[i].c,VN[w],VO[w],d); else if(p[i].l==l)stamp1(occ[w][l],p[i].c,DN[p[i].w][w],DO[p[i].w][w],d);}}
  mk++; for(int i=0;i<n;i++) if(!p[i].via&&p[i].l<L)stamp1(occv,p[i].c,VN[p[i].w],VO[p[i].w],d);
  for(int i=0;i<n;i++) if(p[i].via)stamp1(occv,p[i].c,VN[MAXW],VO[MAXW],d);
}
/* 힙 */
static int *hp; static float *hk; static int hn;
static void push(int v,float k){int i=++hn; while(i>1&&hk[i/2]>k){hk[i]=hk[i/2];hp[i]=hp[i/2];i/=2;} hk[i]=k;hp[i]=v;}
static int pop(float*k){int v=hp[1];*k=hk[1]; float kk=hk[hn];int vv=hp[hn];hn--; int i=1; while(2*i<=hn){int j=2*i; if(j<hn&&hk[j+1]<hk[j])j++; if(hk[j]>=kk)break; hk[i]=hk[j];hp[i]=hp[j];i=j;} hk[i]=kk;hp[i]=vv; return v;}
static float *dist; static int *from; static unsigned char *dirn; static int *seen; static int sk=0; static unsigned char *tgt; static int *ownvia; static int ok_=0;
static const int DX[8]={1,1,0,-1,-1,-1,0,1},DY[8]={0,1,1,1,0,-1,-1,-1};
static int hard=0; static double pres=0.5; static double VIAC=12,TURN=0.6,WRONG=1.3,NECK=2.5;
static float cellcost(int net,int l,int c,int*pw){ int w=mainw[net],o=own[w][l][c]; double m=1;
  if(o!=0&&o!=net){w=neck[net];o=own[w][l][c]; if(o!=0&&o!=net)return -1; m=NECK;}
  if(hard&&occ[w][l][c]){w=neck[net];o=own[w][l][c];m=NECK; if((o!=0&&o!=net)||occ[w][l][c])return -1;}
  *pw=w; return (float)(m*(1+hist[l][c])*(1+pres*occ[w][l][c])); }
static int *glist; /* 목표 칸 */
static void addp(int net,Cell q){ if(plen[net]%4096==0)path[net]=realloc(path[net],sizeof(Cell)*(plen[net]+4096)); path[net][plen[net]++]=q; }
static void padcells(Shape*s,void(*f)(int,int),int arg){ (void)arg; int any=0; double in=0.1;
  while(!any&&in>-0.06){ int cx0=(int)(s->x0/G)-12,cx1=(int)(s->x1/G)+12,cy0=(int)(s->y0/G)-12,cy1=(int)(s->y1/G)+12;
    for(int y=cy0<0?0:cy0;y<=cy1&&y<H;y++)for(int x=cx0<0?0:cx0;x<=cx1&&x<W;x++) if(sdist(s,x*G,y*G)<=-in){any=1; for(int l=0;l<L;l++)if(s->lay>>l&1)f(l,y*W+x);}
    in-=0.05; } }
static int *src; static int nsrc;
static void fsrc(int l,int c){src[nsrc++]=l*N+c;}
static int curt; static void ftgt(int l,int c){tgt[l*N+c]=curt;}
/* 목표까지의 거리 (판 위 팔각 거리) 지도: A*가 곧장 가게 */
static float *hm;
static void hmap(int ntg,int*tg){ for(int c=0;c<N;c++)hm[c]=1e9f; for(int i=0;i<ntg;i++)hm[tg[i]%N]=0;
  for(int y=0;y<H;y++)for(int x=0;x<W;x++){float*p=&hm[y*W+x],v=*p; if(x&&p[-1]+1<v)v=p[-1]+1; if(y){if(p[-W]+1<v)v=p[-W]+1; if(x&&p[-W-1]+1.4142f<v)v=p[-W-1]+1.4142f; if(x<W-1&&p[-W+1]+1.4142f<v)v=p[-W+1]+1.4142f;} *p=v;}
  for(int y=H-1;y>=0;y--)for(int x=W-1;x>=0;x--){float*p=&hm[y*W+x],v=*p; if(x<W-1&&p[1]+1<v)v=p[1]+1; if(y<H-1){if(p[W]+1<v)v=p[W]+1; if(x<W-1&&p[W+1]+1.4142f<v)v=p[W+1]+1.4142f; if(x&&p[W-1]+1.4142f<v)v=p[W-1]+1.4142f;} *p=v;} }
static int par_[4096]; static int fnd(int a){while(par_[a]!=a)a=par_[a]=par_[par_[a]];return a;}
static int *lst; static int nl_; static void flst(int l,int c){lst[nl_++]=l*N+c;}
static int *cid; static int cstamp=0; static int *cseen;      /* 칸 → 무리 번호 */
static void put_(int v,int u){ if(cseen[v]==cstamp){int a=fnd(cid[v]),b=fnd(u); if(a!=b)par_[a]=b;} else {cseen[v]=cstamp;cid[v]=u;} }
static void viamark(int c){int k=(int)((2*VH+H2H)/G)+1; for(int y=-k;y<=k;y++)for(int x=-k;x<=k;x++)if((x||y)&&hypot(x*G,y*G)<2*VH+H2H+EPS){int X=c%W+x,Y=c/W+y;if(X>=0&&Y>=0&&X<W&&Y<H)ownvia[Y*W+X]=ok_;}}
/* 남겨 둔 가지 (path에 있는 것)와 패드 무리를 잇는 데 모자란 가지만 새로 찾음 */
static int route(int net,int*grp,int ng){
  int pl=plane[net]&&!hard; ok_++; cstamp++; int nu=ng; for(int i=0;i<4096;i++)par_[i]=i;
  for(int g=0;g<ng;g++){ nl_=0; for(int i=0;i<NS;i++)if(sh[i].net==net&&sh[i].grp==grp[g]&&sh[i].kind<=1)padcells(&sh[i],flst,0); for(int i=0;i<nl_;i++)put_(lst[i],g); }
  for(int j=0;j<plen[net];j++){Cell*q=&path[net][j]; if(q->l==255){nu++;continue;} if(q->via){for(int l=0;l<L;l++)put_(l*N+q->c,nu);viamark(q->c);} else put_(q->l*N+q->c,nu);}
  nu++;
  if(pl){ /* 판이 있는 묶음: 패드 무리마다 비아나 구멍 하나 */
    char*has=calloc(4096,1); for(int i=0;i<NS;i++)if(sh[i].net==net&&sh[i].kind==1)for(int g=0;g<ng;g++)if(grp[g]==sh[i].grp)has[fnd(g)]=1;
    int u=ng; for(int j=0;j<plen[net];j++){Cell*q=&path[net][j]; if(q->l==255){u++;continue;} if(q->via)has[fnd(u)]=1;}
    int fail=0; for(int g=0;g<ng;g++){ if(has[fnd(g)])continue; sk++;hn=0; for(int i=0;i<NS;i++)if(sh[i].net==net&&sh[i].grp==grp[g]&&sh[i].kind<=1){nl_=0;padcells(&sh[i],flst,0);for(int t=0;t<nl_;t++){int v=lst[t];if(seen[v]!=sk){seen[v]=sk;dist[v]=0;from[v]=-1;dirn[v]=9;push(v,0);}}}
      int hit=-1; while(hn){float k;int v=pop(&k); if(k>dist[v]*1.00001f+1e-3f)continue; if(from[v]!=-1&&dirn[v]==8){hit=v;break;} if(from[v]!=-1&&cseen[v]==cstamp&&has[fnd(cid[v])]){hit=v;break;}
        int l=v/N,c=v%N,cx=c%W,cy=c/W; for(int d=0;d<8;d++){int x=cx+DX[d],y=cy+DY[d];if(x<0||y<0||x>=W||y>=H)continue;int q=y*W+x,w;float cc=cellcost(net,l,q,&w);if(cc<0)continue;double nd=dist[v]+cc*((d&1)?1.4142:1);int t=l*N+q;if(seen[t]!=sk||nd<dist[t]*0.99999f-1e-4f){seen[t]=sk;dist[t]=nd;from[t]=v;dirn[t]=d;push(t,nd);}}
        if((ownv[c]==0||ownv[c]==net)&&ownvia[c]!=ok_){int good=1,m=1-l; if(L>2)m=l?0:1; if(own[neck[net]][m][c]!=0&&own[neck[net]][m][c]!=net)good=0; if(good){double nd=dist[v]+VIAC*(1+histv[c])*(1+pres*occv[c]);int t=m*N+c;if(seen[t]!=sk||nd<dist[t]*0.99999f-1e-4f){seen[t]=sk;dist[t]=nd;from[t]=v;dirn[t]=8;push(t,nd);}}}
      }
      if(hit<0){fail++;continue;} addp(net,(Cell){0,255,0,0}); for(int v=hit;v!=-1;v=from[v]){int l=v/N,c=v%N,w;if(cellcost(net,l,c,&w)<0)w=neck[net];addp(net,(Cell){c,l,w,0});put_(v,g);if(from[v]!=-1&&from[v]/N!=l){addp(net,(Cell){c,l,w,1});viamark(c);}}
      has[fnd(g)]=1; }
    free(has); return fail; }
  for(int guard=0;guard<ng+4;guard++){
    /* 시작 = 무작위 패드 무리가 든 묶음, 목표 = 나머지 모두 */
    int g0=rand()%ng,a=fnd(g0),left=0; for(int g=0;g<ng;g++)if(fnd(g)!=a)left=1; if(!left)return 0;
    sk++; hn=0; nsrc=0; int nt=0; for(int g=0;g<ng;g++){nl_=0; for(int i=0;i<NS;i++)if(sh[i].net==net&&sh[i].grp==grp[g]&&sh[i].kind<=1)padcells(&sh[i],flst,0); int same=fnd(g)==a; for(int i=0;i<nl_;i++){if(same)src[nsrc++]=lst[i];else glist[nt++]=lst[i];}}
    int u=ng; for(int j=0;j<plen[net];j++){Cell*q=&path[net][j]; if(q->l==255){u++;continue;} int same=fnd(u)==a; if(q->via){for(int l=0;l<L;l++){ if(own[neck[net]][l][q->c]!=0&&own[neck[net]][l][q->c]!=net)continue; if(same)src[nsrc++]=l*N+q->c;else glist[nt++]=l*N+q->c;}} else {int v=q->l*N+q->c; if(same)src[nsrc++]=v;else glist[nt++]=v;}}
    for(int i=0;i<nt;i++)tgt[glist[i]]=1; hmap(nt,glist);
    for(int i=0;i<nsrc;i++){int v=src[i]; if(seen[v]==sk)continue; seen[v]=sk; dist[v]=0;from[v]=-1;dirn[v]=9;push(v,hm[v%N]);}
    int hit=-1;
    while(hn){ float k; int v=pop(&k); if(k>(dist[v]+hm[v%N])*1.00001f+1e-3f)continue; /* float 어림 오차만큼 봐줌 */ int l=v/N,c=v%N; if(tgt[v]){hit=v;break;}
      int cx=c%W,cy=c/W;
      for(int d=0;d<8;d++){int x=cx+DX[d],y=cy+DY[d]; if(x<0||y<0||x>=W||y>=H)continue; int q=y*W+x,t=l*N+q,w; float cc=cellcost(net,l,q,&w); if(cc<0)continue;
        double st=(d&1)?1.4142:1.0; int hz=(d%4==0),vt=(d%4==2); if((l==0&&vt)||(l==L-1&&hz))st*=WRONG;
        double nd=dist[v]+cc*st; if(dirn[v]<8&&dirn[v]!=d){int z=abs(dirn[v]-d);if(z>4)z=8-z;nd+=TURN*z;}
        if(seen[t]!=sk||nd<dist[t]*0.99999f-1e-4f){seen[t]=sk;dist[t]=nd;from[t]=v;dirn[t]=d;push(t,nd+hm[q]);} }
      if((ownv[c]==0||ownv[c]==net)&&(ownvia[c]!=ok_)&&!(hard&&occv[c])){ double vc=VIAC*(1+histv[c])*(1+pres*occv[c]);
        for(int m=0;m<L;m++){if(m==l)continue; if((own[neck[net]][m][c]!=0&&own[neck[net]][m][c]!=net)||(hard&&occ[neck[net]][m][c]))continue; int t=m*N+c; double nd=dist[v]+vc; if(seen[t]!=sk||nd<dist[t]*0.99999f-1e-4f){seen[t]=sk;dist[t]=nd;from[t]=v;dirn[t]=8;push(t,nd+hm[c]);}}}
    }
    for(int i=0;i<nt;i++)tgt[glist[i]]=0;
    if(hit<0){ int n=0; for(int g=0;g<ng;g++)if(fnd(g)==g)n++; if(hard){ /* 다른 무리부터 해 볼 만큼 해 봄 */ continue; } int left2=0; for(int g=0;g<ng;g++){int f=1;for(int q=0;q<g;q++)if(fnd(q)==fnd(g))f=0;left2+=f;} return left2-1; }
    addp(net,(Cell){0,255,0,0}); nu++; int me=nu<4096?nu:4095;
    for(int v=hit;v!=-1;v=from[v]){int l=v/N,c=v%N,w; if(cellcost(net,l,c,&w)<0)w=neck[net]; addp(net,(Cell){c,l,w,0}); put_(v,me);
      if(from[v]!=-1&&from[v]/N!=l){addp(net,(Cell){c,l,w,1}); for(int m=0;m<L;m++)put_(m*N+c,me); viamark(c);}}
    /* 새 가지 번호를 path의 순서 번호와 맞춤 */
    cstamp++; for(int i=0;i<4096;i++)par_[i]=i; nu=ng;
    for(int g=0;g<ng;g++){ nl_=0; for(int i=0;i<NS;i++)if(sh[i].net==net&&sh[i].grp==grp[g]&&sh[i].kind<=1)padcells(&sh[i],flst,0); for(int i=0;i<nl_;i++)put_(lst[i],g); }
    for(int j=0;j<plen[net];j++){Cell*q=&path[net][j]; if(q->l==255){nu++;continue;} if(q->via){for(int l=0;l<L;l++)put_(l*N+q->c,nu);} else put_(q->l*N+q->c,nu);}
    nu++;
  }
  int r=0; for(int g=0;g<ng;g++){int f=1;for(int q=0;q<g;q++)if(fnd(q)==fnd(g))f=0;r+=f;} return r-1;
}
/* 겹친 가지만 떼어 냄. all = 모두 뗌. 떼고 남은 가지가 패드와 이어지지 않으면 다음 정리 때 잔가지로 사라짐 */
static void rip(int net,int all){ if(all){plen[net]=0;return;} Cell*p=path[net]; int n=plen[net],o=0;
  for(int i=0;i<n;){int j=i+1; while(j<n&&p[j].l!=255)j++; int bad=0; for(int t=i;t<j;t++)if(p[t].l!=255&&(p[t].via?occv[p[t].c]>1:occ[p[t].w][p[t].l][p[t].c]>1)){bad=1;break;}
    if(!bad){for(int t=i;t<j;t++)p[o++]=p[t];} i=j;} plen[net]=o; }
/* 잔가지: 양 끝 가운데 하나라도 다른 것과 안 이어진 가지를 뺌 */
static void prune(int net,int*grp,int ng){ for(int again=1;again;){ again=0; Cell*p=path[net]; int n=plen[net];
    for(int i=0;i<n;){int j=i+1; while(j<n&&p[j].l!=255)j++; if(j-i<2){i=j;continue;}
      int ok=1; for(int e=0;e<2&&ok;e++){Cell*q=e?&p[j-1]:&p[i+1]; int on=0; for(int s=0;s<NS&&!on;s++)if(sh[s].net==net&&sh[s].kind<=1&&(sh[s].lay>>q->l&1)&&sdist(&sh[s],(q->c%W)*G,(q->c/W)*G)<=0.06)on=1;
        for(int t=0;t<n&&!on;t++){if(t>=i&&t<j)continue; if(p[t].l!=255&&p[t].c==q->c&&(p[t].via||p[t].l==q->l))on=1;}
        if(!on&&plane[net]&&e==0&&p[i+1].c>=0)on=1; if(!on)ok=0;}
      if(!ok){memmove(p+i,p+j,sizeof(Cell)*(n-j));plen[net]=n=n-(j-i);again=1;} else i=j;} } }
static void fixsep(int net){ (void)net; }
int main(int ac,char**av){ FILE*f=fopen(av[1],"r"); int iters=atoi(av[3]); srand(ac>4?atoi(av[4]):1); if(ac>5)WRONG=atof(av[5]); if(ac>6)VIAC=atof(av[6]); double PG=ac>7?atof(av[7]):1.15,PM=ac>8?atof(av[8]):400,HI=ac>9?atof(av[9]):0.25;
  if(fscanf(f,"%d %d %d %d %d",&W,&H,&L,&NN,&NW)!=5)return 1; N=W*H; for(int i=0;i<NW;i++)fscanf(f,"%lf",&hw[i]);
  mainw=calloc(NN+1,4);neck=calloc(NN+1,4);plane=calloc(NN+1,4); for(int i=1;i<=NN;i++)fscanf(f,"%d %d %d",&mainw[i],&neck[i],&plane[i]);
  fscanf(f,"%d",&NS); sh=malloc(sizeof(Shape)*NS); for(int i=0;i<NS;i++){Shape*s=&sh[i];fscanf(f,"%d %d %d %lf %lf %lf %lf %lf %lf %d %lf",&s->net,&s->lay,&s->kind,&s->x0,&s->y0,&s->x1,&s->y1,&s->r,&s->clr,&s->grp,&s->hole);} fclose(f);
  for(int l=0;l<L;l++){for(int w=0;w<NW;w++){own[w][l]=calloc(N,4);occ[w][l]=calloc(N,2);} hist[l]=calloc(N,4);} ownv=calloc(N,4);occv=calloc(N,2);histv=calloc(N,4);mark=calloc(N,4);ownvia=calloc(N,4);
  hp=malloc(4*(N*L*4+16));hk=malloc(4*(N*L*4+16));dist=malloc(4*N*L);from=malloc(4*N*L);dirn=malloc(N*L);seen=calloc(N*L,4);tgt=calloc(N*L,1);src=malloc(4*N*8);
  hm=malloc(4*N);lst=malloc(4*N*L);cid=malloc(4*N*L);cseen=calloc(N*L,4);glist=malloc(4*N*8); path=calloc(NN+1,sizeof(Cell*));plen=calloc(NN+1,4);unr=calloc(NN+1,4);
  if(getenv("CLR"))CLR=atof(getenv("CLR"));
  statics();
  for(int a=0;a<NW;a++){for(int b=0;b<NW;b++)DN[a][b]=disc(hw[a]+hw[b]+CLR+EPS,&DO[a][b]); VN[a]=disc(hw[a]+VR+CLR+EPS,&VO[a]);} VN[MAXW]=disc(2*VR+CLR+EPS,&VO[MAXW]);
  int **grp=calloc(NN+1,sizeof(int*)),*ng=calloc(NN+1,4); for(int i=0;i<NS;i++){Shape*s=&sh[i]; if(s->kind>1||s->net<=0)continue; int n=s->net,k; for(k=0;k<ng[n];k++)if(grp[n][k]==s->grp)break; if(k==ng[n]){grp[n]=realloc(grp[n],4*(k+1));grp[n][k]=s->grp;ng[n]++;}}
  int *ord=malloc(4*NN),best=1<<30,last=0; Cell**bp=calloc(NN+1,sizeof(Cell*));int*bl=calloc(NN+1,4),*bu=calloc(NN+1,4); int *conf=calloc(NN+1,4); for(int i=1;i<=NN;i++)conf[i]=1;
  char ck[600]; sprintf(ck,"%s.ck",av[2]); int it0=0; FILE*cf_=fopen(ck,"rb");      /* 중간 결과가 있으면 이어서 */
  if(cf_){ fread(&best,4,1,cf_); fread(&it0,4,1,cf_); fread(&pres,8,1,cf_); for(int n=1;n<=NN;n++){fread(&plen[n],4,1,cf_);fread(&unr[n],4,1,cf_);path[n]=malloc(sizeof(Cell)*((plen[n]/4096+1)*4096));fread(path[n],sizeof(Cell),plen[n],cf_);{int bad=0; for(int j=0;j<plen[n];j++){Cell*q=&path[n][j]; if(q->l==255)continue; int o=q->via?ownv[q->c]:own[q->w][q->l][q->c]; if(o!=0&&o!=n)bad=1;} if(bad){plen[n]=0;unr[n]=1;}}stamp(n,1); bl[n]=plen[n];bu[n]=unr[n];bp[n]=malloc(sizeof(Cell)*(plen[n]+1));memcpy(bp[n],path[n],sizeof(Cell)*plen[n]);} for(int l=0;l<L;l++)fread(hist[l],4,N,cf_); fread(histv,4,N,cf_); fclose(cf_); it0++; best=1<<30; }
  for(int it=it0;it<iters;it++){
    int m=0; for(int i=1;i<=NN;i++)if(ng[i]>1&&(conf[i]||unr[i]))ord[m++]=i; for(int i=m-1;i>0;i--){int j=rand()%(i+1),t=ord[i];ord[i]=ord[j];ord[j]=t;}
    for(int i=0;i<m;i++){int n=ord[i]; int full=it==0||rand()%6==0; if(it>0&&!unr[n]){int c=0; for(int j=0;j<plen[n]&&!c;j++){Cell*q=&path[n][j]; if(q->l!=255&&(q->via?occv[q->c]>1:occ[q->w][q->l][q->c]>1))c=1;} if(!c)continue;}
      /* 겹친 가지만 떼고 (가끔은 다 떼고) 다시 이음 */
      int old=plen[n]; Cell*sv=malloc(sizeof(Cell)*(old+1)); memcpy(sv,path[n],sizeof(Cell)*old); if(full)stamp(n,-1),rip(n,1); else { /* 도장은 옛 길로 지움 */ rip(n,0); int nw=plen[n]; Cell*kp=malloc(sizeof(Cell)*(nw+1)); memcpy(kp,path[n],sizeof(Cell)*nw); memcpy(path[n],sv,sizeof(Cell)*old); plen[n]=old; stamp(n,-1); memcpy(path[n],kp,sizeof(Cell)*nw); plen[n]=nw; free(kp); prune(n,grp[n],ng[n]); }
      free(sv); path[n]=realloc(path[n],sizeof(Cell)*((plen[n]/4096+1)*4096)); unr[n]=route(n,grp[n],ng[n]); stamp(n,1);}
    int tc=0,tu=0,len=0,nv=0,cn=0; for(int n=1;n<=NN;n++){ conf[n]=0; tu+=unr[n]; for(int j=0;j<plen[n];j++){Cell*q=&path[n][j]; if(q->l==255)continue; len++; if(q->via){nv++; if(occv[q->c]>1){conf[n]++;histv[q->c]+=2.4*HI;}} else if(occ[q->w][q->l][q->c]>1){conf[n]++;hist[q->l][q->c]+=HI;}} if(conf[n]){tc+=conf[n];cn++;} }
    int score=tu*100000+tc; if(score<=best){best=score;last=it; for(int n=1;n<=NN;n++){bl[n]=plen[n];bu[n]=unr[n];bp[n]=realloc(bp[n],sizeof(Cell)*(plen[n]+1));memcpy(bp[n],path[n],sizeof(Cell)*plen[n]);}}
    if(it%5==0||!score){fprintf(stderr,"%.0fs %d: 못 이음 %d, 겹친 칸 %d (묶음 %d), 길이 %.0f mm, 비아 %d, 가장 좋은 %d\n",(double)clock()/CLOCKS_PER_SEC,it,tu,tc,cn,len*G,nv,best); fflush(stderr);}
    if(score==best||it%10==9){FILE*o=fopen(ck,"wb"); fwrite(&best,4,1,o);fwrite(&it,4,1,o);fwrite(&pres,8,1,o); for(int n=1;n<=NN;n++){fwrite(&plen[n],4,1,o);fwrite(&unr[n],4,1,o);fwrite(path[n],sizeof(Cell),plen[n],o);} for(int l=0;l<L;l++)fwrite(hist[l],4,N,o); fwrite(histv,4,N,o); fclose(o);}
    if(!score)break; pres=fmin(pres*PG,PM); }
  /* 남은 겹침: 겹친 묶음을 하나씩 빼고, 겹치지 않는 길만 허용해 다시 이음 */
  for(int n=1;n<=NN;n++){stamp(n,-1);} for(int n=1;n<=NN;n++){plen[n]=bl[n];path[n]=realloc(path[n],sizeof(Cell)*((plen[n]/4096+1)*4096));memcpy(path[n],bp[n],sizeof(Cell)*bl[n]);unr[n]=bu[n];stamp(n,1);}
  for(int n=1;n<=NN;n++)if(plane[n]==2){ stamp(n,-1); hard=1; unr[n]=route(n,grp[n],ng[n]); hard=0; for(int j=0;j<plen[n];j++)if(path[n][j].c<0){path[n][j].c=0;path[n][j].l=255;} stamp(n,1); fprintf(stderr,"GND 마무리: 따로 남은 무리 %d\n",unr[n]);}
  f=fopen(av[2],"w"); fprintf(f,"B %d\n",best);
  for(int n=1;n<=NN;n++){ if(unr[n])fprintf(f,"U %d %d\n",n,unr[n]); int cf=0; for(int j=0;j<plen[n];j++){Cell*q=&path[n][j]; if(q->l==255)continue; if(q->via?occv[q->c]>1:occ[q->w][q->l][q->c]>1){cf++; fprintf(f,"X %d %d %d %d\n",n,q->l,q->c%W,q->c/W);}}
    int p=-1; for(int j=0;j<plen[n];j++){Cell*q=&path[n][j]; if(q->l==255){p=-1;continue;} if(q->via){fprintf(f,"V %d %d %d\n",n,q->c%W,q->c/W);continue;}
      if(p>=0&&path[n][p].l==q->l&&path[n][p].c!=q->c){Cell*a=&path[n][p]; double ha=hw[a->w],hb=hw[q->w]; fprintf(f,"S %d %d %d %d %d %d %d\n",n,q->l,ha<hb?a->w:q->w,a->c%W,a->c/W,q->c%W,q->c/W);} p=j;} }
  fclose(f); return 0; }
