/* NetHack 3.6	nhfile.h */
/* NetHack may be freely redistributed.  See license for details. */

/* File I/O names used by the data-file and score-file code.  The RP6502
   build maps them to its native file layer (rp6502file.h) to save RAM;
   other ports use stdio. */

#ifndef NHFILE_H
#define NHFILE_H

#include <stdio.h>

#ifdef RP6502
#include "rp6502file.h"
#define NHFILE RP6502FILE
#define nh_fopen rp6502_fopen
#define nh_fclose rp6502_fclose
#define nh_fread rp6502_fread
#define nh_fwrite rp6502_fwrite
#define nh_fgets rp6502_fgets
#define nh_fgetc rp6502_fgetc
#define nh_fseek rp6502_fseek
#define nh_ftell rp6502_ftell
#define nh_rewind rp6502_rewind
#define nh_fprintf rp6502_fprintf
#define nh_fflush rp6502_fflush
#else
#define NHFILE FILE
#define nh_fopen fopen
#define nh_fclose fclose
#define nh_fread fread
#define nh_fwrite fwrite
#define nh_fgets fgets
#define nh_fgetc fgetc
#define nh_fseek fseek
#define nh_ftell ftell
#define nh_rewind rewind
#define nh_fprintf fprintf
#define nh_fflush fflush
#endif

#endif /* NHFILE_H */
