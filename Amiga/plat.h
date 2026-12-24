#ifndef PLAT_H
#define PLAT_H
#ifdef __cplusplus
extern "C" {
#endif
enum { PLAT_MOVE, PLAT_DOWN, PLAT_UP, PLAT_KEY, PLAT_KEYUP };
struct plat_event { int type, x, y, key, repeat; char text[4]; };
int plat_event(struct plat_event *e);
void plat_present(const unsigned char *px, unsigned char (*pal)[3], int newpal);
void plat_mouse(int *x, int *y); int plat_mods(void); void plat_wait(void); unsigned long plat_micros(void);
#ifdef __cplusplus
}
#endif
#endif
