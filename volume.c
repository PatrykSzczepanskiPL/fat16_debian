//
// Created by pat20 on 25.11.2025.
//

#include "file_reader.h"
#include "tested_declarations.h"
#include "rdebug.h"
#include "tested_declarations.h"
#include "rdebug.h"


struct volume_t *fat_open(struct disk_t *pdisk, uint32_t first_sector) {
    if (!pdisk || !pdisk->fptr) {
        errno = EFAULT;
        return NULL;
    }

    volume_t *output = (volume_t *) calloc(1, sizeof(volume_t));
    if (!output) {
        errno = ENOMEM;
        return NULL;
    }
    output->pdisk = pdisk;

    uint8_t super_sector[512] = {0};

    if (disk_read(pdisk, (int32_t) first_sector, super_sector, 1) != 1) {
        free(output);
        return NULL;
    }

    //walidacja
    if (super_sector[PHYSICAL_SECTOR_SIZE - 2] != 0x55 || super_sector[PHYSICAL_SECTOR_SIZE - 1] != 0xAA) {
        free(output);
        errno = EINVAL;
        return NULL;
    }

    memcpy(&output->super_sector, super_sector, sizeof(super_sector_struct_t));

    int check_flag = 0;
    for (int i = 0; i < 8; i++) {
        const uint32_t allowed_sectors_per_clusters[8] = {1, 2, 4, 8, 16, 32, 64, 128};
        if (allowed_sectors_per_clusters[i] == output->super_sector.sectors_per_cluster) {
            check_flag = 1;
            break;
        }
    }

    if (check_flag == 0) {
        free(output);
        errno = EINVAL;
        return NULL;
    }
    if (output->super_sector.reserved_area_size_in_sectors <= 0) {
        free(output);
        errno = EINVAL;
        return NULL;
    }
    if (output->super_sector.number_of_fat_tables != 1 && output->super_sector.number_of_fat_tables != 2) {
        free(output);
        errno = EINVAL;
        return NULL;
    }
    if (output->super_sector.max_files_number_in_root_director * sizeof(file_dir_struct_t) % PHYSICAL_SECTOR_SIZE !=
        0) {
        free(output);
        errno = EINVAL;
        return NULL;
    }


    if ((output->super_sector.total_sectors_in_volume16 == 0 && output->super_sector.total_sectors_in_volume32 == 0) ||
        (output->super_sector.total_sectors_in_volume16 != 0 && output->super_sector.total_sectors_in_volume32 != 0)) {
        free(output);
        errno = EINVAL;
        return NULL;
    }

    uint32_t total_sectors = (output->super_sector.total_sectors_in_volume16 != 0) ?
                             output->super_sector.total_sectors_in_volume16 :
                             output->super_sector.total_sectors_in_volume32;

    uint32_t root_dir_sectors = ((output->super_sector.max_files_number_in_root_director * 32) +
                                 (PHYSICAL_SECTOR_SIZE - 1)) / PHYSICAL_SECTOR_SIZE;

    uint32_t fat_size = output->super_sector.number_of_fat_tables * output->super_sector.fat_size_in_sectors;

    uint32_t data_sectors =
            total_sectors - (output->super_sector.reserved_area_size_in_sectors + fat_size + root_dir_sectors);

    uint32_t total_clusters = data_sectors / output->super_sector.sectors_per_cluster;

    if (total_clusters < 4085) {
        output->fat_type = 12;
    } else {
        output->fat_type = 16;
    }

    if (output->fat_type != 16) {
        free(output);
        errno = EINVAL;
        return NULL;
    }

    //wpisanie geometrii woluminu;
    output->fat1_start = first_sector + (output->super_sector.reserved_area_size_in_sectors);
    output->fat2_start = output->fat1_start + output->super_sector.fat_size_in_sectors;
    output->root_dir_start_lba =
            output->fat1_start + (output->super_sector.fat_size_in_sectors * output->super_sector.number_of_fat_tables);
    output->data_start_lba = output->root_dir_start_lba + root_dir_sectors;
    if (output->super_sector.number_of_fat_tables == 2) {
        size_t fat_size_in_bytes = output->super_sector.fat_size_in_sectors * PHYSICAL_SECTOR_SIZE;

        uint8_t *fat1_table = (uint8_t *) calloc(1, fat_size_in_bytes);

        if (!fat1_table) {
            errno = ENOMEM;
            free(output);
            return NULL;
        }
        uint8_t *fat2_table = (uint8_t *) calloc(1, fat_size_in_bytes);
        if (!fat2_table) {
            errno = ENOMEM;
            free(fat1_table);
            free(output);
            return NULL;
        }

        if (disk_read(output->pdisk, output->fat1_start, fat1_table, output->super_sector.fat_size_in_sectors) !=
            (int) (output->super_sector.fat_size_in_sectors)) {
            free(fat1_table);
            free(fat2_table);
            free(output);
            return NULL;
        }

        if (disk_read(output->pdisk, output->fat2_start, fat2_table, output->super_sector.fat_size_in_sectors) !=
            (int) (output->super_sector.fat_size_in_sectors)) {
            free(fat1_table);
            free(fat2_table);
            free(output);
            return NULL;
        }

        if (memcmp(fat1_table, fat2_table, PHYSICAL_SECTOR_SIZE * output->super_sector.fat_size_in_sectors) != 0) {
            free(fat1_table);
            free(fat2_table);
            free(output);
            errno = EINVAL;
            return NULL;
        }

        free(fat1_table);
        free(fat2_table);
    }


    return output;
}

int fat_close(struct volume_t *pvolume) {
    if (!pvolume) {
        errno = EFAULT;
        return -1;
    }
    free(pvolume);
    return 0;
}




