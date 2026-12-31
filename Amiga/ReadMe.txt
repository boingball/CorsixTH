CorsixTH for the Amiga - a try-out, 31 December 2026
==============================================

This is Theme Hospital, through the CorsixTH engine, on an Amiga with AGA
or a graphics card.
It is an experiment: expect it to be slow, and very slow on a 68030.

You need: AmigaOS 3.x, AGA or a graphics card, a 68030 or better (the
faster the better), 64 MB of Fast RAM, and your own copy of Theme Hospital.
No game files are in here.
CorsixTH is for a 68060, 68040 or PiStorm with FPU, CorsixTH.nofpu for any
68020 or better without one.

1. Copy these drawers of your Theme Hospital (the GOG version has them)
   into the drawer HOSP:
       ANIMS DATA DATAM INTRO LEVELS QDATA QDATAM SOUND
2. Open a Shell, go to this drawer (CD) and type:
       Stack 1000000
       CorsixTH
   The first screen takes a while to come: the program reads several
   hundred files. The Shell window prints the time of each 50 pictures.
3. Leave with Exit in the main menu.

It uses the graphics card (Picasso96 or CyberGraphX, PiStorm too) if your
Workbench is on it or there is no AGA, and AGA otherwise. To choose:
       SetEnv SAVE CORSIXTH_DISPLAY RTG       (or AGA)
The card needs an 8-bit screen mode of 640x480 or larger.

It also runs from a drive that can't be written to, such as a read-only
network share. Settings and saved games then go to RAM:CorsixTH, so copy
them to a disk before you switch off. To choose the drawer yourself:
       SetEnv SAVE CORSIXTH_HOME Work:TH

The game saves itself on the first day of each month. It stops for some
seconds then and the pointer shows "zzz": just wait. To do without,
set autosave_frequency = 0 in the file config.txt.

Sound effects and speech play through Paula. They need the file
SOUND/DATA/SOUND-0.DAT of the game in HOSP, and each sound is read from
it when it is first heard. To switch them off, use the game's options, or
set audio = false in the file config.txt.

New in try-out 22: much shorter waits. The program gets to the menu in about
two thirds of the time, and a new game starts in about a quarter of it (both
measured on an emulated 68060). Saved games stay the same.

New in try-out 21: on AGA the screen itself now scrolls. The map is kept in
two pictures larger than the screen, so scrolling only draws what comes into
view. This takes 1.4 MB of Chip RAM, or less if there isn't so much; without
enough it scrolls as before. If the picture ever looks wrong, this goes back
to the old way (and please tell us):
       SetEnv CORSIXTH_SCROLL 0
Saving, and so the stop at the start of a month, takes well under half the
time. Saved games stay the same.

New in try-out 12: the films (the introduction, winning and losing a level,
the board between levels) and the picture behind the main menu. Click to
skip a film. A slow Amiga shows fewer of a film's pictures, but keeps time
with its sound. No films at all: movies = false in the file config.txt.
Only the introduction off: play_intro = false.

New in try-out 14: the music, made from the game's own AdLib instruments. It
needs SOUND/SAMPLE.AD and SOUND/MIDI of the game in HOSP, and 2 to 8 MB of
free memory for a tune. No music: play_music = false in config.txt. The
full-screen books have their own colours, and the films need far less work,
so more of their pictures are shown. At the end of a film the Shell says how
many ("Film: ..."); that line is useful to have as well.

Please send the "50 frames" lines from the Shell, with a hospital on
the screen, and the name of your accelerator.
