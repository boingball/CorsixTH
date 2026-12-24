CorsixTH for the Amiga - first try-out, 24 December 2026
========================================================

This is Theme Hospital, through the CorsixTH engine, on an AGA Amiga.
It is an experiment: expect it to be slow on a real 68060.

You need: AmigaOS 3.x, AGA, a 68060 with its libraries (or a PiStorm set
to a 68040 or 68060 with FPU), 64 MB of Fast RAM, and your own copy of
Theme Hospital. No game files are in here.

1. Copy these drawers of your Theme Hospital (the GOG version has them)
   into the drawer HOSP:   ANIMS DATA DATAM LEVELS QDATA QDATAM SOUND
2. Open a Shell, go to this drawer (CD) and type:
       Stack 1000000
       CorsixTH
   The first screen takes a while to come: the program reads several
   hundred files. The Shell window prints the time of each 50 pictures.
3. Leave with Exit in the main menu.

It also runs from a drive that can't be written to, such as a read-only
network share. Settings and saved games then go to RAM:CorsixTH, so copy
them to a disk before you switch off. To choose the drawer yourself:
       SetEnv SAVE CORSIXTH_HOME Work:TH

Not there yet: sound, music, films, the picture behind the main menu,
and the right colours for the full-screen books.

Please send the "50 frames" lines from the Shell, with a hospital on
the screen, and the name of your accelerator.
