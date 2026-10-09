/* Finding things in the running game: --find, --dump, --hw-watch (debug.c). */
#pragma once

int  debug_arg(int argc, char** argv, int i);   /* argv entries taken, or 0 */
void debug_start(void);                          /* on the game's thread, before entering it */
