/*  Copyright 1992 John Bovey, University of Kent at Canterbury.
 *
 *  You can do what you like with this source code as long as
 *  you don't try to make money out of it and you include an
 *  unaltered copy of this message (including the copyright).
 *
 * This module has been heavily modifiedby R. Nation
 * (nation@rocket.sanders.lockheed.com).
 * No additional restrictions are applied
 *
 * As usual, the author accepts no responsibility for anything, nor does
 * he guarantee anything whatsoever.
 */

/* LICENSE changed: all authors including but not limited to John Bovey
 * aggreed to distribute their code under the terms of the GPL
 */

/* @(#)command.h	1.1 14/7/92 (UKC) */

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#define ESCAPE 1
#define BIT 2

void tty_set_size(int,int,int);
void init_command(unsigned char *,unsigned char **);
void send_string(unsigned char *,int);
void kvt_flush_pending(void);	/* [KDE1 Revival 2026] 续发 send_string 因 EAGAIN 排队的字节（pty 可写时由 main.C 调用） */
void cprintf(unsigned char *,...);
/* get to handle.   Matthias */ 
void handle_token(unsigned char);
void process_robs_sequence(void);

typedef struct __KEYSET {
        const char *home, *end,         /* home and end keys */
                *cu, *cd, *cl, *cr,     /* cursor keys */
                *ins, *del,             /* insert and delete keys */
                *bs,                    /* backspace key */
                *name;                  /* key set name */
} keyset;

