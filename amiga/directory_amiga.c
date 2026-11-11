/*
 * directory_amiga.c -- GLTron for AmigaOS: replaces
 * nebu/filesystem/directory.c (POSIX opendir/mkdir) and findpath.c.
 *
 * readDirectoryContents lists the entries of a drawer -- files and drawers,
 * names not starting with '.' -- whose names start with prefix, in nebu's
 * list form: the last node is empty (next == NULL, no data). GLTron uses
 * it for the artpacks (drawers in art/) and the music (files in music/).
 *
 * Copyright (C) 2026 Marcus Gerards. Part of GLTron for AmigaOS; licensed
 * like GLTron itself: GNU GPL version 2 or later (see COPYING).
 */

#include "base/nebu_types.h"

#include <exec/types.h>
#include <exec/memory.h>
#include <dos/dos.h>
#include <proto/exec.h>
#include <proto/dos.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

List *readDirectoryContents(const char *dirname, const char *prefix)
{
	List *l, *p;
	BPTR lock;
	struct FileInfoBlock *fib;
	size_t len;
	char *name;

	l = (List *) malloc(sizeof(List));
	if (l == NULL)
		return NULL;
	p = l;
	p->next = NULL;
	p->data = NULL;

	fib = AllocDosObject(DOS_FIB, NULL);
	if (fib == NULL)
		return l;
	lock = Lock((CONST_STRPTR) dirname, SHARED_LOCK);
	if (lock == 0) {
		fprintf(stderr, "warning: cannot open directory '%s'\n", dirname);
		FreeDosObject(DOS_FIB, fib);
		return l;
	}
	if (Examine(lock, fib) && fib->fib_DirEntryType > 0) {
		while (ExNext(lock, fib)) {
			/* files AND drawers, as upstream: the artpacks are drawers,
			 * the music list filters files itself (fileExists) */
			if (fib->fib_FileName[0] == '.')
				continue;
			if (prefix != NULL && strncmp(fib->fib_FileName, prefix, strlen(prefix)) != 0)
				continue;
			len = strlen(fib->fib_FileName) + 1;
			name = malloc(len);
			p->next = (List *) malloc(sizeof(List));
			if (name == NULL || p->next == NULL) {
				free(name);
				free(p->next);
				p->next = NULL;
				break;
			}
			memcpy(name, fib->fib_FileName, len);
			p->data = name;
			p = p->next;
			p->next = NULL;
			p->data = NULL;
		}
	}
	UnLock(lock);
	FreeDosObject(DOS_FIB, fib);
	return l;
}

void makeDirectory(const char *name)
{
	BPTR lock;

	lock = Lock((CONST_STRPTR) name, SHARED_LOCK);
	if (lock != 0) {
		UnLock(lock);
		return;
	}
	lock = CreateDir((CONST_STRPTR) name);
	if (lock == 0)
		fprintf(stderr, "cannot create drawer '%s' (error %ld)\n", name, (long) IoErr());
	else
		UnLock(lock);
}

/* findpath.c's chdir to the program's drawer: the Amiga paths start with
 * PROGDIR: (src/filesystem/path.c), nothing to do */
void goto_installpath(const char *argv0)
{
	(void) argv0;
}
