#ifndef AICORE_VFS_H
#define AICORE_VFS_H
#include <stdint.h>
#include <stddef.h>
typedef int (*BlockRead)(void*,uint64_t,unsigned char*);
typedef struct {BlockRead read;void*ctx;uint64_t sectors;int (*read_many)(void*,uint64_t,unsigned char*,unsigned);int (*write)(void*,uint64_t,const unsigned char*);int (*flush)(void*);} BlockDevice;
typedef struct {BlockDevice dev;uint64_t bytes;} AicFs;
/* AICFS1: read-only single-file volume model.ram; 512-byte sectors. */
int vfs_mount(AicFs*,BlockDevice);
int vfs_read(const AicFs*,uint64_t offset,void*,size_t bytes);
int ata_open(BlockDevice*);
/* Only a dedicated AICore workspace marker/geometry, QEMU TCG. */
int ata_workspace_open(BlockDevice*);
int virtio_blk_open(BlockDevice*);
#endif
