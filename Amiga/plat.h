#ifndef PLAT_H
#define PLAT_H
#ifdef __cplusplus
extern "C" {
#endif
enum { PLAT_MOVE, PLAT_DOWN, PLAT_UP, PLAT_KEY, PLAT_KEYUP };
struct plat_event { int type, x, y, key, repeat; char text[4]; };
int plat_event(struct plat_event *e);
void plat_present(const unsigned char *px, unsigned char (*pal)[3], int newpal, int nbox, short (*box)[4]);
extern int shim_slidx, shim_slidy; /* the map moved by this many pixels since the last picture; else 0 */
int plat_card(void); /* a graphics card, not AGA */
void plat_mouse(int *x, int *y); int plat_mods(void); void plat_wait(void); unsigned long long plat_millis(void); unsigned long plat_micros(void);
/* The mouse pointer is a hardware sprite: 0 for clear or 1 to 3 for each pixel, up to 64 wide, and those three colours. */
struct plat_pointer; struct plat_pointer *plat_pointer_new(const unsigned char *px, int w, int h, int hotx, int hoty, unsigned char (*rgb)[3]);
void plat_pointer_use(struct plat_pointer *p); void plat_pointer_free(struct plat_pointer *p); extern int shim_pointer_base;
/* Films of 320 pixels a line have a screen of their own on AGA, 320x240 with 256 colours: a quarter of the work. The film's
   h lines are spread over its 240 rows; x0 and x1 say what changed in each band of four lines. whole: all of it is new.
   0: there is no such screen. px NULL puts the game's screen back in front. */
int plat_film(const unsigned char *px, int h, const short *x0, const short *x1, unsigned char (*pal)[3], int newpal, int whole);
extern int shim_filming; /* the game's screen shows a film, with the film's colours: 1, or 2 if something is drawn over it */
unsigned long plat_memory(void); /* free Fast RAM in bytes */
/* Sound effects: the function fills two buffers with the upper eight and the next six bits; it runs in another process. */
#define PLAT_SOUND_LEN 1024
typedef void (*plat_mix)(signed char *hi, signed char *lo, int n);
#ifdef __amigaos__
int plat_sound_open(plat_mix f); void plat_sound_close(void); void plat_sound_lock(void); void plat_sound_unlock(void);
#endif
#ifdef __cplusplus
}
#endif
#endif
