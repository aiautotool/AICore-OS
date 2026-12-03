#ifndef AICORE_WORKSPACE_H
#define AICORE_WORKSPACE_H
#include "vfs.h"
/* Dedicated experimental data disk, not a FAT writer or system partition. */
#define WS_SECTORS 128u
#define WS_FILES 8u
#define WS_NAME 64u
#define WS_TEXT 1976u
#define WS_RECORD_SECTORS 4u
#define WS_BANK_SECTORS (WS_FILES*WS_RECORD_SECTORS)
typedef struct {uint32_t state,len;char name[WS_NAME],text[WS_TEXT];} WsRecord;
_Static_assert(sizeof(WsRecord)==2048,"workspace record layout");
typedef struct {BlockDevice dev;WsRecord files[WS_FILES],stage[WS_FILES];uint64_t generation;unsigned bank,ready;} Workspace;
int ws_marker(const unsigned char*);
int ws_mount(Workspace*,BlockDevice);
int ws_save(Workspace*,unsigned,const char*,const char*,unsigned);
int ws_move(Workspace*,unsigned,unsigned);
int ws_copy(Workspace*,unsigned,const char*);
int ws_rename(Workspace*,unsigned,const char*);
int ws_free(const Workspace*);
#endif
