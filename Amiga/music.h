#ifndef CTH_MUSIC_H
#define CTH_MUSIC_H
/* Music with the sounds of an AdLib card: see music.cpp */
#include <cstddef>
struct Score;
bool music_bank(const unsigned char *data, std::size_t size); /* the game's file SAMPLE.AD */
Score *music_load(const unsigned char *midi, std::size_t size); /* NULL: it isn't a MIDI file, or there are no instruments */
bool music_start(Score *s); /* from the beginning; false if there isn't enough memory */
void music_forget(Score *s); /* its notes, to have their memory back */
void music_free(Score *s); unsigned long music_bytes(Score *s);
bool music_mix(Score *s, int *sum, int n, int gain); /* false at the end of the tune */
#endif
