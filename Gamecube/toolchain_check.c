/**
 * WiiStation - toolchain_check.c
 *
 * The bundled libogc2 (lightrec+Libogc2.zip, May 2023) allocates and fills
 * each thread's newlib state (struct _reent) itself, using the layout of the
 * newlib it was built with: 1096 bytes (calloc(1, 1096) in __libc_start_hook).
 *
 * devkitPPC r45 and later ship newlib 4.4, whose struct _reent is 288 bytes
 * with different fields. Mixed together they link only with workarounds and
 * the result corrupts memory as soon as threads and stdio are used (crash
 * when loading a game). Fail the build instead.
 *
 * Use the toolchain of the nightly builds: the devkitpro/devkitppc:20220821
 * image (see Docs/Building.md).
 *
 * This program is free software; you can redistribute it and/
 * or modify it under the terms of the GNU General Public Li-
 * cence as published by the Free Software Foundation; either
 * version 2 of the Licence, or any later version.
**/

#include <reent.h>

_Static_assert(sizeof(struct _reent) == 1096,
	"devkitPPC's newlib does not match the bundled libogc2 (struct _reent size). "
	"Build with devkitPPC 20220821 (docker image devkitpro/devkitppc:20220821), see Docs/Building.md");
