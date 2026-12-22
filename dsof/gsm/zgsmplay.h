/* zgsmplay - a real-time curses interface for playing gsm files.
 * Copyright (C) 1995 Russell Marks. See zgsmplay.c for license details.
 *
 * zgsmplay.h
 */

extern void clearscreen();
extern int gsmplay();
extern void stashcursor();
extern char filename[];


extern int ttyfd,sgres,pic_incr,autorepeat;
