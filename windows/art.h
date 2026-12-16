#include <cairo.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define LILAC 0xb8a6ff
#define INK 0x14131a
#define LIME 0xd6ff58
#define SNOW 0xf7f6fa
static cairo_t *c;
static double clamp(double v){return fmin(1,fmax(0,v));}
static double ease(double v){v=clamp(v);return v*v*(3-2*v);}
static void color(int k,double a){cairo_set_source_rgba(c,(k>>16)/255.,((k>>8)&255)/255.,(k&255)/255.,a);}
static void rr(double x,double y,double w,double h,double r){
 cairo_new_path(c);cairo_arc(c,x+w-r,y+r,r,-M_PI/2,0);cairo_arc(c,x+w-r,y+h-r,r,0,M_PI/2);cairo_arc(c,x+r,y+h-r,r,M_PI/2,M_PI);cairo_arc(c,x+r,y+r,r,M_PI,1.5*M_PI);cairo_close_path(c);
}
static void box(double x,double y,double w,double h,double r,int k,double a){
 rr(x,y,w,h,r);color(k,a);cairo_fill(c);}
static void stop(cairo_pattern_t*p,double t,int col){
 cairo_pattern_add_color_stop_rgb(p,t,(col>>16)/255.,((col>>8)&255)/255.,(col&255)/255.);}
static void paint(cairo_pattern_t*p){cairo_set_source(c,p);cairo_fill(c);cairo_pattern_destroy(p);}
static void txt(double x,double y,double sz,int k,int bold,const char *s){
 cairo_select_font_face(c,bold==2?"Fira Sans ExtraBold":bold==3?"DejaVu Sans Mono":"Fira Sans",0,bold==1?1:0);cairo_set_font_size(c,sz);color(k,1);cairo_move_to(c,x,y);cairo_show_text(c,s);}
static void star(double x,double y,double r,double a,int col){
 cairo_save(c);cairo_translate(c,x,y);cairo_rotate(c,a);
 for(int i=0;i<8;i++){box(-r*.125,-r,r*.25,r,0,col,1);cairo_rotate(c,M_PI*.25);}cairo_restore(c);}
static void pos(double t,double*x,double*y){
 const double p[][2]={{-92,47},{-74,-45},{75,-82},{5,-34},{-88,27},{-60,94},{28,19},{104,-41},{37,62},{85,22}};
 double s=clamp(t)*3;int i=s>=3?2:(int)s;s-=i;double u=1-s;
 const double (*q)[2]=p+3*i;
 *x=u*u*u*q[0][0]+3*u*u*s*q[1][0]+3*u*s*s*q[2][0]+s*s*s*q[3][0];
 *y=u*u*u*q[0][1]+3*u*u*s*q[1][1]+3*u*s*s*q[2][1]+s*s*s*q[3][1];}
static void ink(double progress,int k,double size){
 double x,y;pos(0,&x,&y);
 cairo_set_line_cap(c,CAIRO_LINE_CAP_ROUND);
 for(int j=1;j<=240*progress;j++){
 double t=j/240.,a,b;pos(t,&a,&b);
 cairo_move_to(c,x,y);cairo_line_to(c,a,b);color(k,1);
 cairo_set_line_width(c,size*(1+8*pow(fabs(sin(t*8.9+.15)),1.7))*pow(1-t*.88,.4));cairo_stroke(c);x=a;y=b;
 }}
static void pen(double x,double y,double angle,double lift){
 cairo_save(c);cairo_translate(c,x,y-lift);cairo_rotate(c,angle);
 for(int i=0;i<8;i++)box(-8-i*.8+lift*.1,-216-i+lift*.35+14,16+i*1.6,206+i*2,7,0x070617,.036);
 box(-1.6,-13,3.2,13,1,0x15141c,1);
 cairo_move_to(c,-9,-30);cairo_line_to(c,-3,-6);cairo_line_to(c,3,-6);cairo_line_to(c,9,-30);cairo_close_path(c);
 cairo_pattern_t*g=cairo_pattern_create_linear(-8,0,9,0);stop(g,0,0x151421);stop(g,.35,0x77758a);stop(g,1,0x080812);paint(g);
 rr(-9,-230,18,206,8);g=cairo_pattern_create_linear(-9,0,9,0);stop(g,0,0x282834);stop(g,.09,0x77758a);stop(g,.35,0x373647);stop(g,.8,0x0a0911);stop(g,1,0x282638);paint(g);
 box(-9,-203,18,2,0,LIME,1);box(-5,-109,7,54,3,0x0b0a12,1);box(-4,-108,5,51,2,0x33323c,1);box(-4,-80,6,2,0,INK,1);
 cairo_restore(c);}
