//
// Created by pat20 on 25.11.2025.
//

#include "file_reader.h"
#include "tested_declarations.h"
#include "rdebug.h"
#include "tested_declarations.h"
#include "rdebug.h"
#include "tested_declarations.h"
#include "rdebug.h"


struct clusters_chain_t *get_chain_fat16(const void *const buffer, size_t size, uint16_t first_cluster) {
    if (!buffer || size <= 0) {
        return NULL;
    }
    uint64_t max_cluster_index = (size / sizeof(uint16_t));
    if (first_cluster >= max_cluster_index) {
        return NULL;
    }
    clusters_chain_t *output = calloc(1, sizeof(clusters_chain_t));
    if (!output) {
        return NULL;
    }
    output->clusters = NULL;

    uint16_t *buffer_pointer = (uint16_t *) buffer;
    uint16_t iterator = first_cluster;
    while (iterator < 0xFFF8 && output->size < max_cluster_index) {

        uint16_t *temp_ptr = realloc(output->clusters, (output->size + 1) * sizeof(uint16_t));
        if (!temp_ptr) {
            free(output->clusters);
            free(output);
            return NULL;
        }

        output->clusters = temp_ptr;
        output->clusters[output->size] = iterator;
        output->size++;

        uint16_t next_cluster = buffer_pointer[iterator];

        if (next_cluster < 0xFFF8 && next_cluster >= max_cluster_index) {
            free(output->clusters);
            free(output);
            return NULL;
        }
        iterator = next_cluster;
    }

    if (output->size == 0) {
        free(output->clusters);
        free(output);
        return NULL;
    }
    return output;

}


int fat_name_cmp(const char *name_from_disk, const char *name_from_user) {
    char converted_name[13];
    int i, j = 0;
    //compare folder names
    for (i = 0; i < 8; i++) {
        if (name_from_disk[i] != ' ') {
            converted_name[j++] = name_from_disk[i];
        }
    }
    //8-th is not empty - file'
    if (name_from_disk[8] != ' ') {
        converted_name[j++] = '.';
        for (i = 8; i < 11; i++) {
            if (name_from_disk[i] != ' ') {
                converted_name[j++] = name_from_disk[i];
            }
        }
    }

    converted_name[j] = '\0';

    return strcasecmp(converted_name, name_from_user);
}


struct file_t *file_open(struct volume_t *pvolume, const char *file_name) {
    if (!pvolume || !pvolume->pdisk || !pvolume->pdisk->fptr || !file_name) {
        errno = EFAULT;
        return NULL;
    }
    file_t *output = calloc(1, sizeof(file_t));
    if (!output) {
        errno = ENOMEM;
        return NULL;
    }
    output->pvolume = pvolume;
    output->position = 0;

    char * temp_dir_path = strdup(file_name);
    if(!temp_dir_path){
        free(output);
        errno = ENOMEM;
        return NULL;
    }
    dir_t * temp_dir = NULL;
    char * part_name_buffer = strrchr(temp_dir_path, '\\');
    if(part_name_buffer){
        *part_name_buffer = '\0';
        part_name_buffer++;
        temp_dir = dir_open(pvolume,temp_dir_path);
    }

    uint32_t root_dir_size_in_sectors = pvolume->super_sector.max_files_number_in_root_director * sizeof(file_dir_struct_t) / PHYSICAL_SECTOR_SIZE;
    uint8_t read_buffer[PHYSICAL_SECTOR_SIZE];

    //jeżeli zwrocony katalog nie ma łańcucha klastrów
    uint8_t check_flag = 0;
    if(!temp_dir || !temp_dir->clusters_chain || !part_name_buffer){
        for(uint32_t i = 0; i<root_dir_size_in_sectors  && !check_flag; i++){
            for (int j = 0; j < (int)(PHYSICAL_SECTOR_SIZE / sizeof(file_dir_struct_t)) && !check_flag; ++j) {
                if(disk_read(pvolume->pdisk,pvolume->root_dir_start_lba + i,read_buffer,1) != 1){
                    free(temp_dir_path);
                    free(output);
                    return NULL;
                }

                file_dir_struct_t *entry = (file_dir_struct_t *) (read_buffer + (sizeof(file_dir_struct_t) * j));
                if ((uint8_t) entry->name[0] == 0x00 || (uint8_t) entry->name[0] == 0xE5) {
                    continue;
                }

                if (fat_name_cmp(entry->name, file_name) == 0) {
                    memcpy(&output->file_dir_struct, entry, sizeof(file_dir_struct_t));
                    check_flag = 1;
                    break;
                }
            }
        }
    }else{

        dir_entry_t temp_dir_entry;
        while(dir_read(temp_dir,&temp_dir_entry) == 0){
            if(fat_name_cmp(temp_dir_entry.dir_struct.name, part_name_buffer) == 0){
                output->file_dir_struct = temp_dir_entry.dir_struct;
                check_flag = 1;
                break;
            }
        }

    }

    if (check_flag == 0) {
        errno = ENOENT;
        free(temp_dir_path);
        free(output);
        return NULL;
    }

