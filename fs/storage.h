#ifndef AICORE_STORAGE_H
#define AICORE_STORAGE_H
#include "vfs.h"
#include "pmm.h"
#define CACHE_SLOTS 8u
typedef struct {BlockDevice dev;uint64_t tag[CACHE_SLOTS],hits,misses;unsigned valid;unsigned char data[CACHE_SLOTS][512];} BlockCache;
BlockDevice block_cache(BlockCache*,BlockDevice);
int nvme_open(BlockDevice*,Pmm*);
int gpt_partition(BlockDevice,uint64_t*,uint64_t*);
typedef struct {BlockDevice dev;uint64_t base,fat,data;uint32_t clusters,first,bytes,spc;} FatFile;
int fat_model(FatFile*,BlockDevice,uint64_t,uint64_t);
int fat_read(const FatFile*,uint64_t,void*,size_t);
/* Fixed file overwrite only; no FAT allocation or directory modification. */
int fat_write(const FatFile*,uint64_t,const void*,size_t);
#endif
