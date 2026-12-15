#include "../tools/winusb/art.h"
int main(void){
 cairo_surface_t*s=cairo_image_surface_create(CAIRO_FORMAT_RGB24,1920,536);
 c=cairo_create(s);cairo_scale(c,2,2);
 box(0,0,960,268,0,INK,1);
 cairo_save(c);cairo_translate(c,746,135);cairo_scale(c,3.45,3.2);ink(1,0x29243c,1.05);cairo_restore(c);
 star(64,61,19,.18,LIME);
 txt(99,67,15,LILAC,3,"XP-PEN   /   STAR 03 V2");
 txt(43,159,82,SNOW,2,"Star03 HUB");
 txt(49,212,21,0xd1cce1,0,"Custom firmware for pen tablets");
 tablet(730,166,.59,-.29,.84,1,17,.37);
 cairo_surface_write_to_png(s,"banner.png");
}