    if (output->file_dir_struct.attributes & 0x08 || output->file_dir_struct.attributes & 0x10) {
        if(temp_dir){
            dir_close(temp_dir);
        }
        free(temp_dir_path);
        free(output->clusters_chain);
        free(output);
        errno = EISDIR;
        return NULL;
    }

    uint8_t *fat_table = (uint8_t *) calloc(pvolume->super_sector.fat_size_in_sectors, PHYSICAL_SECTOR_SIZE);
    if (!fat_table) {
        free(output);
        if(temp_dir) free(temp_dir);
        free(temp_dir_path);
        errno = ENOMEM;
        return NULL;
    }

    if (disk_read(pvolume->pdisk, pvolume->fat1_start, fat_table, pvolume->super_sector.fat_size_in_sectors) !=(int) (pvolume->super_sector.fat_size_in_sectors)) {
        free(output);
        free(fat_table);
        if(temp_dir) free(temp_dir);
        free(temp_dir_path);
        return NULL;
    }

    uint32_t first_cluster_number =((uint32_t) output->file_dir_struct.cluster_high << 16) | output->file_dir_struct.cluster_low;

    output->clusters_chain = get_chain_fat16(fat_table,PHYSICAL_SECTOR_SIZE * pvolume->super_sector.fat_size_in_sectors, first_cluster_number);

    if (!output->clusters_chain) {
        free(fat_table);
        free(output);
        errno = ENOMEM;
        return NULL;
    }
    dir_close(temp_dir);
    free(temp_dir_path);
    free(fat_table);
    return output;
}


int file_close(struct file_t *stream) {
    if (!stream || !stream->pvolume || !stream->pvolume->pdisk) {
        errno = EFAULT;
        return -1;
    }
    if (stream->clusters_chain && stream->clusters_chain->clusters) {
        free(stream->clusters_chain->clusters);
    }
    if (stream->clusters_chain) {
        free(stream->clusters_chain);
    }

    free(stream);
    return 0;
}


size_t file_read(void *ptr, size_t size, size_t nmemb, struct file_t *stream) {
    if (!ptr || !stream || !stream->pvolume || !stream->pvolume->pdisk ||
        !stream->clusters_chain || !stream->clusters_chain->clusters) {
        errno = EFAULT;
        return -1;
    }

    size_t total_bytes_to_read = size * nmemb;
    if (total_bytes_to_read == 0) return 0;

    if (stream->position + total_bytes_to_read > stream->file_dir_struct.size) {
        total_bytes_to_read = stream->file_dir_struct.size - stream->position;
    }

    if (total_bytes_to_read == 0) return 0;

    uint8_t sectors_per_cluster = stream->pvolume->super_sector.sectors_per_cluster;
    uint32_t cluster_size = PHYSICAL_SECTOR_SIZE * sectors_per_cluster;

    lba_t data_start_lba = stream->pvolume->data_start_lba;
    uint8_t sector_buffer[PHYSICAL_SECTOR_SIZE];

    uint8_t *user_buffer_ptr = (uint8_t *) ptr;
    size_t bytes_read_so_far = 0;

    while (bytes_read_so_far < total_bytes_to_read) {
        uint32_t cluster_index = stream->position / cluster_size;

        if (cluster_index >= stream->clusters_chain->size) {
            break;
        }

        uint16_t current_cluster = stream->clusters_chain->clusters[cluster_index];
        uint32_t offset_in_cluster = stream->position % cluster_size;
        uint32_t offset_in_sector = stream->position % PHYSICAL_SECTOR_SIZE;
        size_t current_to_read = total_bytes_to_read - bytes_read_so_far;
        size_t left_in_sector = PHYSICAL_SECTOR_SIZE - offset_in_sector;
        if (current_to_read > left_in_sector) {
            current_to_read = left_in_sector;
        }
        uint32_t sector_index_in_cluster = offset_in_cluster / PHYSICAL_SECTOR_SIZE;
        lba_t sector_to_read = data_start_lba + ((current_cluster - 2) * sectors_per_cluster) + sector_index_in_cluster;
        if (disk_read(stream->pvolume->pdisk, sector_to_read, sector_buffer, 1) != 1) {
            errno = ERANGE;
            return -1;
        }

        memcpy(user_buffer_ptr + bytes_read_so_far, sector_buffer + offset_in_sector, current_to_read);
        stream->position += current_to_read;
        bytes_read_so_far += current_to_read;
    }

    return bytes_read_so_far / size;
}


int32_t file_seek(struct file_t *stream, int32_t offset, int whence) {
    if (!stream) {
        errno = EFAULT;
        return -1;
    }

    int32_t new_pos = 0;

    switch (whence) {
        case SEEK_SET:
            new_pos = offset;
            break;
        case SEEK_CUR:
            new_pos = stream->position + offset;
            break;
        case SEEK_END:
            new_pos = (int32_t) stream->file_dir_struct.size + offset;
            break;
        default:
            errno = EINVAL;
            return -1;
    }

    if (new_pos < 0 || new_pos > (int32_t) stream->file_dir_struct.size) {
        errno = EINVAL;
        return -1;
    }

    stream->position = new_pos;
    return new_pos;
}