static void tablet(double cx,double cy,double scale,double tilt,double squeeze,double pct,double lift,double angle){
 cairo_save(c);cairo_translate(c,cx,cy);cairo_rotate(c,tilt);
 cairo_matrix_t m={1,0,.18,squeeze,0,0};cairo_transform(c,&m);cairo_scale(c,scale,scale);
 for(int j=0;j<20;j++)box(-175-j*.9, -86-j*.7,350+j*1.8,204+j*1.4,12+j*.5,0x170e39,.023);
 box(-180,-94,360,210,13,0x0a0a0e,1);box(-180,-97,360,210,13,0x2f2d3b,1);box(-180,-100,360,210,13,0x0b0a11,1);
 box(-180,-105,360,210,13,0x858398,1);rr(-179.4,-104,358.8,209,12);
 cairo_pattern_t*g=cairo_pattern_create_linear(-110,-136,26,118);stop(g,0,0x464655);stop(g,.4,0x292933);stop(g,1,0x101017);paint(g);
 box(-172,-98,40,195,8,0x0c0c12,.56);
 for(int j=0;j<8;j++){double y=-87+20*j+(j>=4?19:0);
 box(-166,y,28,15,3,0x656476,1);box(-166,y-.9,28,15,3,0x05050b,1);
 rr(-165,y,26,12,2);g=cairo_pattern_create_linear(0,y,0,y+12);stop(g,0,0x434452);stop(g,.5,0x24242e);stop(g,1,0x14141a);paint(g);}
 box(-164,-1,24,2,1,LIME,1);
 cairo_save(c);cairo_translate(c,22,0);
 for(int j=0;j<4;j++){cairo_save(c);cairo_scale(c,j&1?1:-1,j&2?1:-1);box(118,80,13,1,0,0xe6e4f4,.7);box(130,68,1,13,0,0xe6e4f4,.7);cairo_restore(c);}
 for(int i=-10;i<=10;i++)for(int j=-6;j<=6;j++)box(i*12,j*12,.9,.9,0,0xffffff,.22);
 ink(pct,LIME,1.06);
 cairo_restore(c);txt(116,97,7,0xaaa8b5,1,"STAR 03");
 if(pct<0){cairo_restore(c);return;}
 double x,y;pos(pct,&x,&y);x+=22;
 cairo_user_to_device(c,&x,&y);cairo_restore(c);cairo_device_to_user(c,&x,&y);
 cairo_save(c);cairo_translate(c,x,y);cairo_scale(c,scale,scale);pen(0,0,angle,lift);cairo_restore(c);
}
static void cover(double amount){
 box(0,0,416,608,0,LILAC,1);
 for(int i=0;i<15;i++)for(int j=0;j<23;j++)box(12+28*i,10+27*j,1,1,0,0x392691,.26);
 star(44,47,15,0,INK);txt(70,54,21,INK,1,"Star03 HUB");
 txt(312,52,12,INK,3,"WIN / 64");
 cairo_save(c);cairo_translate(c,192,299);cairo_rotate(c,-.42);cairo_scale(c,3.7,3.9);ink(1,0xa38aed,1.2);cairo_restore(c);
 tablet(207,311,.885,-.34,.86,amount,9, .27);
 txt(27,535,42,INK,2,"Star 03 V2");txt(30,566,17,INK,0,"XP-Pen  /  UGEE M708 V2");
 star(355,536,27,.29,INK);
}
