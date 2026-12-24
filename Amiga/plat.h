#ifndef PLAT_H
#define PLAT_H
#ifdef __cplusplus
extern "C" {
#endif
enum { PLAT_MOVE, PLAT_DOWN, PLAT_UP, PLAT_KEY, PLAT_KEYUP };
struct plat_event { int type, x, y, key, repeat; char text[4]; };
int plat_event(struct plat_event *e);
void plat_present(const unsigned char *px, unsigned char (*pal)[3], int newpal, int nbox, short (*box)[4]);
int plat_card(void); /* a graphics card, not AGA */
void plat_mouse(int *x, int *y); int plat_mods(void); void plat_wait(void); unsigned long plat_micros(void);
/* The mouse pointer is a hardware sprite: 0 for clear or 1 to 3 for each pixel, up to 64 wide, and those three colours. */
struct plat_pointer; struct plat_pointer *plat_pointer_new(const unsigned char *px, int w, int h, int hotx, int hoty, unsigned char (*rgb)[3]);
void plat_pointer_use(struct plat_pointer *p); void plat_pointer_free(struct plat_pointer *p); extern int shim_pointer_base;
#ifdef __cplusplus
}
#endif
#endif
