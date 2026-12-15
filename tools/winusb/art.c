#include "art.h"
int main(){
 cairo_surface_t*s=cairo_image_surface_create(CAIRO_FORMAT_RGB24,832,1216);c=cairo_create(s);cairo_scale(c,2,2);cover(1);cairo_surface_write_to_png(s,"cover.png");
}
