// fat32.h

#ifndef FAT32_H
#define FAT32_H

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#pragma pack(push, 1)

typedef struct {
    uint8_t jump[3];
    char oem[8];
    uint16_t bytes_per_sector;
    uint8_t sectors_per_cluster;
    uint16_t reserved_sectors;
    uint8_t num_fats;
    uint16_t root_entries;
    uint16_t total_sectors16;
    uint8_t media;
    uint16_t fat_size16;
    uint16_t sectors_per_track;
    uint16_t num_heads;
    uint32_t hidden_sectors;
    uint32_t total_sectors32;
    uint32_t fat_size32;
    uint16_t ext_flags;
    uint16_t fs_version;
    uint32_t root_cluster;
    uint16_t fs_info;
    uint16_t backup_boot;
    uint8_t reserved[12];
    uint8_t drive_num;
    uint8_t nt_flags;
    uint8_t signature;
    uint32_t serial;
    char label[11];
    char fs_type[8];
    uint8_t boot_code[420];
    uint16_t boot_sign;
} FAT32BootSector;

typedef struct {
    char name[8];
    char ext[3];
    uint8_t attr;
    uint8_t nt;
    uint8_t create_time_tenths;
    uint16_t create_time;
    uint16_t create_date;
    uint16_t access_date;
    uint16_t first_cluster_hi;
    uint16_t modify_time;
    uint16_t modify_date;
    uint16_t first_cluster_lo;
    uint32_t file_size;
} DirectoryEntry;

#pragma pack(pop)

#define ATTR_READ_ONLY 0x01
#define ATTR_HIDDEN 0x02
#define ATTR_SYSTEM 0x04
#define ATTR_VOLUME 0x08
#define ATTR_DIRECTORY 0x10
#define ATTR_ARCHIVE 0x20
#define ATTR_LFN 0x0F

#define ENTRY_FREE 0x00
#define ENTRY_DELETED 0xE5

#define CLUSTER_FREE 0x00000000
#define CLUSTER_END 0x0FFFFFF8
#define CLUSTER_MASK 0x0FFFFFFF

typedef struct {
    FILE *file;
    FAT32BootSector boot;
    uint32_t *fat;
    uint32_t fat_entries;
    uint32_t fat_offset;
    uint32_t data_offset;
    uint32_t bytes_per_sector;
    uint32_t sectors_per_cluster;
    uint32_t root_cluster;
} FAT32Volume;

FAT32Volume* mount_fat32(const char* image_path);
void unmount_fat32(FAT32Volume* vol);
void list_directory(FAT32Volume* vol, const char* path);
int read_file(FAT32Volume* vol, const char* path, void** buffer, size_t* size);
int write_file(FAT32Volume* vol, const char* path, const void* data, size_t size);
int create_directory(FAT32Volume* vol, const char* path);

#endif // FAT32_H
