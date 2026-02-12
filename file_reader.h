//
// Created by pat20 on 23.11.2025.
//
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <string.h>
typedef uint32_t lba_t;

#ifndef FAT16_PROJECT_FILE_READER_H_H
#define FAT16_PROJECT_FILE_READER_H_H
#define FAT16_END_OF_CLUSTER 0xFFF8
#define FAT16_BAD_CLUSTER 0xFFF7
#define FAT12_END_OF_CLUSTER 0xFFF
#define FAT12_BAD_CLUSTER 0xFF7
#define PHYSICAL_SECTOR_SIZE 512

typedef struct disk_t {
    FILE * fptr;
    lba_t sector_count;
}disk_t;


typedef struct super_sector_struct_t {
    uint8_t jmp_code[3];
    uint8_t name[8];
    uint16_t bytes_per_sector;
    uint8_t sectors_per_cluster;
    uint16_t reserved_area_size_in_sectors;
    uint8_t number_of_fat_tables;
    uint16_t max_files_number_in_root_director;
    uint16_t total_sectors_in_volume16;
    uint8_t media_type;
    uint16_t fat_size_in_sectors;
    uint16_t sectors_per_track;
    uint16_t number_of_heads;
    uint32_t partition_offset;
    uint32_t total_sectors_in_volume32;
    uint8_t drive_number;
    uint8_t reserved;
    uint8_t extended_loading_record_signature;
    uint32_t unique_volume_serial_number;
    uint8_t volume_name[11];
    uint8_t file_system_identifier[8];
}__attribute__((packed))super_sector_struct_t;


typedef struct volume_t {
    disk_t * pdisk;
    super_sector_struct_t super_sector;
    lba_t fat1_start;
    lba_t fat2_start;
    lba_t root_dir_start_lba;
    lba_t data_start_lba;
    uint8_t fat_type;
}volume_t;


//struktury potrzebne do odczytania wszystkich parametrów pliku/katalogu
struct date_struct_t{
    uint16_t day:5;
    uint16_t month:4;
    uint16_t year:7;
}__attribute__((packed));


struct time_struct_t{
    uint16_t second:5;
    uint16_t minute:6;
    uint16_t hour:5;
}__attribute__((packed));

//służy do odczytania wszystkich parametrów pliku/katalogu
typedef struct file_dir_struct_t {
    char name[11];
    uint8_t attributes;
    uint8_t reserved;
    uint8_t creation_time_high_res;
    struct time_struct_t creation_time;
    struct date_struct_t creation_date;
    struct date_struct_t last_access_date;
    uint16_t cluster_high;
    struct time_struct_t last_modification_time;
    struct date_struct_t last_modification_date;
    uint16_t cluster_low;
    uint32_t size;
}__attribute__((packed))file_dir_struct_t;


typedef struct clusters_chain_t {
    uint16_t *clusters;
    size_t size;
} clusters_chain_t;

typedef struct file_t {
    volume_t * pvolume;
    file_dir_struct_t file_dir_struct;
    clusters_chain_t * clusters_chain;
    int32_t position;
}file_t;

typedef struct dir_entry_t{
    char name[13];
    u_int32_t size;
    u_int8_t is_readonly:1;
    u_int8_t is_hidden:1;
    u_int8_t is_system:1;
    u_int8_t is_directory:1;
    u_int8_t is_archived:1;
    struct time_struct_t creation_time;
    struct date_struct_t creation_date;
    file_dir_struct_t dir_struct;
}dir_entry_t;


typedef struct dir_t{
    volume_t * pvolume;
    file_dir_struct_t dir_struct;
    clusters_chain_t * clusters_chain;
    int32_t position;
}dir_t;


//disk
struct disk_t* disk_open_from_file(const char* volume_file_name);
int disk_read(struct disk_t* pdisk, int32_t first_sector, void* buffer, int32_t sectors_to_read);
int disk_close(struct disk_t* pdisk);

//volumes
struct volume_t* fat_open(struct disk_t* pdisk, uint32_t first_sector);
int fat_close(struct volume_t* pvolume);

//files
int fat_name_cmp(const char* name_from_disk, const char* name_from_user);
struct clusters_chain_t *get_chain_fat16(const void * const buffer, size_t size, uint16_t first_cluster);
struct file_t* file_open(struct volume_t* pvolume, const char* file_name);
int file_close(struct file_t* stream);
size_t file_read(void *ptr, size_t size, size_t nmemb, struct file_t *stream);
int32_t file_seek(struct file_t* stream, int32_t offset, int whence);

//directories
struct dir_t* dir_open(struct volume_t* pvolume, const char* dir_path);
int dir_read(struct dir_t* pdir, struct dir_entry_t* pentry);
int dir_close(struct dir_t* pdir);





#endif //FAT16_PROJECT_FILE_READER_H_H
